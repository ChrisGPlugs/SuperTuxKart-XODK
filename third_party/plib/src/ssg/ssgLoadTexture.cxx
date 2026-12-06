/*
     PLIB - A Suite of Portable Game Libraries
     Copyright (C) 1998,2002  Steve Baker
 
     This library is free software; you can redistribute it and/or
     modify it under the terms of the GNU Library General Public
     License as published by the Free Software Foundation; either
     version 2 of the License, or (at your option) any later version.
 
     This library is distributed in the hope that it will be useful,
     but WITHOUT ANY WARRANTY; without even the implied warranty of
     MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
     Library General Public License for more details.
 
     You should have received a copy of the GNU Library General Public
     License along with this library; if not, write to the Free Software
     Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA  02111-1307 USA
 
     For further information visit http://plib.sourceforge.net

     $Id: ssgLoadTexture.cxx 2128 2007-10-03 02:42:32Z fayjf $
*/


#include "ssgLocal.h"
#include <sys/stat.h>


struct _ssgTextureFormat
{
  const char *extension ;
  bool (*loadfunc) ( const char *, ssgTextureInfo* info ) ;
} ;


enum { MAX_FORMATS = 100 } ;

static _ssgTextureFormat formats [ MAX_FORMATS ] ;
static int num_formats = 0 ;

static int total_texels_loaded = 0 ;


#ifdef UL_XODK
/* XODK: the Xbox has 64 MB for everything, and 32-bit textures do not fit (SuperTuxKart's PORT_NOTES.md, memory
   budget). Power-of-two RGB and RGBA images are uploaded with an S3TC internal format, which XODK compresses as it
   stores them: DXT1 for RGB (an eighth of 32-bit), DXT5 for RGBA (a quarter). Luminance images and other sizes keep
   PLIB's own internal format. */
#ifndef GL_COMPRESSED_RGB_S3TC_DXT1_EXT
#define GL_COMPRESSED_RGB_S3TC_DXT1_EXT  0x83F0
#endif
#ifndef GL_COMPRESSED_RGBA_S3TC_DXT5_EXT
#define GL_COMPRESSED_RGBA_S3TC_DXT5_EXT 0x83F3
#endif
static GLint ssgInternalFormat ( int xsize, int ysize, int zsize )
{
  if ( ssgXodkUncompressed ) return zsize ;
  bool pow2 = (xsize & (xsize-1)) == 0 && (ysize & (ysize-1)) == 0 ;
  if ( pow2 && zsize == 3 ) return GL_COMPRESSED_RGB_S3TC_DXT1_EXT ;
  if ( pow2 && zsize == 4 ) return GL_COMPRESSED_RGBA_S3TC_DXT5_EXT ;
  return zsize ;
}
#else
static GLint ssgInternalFormat ( int, int, int zsize ) { return zsize ; }
#endif


int ssgGetNumTexelsLoaded ()
{
  return total_texels_loaded ;
}


bool ssgMakeMipMaps ( GLubyte *image, int xsize, int ysize, int zsize, bool freeData )
{
  bool non_power_of_two_tex_supported = ssgIsExtensionSupported( "GL_ARB_texture_non_power_of_two" );
  
  if ( !non_power_of_two_tex_supported &&
       ( ! ((xsize & (xsize-1))==0) ||
         ! ((ysize & (ysize-1))==0) ) )
  {
    ulSetError ( UL_WARNING, "Map is not a power-of-two in size!" ) ;
    return false ;
  }

  GLubyte *texels [ 20 ] ;   /* One element per level of MIPmap */
#ifdef UL_XODK
  unsigned long long mip_t0 = __builtin_ia32_rdtsc () ;
#endif

  for ( int l = 0 ; l < 20 ; l++ )
    texels [ l ] = NULL ;

  texels [ 0 ] = image ;

  int lev ;

  for ( lev = 0 ; (( xsize >> (lev+1) ) != 0 ||
                   ( ysize >> (lev+1) ) != 0 ) ; lev++ )
  {
    /* Suffix '1' is the higher level map, suffix '2' is the lower level. */

    int l1 = lev   ;
    int l2 = lev+1 ;
    int w1 = xsize >> l1 ;
    int h1 = ysize >> l1 ;
    int w2 = xsize >> l2 ;
    int h2 = ysize >> l2 ;

    if ( w1 <= 0 ) w1 = 1 ;
    if ( h1 <= 0 ) h1 = 1 ;
    if ( w2 <= 0 ) w2 = 1 ;
    if ( h2 <= 0 ) h2 = 1 ;

    texels [ l2 ] = new GLubyte [ w2 * h2 * zsize ] ;

    for ( int x2 = 0 ; x2 < w2 ; x2++ )
      for ( int y2 = 0 ; y2 < h2 ; y2++ )
        for ( int c = 0 ; c < zsize ; c++ )
        {
          int x1   = x2 + x2 ;
          int x1_1 = ( x1 + 1 ) % w1 ;
          int y1   = y2 + y2 ;
          int y1_1 = ( y1 + 1 ) % h1 ;

	  int t1 = texels [ l1 ] [ (y1   * w1 + x1  ) * zsize + c ] ;
	  int t2 = texels [ l1 ] [ (y1_1 * w1 + x1  ) * zsize + c ] ;
	  int t3 = texels [ l1 ] [ (y1   * w1 + x1_1) * zsize + c ] ;
	  int t4 = texels [ l1 ] [ (y1_1 * w1 + x1_1) * zsize + c ] ;

if ( c == 3 ) /* Alpha */
{
  int a = t1 ;
  if ( t2 > a ) a = t2 ;
  if ( t3 > a ) a = t3 ;
  if ( t4 > a ) a = t4 ;
  texels [ l2 ] [ (y2 * w2 + x2) * zsize + c ] = a ;
}
else
          texels [ l2 ] [ (y2 * w2 + x2) * zsize + c ] =
                                           ( t1 + t2 + t3 + t4 ) / 4 ;
        }
  }

  texels [ lev+1 ] = NULL ;
#ifdef UL_XODK
  unsigned long long up_t0 = __builtin_ia32_rdtsc () ;
  ssgXodkLoading.mipmap_cycles += up_t0 - mip_t0 ;
#endif

  glPixelStorei ( GL_UNPACK_ALIGNMENT, 1 ) ;

  int map_level = 0 ;
  const GLint internal_format = ssgInternalFormat ( xsize, ysize, zsize ) ;

#ifndef PROXY_TEXTURES_ARE_BROKEN
  GLint ww ;

  do
  {
    glTexImage2D  ( GL_PROXY_TEXTURE_2D,
                     map_level, ssgInternalFormat ( xsize, ysize, zsize ), xsize, ysize, FALSE /* Border */,
                            (zsize==1)?GL_LUMINANCE:
                            (zsize==2)?GL_LUMINANCE_ALPHA:
                            (zsize==3)?GL_RGB:
                                       GL_RGBA,
                            GL_UNSIGNED_BYTE, NULL ) ;

    glGetTexLevelParameteriv ( GL_PROXY_TEXTURE_2D, 0,GL_TEXTURE_WIDTH, &ww ) ;

    if ( ww == 0 )
    {
      if ( freeData )
        delete [] texels [ 0 ] ;
      else
        delete [] texels [ 1 ] ;  /* User does not want input image freed, but we need to free all the rest of them */

      xsize >>= 1 ;
      ysize >>= 1 ;

      for ( int l = 0 ; texels [ l ] != NULL ; l++ )
	texels [ l ] = texels [ l+1 ] ;

      if ( xsize < 64 && ysize < 64 )
      {
        ulSetError ( UL_FATAL,
           "SSG: OpenGL will not accept a downsized version ?!?" ) ;
      }
    }
  } while ( ww == 0 ) ;
#endif

  for ( int i = 0 ; texels [ i ] != NULL ; i++ )
  {
    int w = xsize>>i ;
    int h = ysize>>i ;

    if ( w <= 0 ) w = 1 ;
    if ( h <= 0 ) h = 1 ;

    total_texels_loaded += w * h ;

    glTexImage2D  ( GL_TEXTURE_2D,
                     map_level, internal_format, w, h, FALSE /* Border */,
                            (zsize==1)?GL_LUMINANCE:
                            (zsize==2)?GL_LUMINANCE_ALPHA:
                            (zsize==3)?GL_RGB:
                                       GL_RGBA,
                            GL_UNSIGNED_BYTE, (GLvoid *) texels[i] ) ;
    map_level++ ;
    if ( freeData || ( i > 0 ) )
      delete [] texels [ i ] ;
  }
#ifdef UL_XODK
  ssgXodkLoading.upload_cycles += __builtin_ia32_rdtsc () - up_t0 ;
#endif

  return true ;
}


static void ssgLoadDummyTexture ( ssgTextureInfo* info )
{
  GLubyte *image = new GLubyte [ 2 * 2 * 3 ] ;

  /* Red and white chequerboard */

  image [ 0 ] = 255 ; image [ 1 ] =  0  ; image [ 2 ] =  0  ;
  image [ 3 ] = 255 ; image [ 4 ] = 255 ; image [ 5 ] = 255 ;
  image [ 6 ] = 255 ; image [ 7 ] = 255 ; image [ 8 ] = 255 ;
  image [ 9 ] = 255 ; image [ 10] =  0  ; image [ 11] =  0  ;

  if ( info != NULL )
  {
    info -> width = 2 ;
    info -> height = 2 ;
    info -> depth = 3 ;
    info -> alpha = 0 ;
  }

  ssgMakeMipMaps ( image, 2, 2, 3 ) ;
}


void ssgAddTextureFormat ( const char* extension,
          bool (*loadfunc) (const char*, ssgTextureInfo* info) )
{
  for ( int i = 0 ; i < num_formats ; i++ )
  {
    if ( ulStrEqual ( formats [ i ] . extension, extension ) )
    {
      formats [ i ] . extension = extension ;
      formats [ i ] . loadfunc = loadfunc ;
      return ;
    }
  }

  if ( num_formats < MAX_FORMATS )
  {
    formats [ num_formats ] . extension = extension ;
    formats [ num_formats ] . loadfunc = loadfunc ;
    num_formats ++ ;
  }
  else
  {
    ulSetError ( UL_WARNING, "ssgAddTextureFormat: too many formats" );
  }
}


static int fileMTimeCmp( const char *fname_input, const char *fname_output )
// Compare the two input file names against their modification time
// -1: fname_input newer than fname_output
//  1: fname_input older than fname_output
//  0: stat error
{
#ifdef UL_WIN32
#define stat _stat
#endif
  struct stat buffer_in, buffer_out;

  if ( stat( fname_input, &buffer_in ) == 0 && stat( fname_output, &buffer_out ) == 0 )
    return buffer_in.st_mtime > buffer_out.st_mtime ? -1 : 1;
  else
    return 0;
}


bool ssgConvertTexture( char * fname_output, const char * fname_input ) 
// converts file to .rgb (Silicon Graphics) format
// returns true if the file has been converted to rgb, or already exists as rgb
// if it returns false, then it has already output an error message
{
	char *extension ;

	strcpy( fname_output, fname_input); // copy so that a) there is enough room for .rgb and b) we don't change the buffer of fname_input
	extension = strrchr(fname_output, '.');
	if ( extension == NULL )
	{
		ulSetError(UL_WARNING, "There is no extension in the texture '%s'.", fname_input);
		return false; // no extension -> give up
	}
	extension[1] = 'r';
	extension[2] = 'g';
	extension[3] = 'b';
	extension[4] = 0;

	if ( ulFileExists ( fname_output ) )
		return true; // found *.rgb-file

	// look for original, non-rgb - file
	if ( !ulFileExists ( fname_input ) )
	{
		ulSetError(UL_WARNING, "Can't find the texture file '%s'.", fname_input);
		return false; // no input file => we can't convert it
	}

  if ( ulFileExists ( fname_output ) && fileMTimeCmp( fname_input, fname_output ) != -1 )
    return true; // found *.rgb-file, and it's newer than fname_input, so no conversion is needed

	// ****** found original file. convert it. ******
  char command [ 1024 ] ;
  char *conv_cmd = 
#ifdef UL_WIN32
                "imconvert";
#else
                "convert";
#endif
  sprintf(command, "%s -verbose %s sgi:%s", conv_cmd, fname_input, fname_output);

  if ( system( command ) < 0 || !ulFileExists ( fname_output ) )
  {
    ulSetError(UL_WARNING, "Couldn't convert texture '%s'. Did you install ImageMagick?"
                           " You may also convert it manually to '%s' and reload the model.", 
                           fname_input, fname_output);
		return false;
	}

  return true;
}



#ifdef UL_XODK
/* SuperTuxKart for XODK: FILENAME.dds, if the port's tools/make_dxt.py made one: the DXT levels that ssgMakeMipMaps
   and XODK's compression on upload would make from FILENAME, made once on the PC. They go to the GL as they are
   (glCompressedTexImage2D), which saves decoding, mipmaps and compression on the console (PORT_NOTES.md, Phase 4:
   slow track loads). False, with nothing given to the GL, when there is no such file or it does not fit. */
static bool ssgLoadCompressedTexture ( const char * filename, ssgTextureInfo* info )
{
  char name [ 1024 ] ;
  if ( ssgXodkUncompressed )
    return false ;
  if ( snprintf ( name, sizeof ( name ), "%s.dds", filename ) >= (int) sizeof ( name ) )
    return false ;
  FILE *file = fopen ( name, "rb" ) ;
  if ( file == NULL )
    return false ;
  unsigned char *data = NULL ;
  long size = 0 ;
  if ( fseek ( file, 0, SEEK_END ) == 0 && ( size = ftell ( file ) ) > 128 && fseek ( file, 0, SEEK_SET ) == 0 )
  {
    data = (unsigned char *) malloc ( size ) ;
    if ( data != NULL && fread ( data, 1, size, file ) != (size_t) size )
    {
      free ( data ) ;
      data = NULL ;
    }
  }
  fclose ( file ) ;
  if ( data == NULL )
    return false ;

  /* The DDS header: "DDS ", then height at 12, width at 16, levels at 28 and the four-character code at 84. */
  unsigned int fields [ 32 ] ;
  memcpy ( fields, data, sizeof ( fields ) ) ;
  const int height = (int) fields [ 3 ], width = (int) fields [ 4 ], levels = (int) fields [ 7 ] ;
  const bool dxt1 = memcmp ( data + 84, "DXT1", 4 ) == 0, dxt5 = memcmp ( data + 84, "DXT5", 4 ) == 0 ;
  const GLenum format = dxt5 ? GL_COMPRESSED_RGBA_S3TC_DXT5_EXT : GL_COMPRESSED_RGB_S3TC_DXT1_EXT ;
  const int block_bytes = dxt5 ? 16 : 8 ;
  bool fits = memcmp ( data, "DDS ", 4 ) == 0 && ( dxt1 || dxt5 ) && width > 0 && height > 0 && levels > 0 &&
              levels <= 20 ;
  long needed = 128 ;
  for ( int level = 0 ; fits && level < levels ; level++ )
  {
    const int w = ( width >> level ) > 0 ? ( width >> level ) : 1 ;
    const int h = ( height >> level ) > 0 ? ( height >> level ) : 1 ;
    needed += (long) ( ( w + 3 ) / 4 ) * ( ( h + 3 ) / 4 ) * block_bytes ;
  }
  if ( fits && needed > size )
    fits = false ;
  if ( fits )
  {
    /* As ssgMakeMipMaps: a size the GL would not take goes the old way (which halves it). */
    GLint accepted = 0 ;
    glTexImage2D ( GL_PROXY_TEXTURE_2D, 0, format, width, height, 0, dxt5 ? GL_RGBA : GL_RGB, GL_UNSIGNED_BYTE,
                   NULL ) ;
    glGetTexLevelParameteriv ( GL_PROXY_TEXTURE_2D, 0, GL_TEXTURE_WIDTH, &accepted ) ;
    fits = accepted != 0 ;
  }
  if ( ! fits )
  {
    ulSetError ( UL_WARNING, "ssgLoadTexture: '%s' is not a DXT file this loader takes; using '%s'", name, filename ) ;
    free ( data ) ;
    return false ;
  }

  long offset = 128 ;
  for ( int level = 0 ; level < levels ; level++ )
  {
    const int w = ( width >> level ) > 0 ? ( width >> level ) : 1 ;
    const int h = ( height >> level ) > 0 ? ( height >> level ) : 1 ;
    const int bytes = ( ( w + 3 ) / 4 ) * ( ( h + 3 ) / 4 ) * block_bytes ;
    glCompressedTexImage2D ( GL_TEXTURE_2D, level, format, w, h, 0, bytes, data + offset ) ;
    offset += bytes ;
    total_texels_loaded += w * h ;
  }
  free ( data ) ;

  if ( info != NULL )
  {
    info -> width = width ;
    info -> height = height ;
    info -> depth = dxt5 ? 4 : 3 ;
    info -> alpha = dxt5 ;
  }
  ssgXodkLoading.compressed_files++ ;
  return true ;
}

static bool ssgLoadTextureTimed ( const char * filename, ssgTextureInfo* info ) ;
bool ssgLoadTexture ( const char * filename, ssgTextureInfo* info )
{
  unsigned long long t0 = __builtin_ia32_rdtsc () ;
  bool result = ( filename != NULL && *filename != '\0' && ssgLoadCompressedTexture ( filename, info ) ) ||
                ssgLoadTextureTimed ( filename, info ) ;
  ssgXodkLoading.textures++ ;
  ssgXodkLoading.total_cycles += __builtin_ia32_rdtsc () - t0 ;
  return result ;
}
static bool ssgLoadTextureTimed ( const char * filename, ssgTextureInfo* info )
#else
bool ssgLoadTexture ( const char * filename, ssgTextureInfo* info )
#endif
{
  if ( info != NULL )
  {
    info -> width = 0 ;
    info -> height = 0 ;
    info -> depth = 0 ;
    info -> alpha = 0 ;
  }

  if ( filename == NULL || *filename == '\0' )
    return false ;

  //find extension
  const char *extn = & ( filename [ strlen(filename) ] ) ;
  while ( extn != filename && *extn != '/' && *extn != '.' )
    extn-- ;

  if ( *extn != '.' )
  {
    ulSetError ( UL_WARNING, "ssgLoadTexture: Cannot determine file type for '%s'", filename );
    ssgLoadDummyTexture ( info ) ;
    return false ;
  }

  _ssgTextureFormat *f = formats ;
  for ( int i=0; i<num_formats; i++, f++ )
  {
    if ( f->loadfunc != NULL &&
         ulStrNEqual ( extn, f->extension, strlen(f->extension) ) )
    {
      if ( f->loadfunc( filename, info ) )
        return true ;

      ssgLoadDummyTexture ( info ) ; /* fail */
      return false ;
    }
  }
#ifdef SSG_LOAD_SGI_SUPPORTED
	char * fname_output = new char [ strlen(filename) + 4 ]; // +4 as reserve for .rgb
	if ( ssgConvertTexture( fname_output, filename) )
		if ( ssgLoadSGI ( fname_output, info ) )
		{ delete [] fname_output;
			return true;
		}
	delete [] fname_output;

#else
  ulSetError ( UL_WARNING, "ssgLoadTexture: Unrecognised file type '%s'", extn ) ;
#endif

	ssgLoadDummyTexture ( info ) ;
  return false ;
}


