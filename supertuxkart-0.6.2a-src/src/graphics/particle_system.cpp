/*
     $Id: particle_system.cpp 2996 2009-01-20 04:26:24Z hikerstk $
     PLIB - A Suite of Portable Game Libraries
     Copyright (C) 1998,2002  Steve Baker

     This library is free software; you can redistribute it and/or
     modify it under the terms of the GNU Library General Public
     License as published by the Free Software Foundation; either
     version 3 of the License, or (at your option) any later version.

     This library is distributed in the hope that it will be useful,
     but WITHOUT ANY WARRANTY; without even the implied warranty of
     MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
     Library General Public License for more details.

     You should have received a copy of the GNU Library General Public
     License along with this library; if not, write to the Free Software
     Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA  02111-1307 USA

     For further information visit http://plib.sourceforge.net
*/

#include "particle_system.hpp"

#include <algorithm>
#include "scene.hpp"
#include "utils/vec3.hpp"
#ifdef XODK
#  include <GL/glext.h>
#endif

// Fix (unconditional, as for the other upstream bugs): the arrays were made from memory given to them (new sgVec3[]),
// which PLIB's arrays do not own and never free, so every particle system (2 a kart, each race) leaked its arrays.
// Arrays that allocate their own memory, set to their full size, free it with the leaf.
template <class Array> static Array *fullArray(int n)
{
    Array *array = new Array(n);
    array->rawSetNum(n);
    return array;
}

#ifdef XODK
// Point sprites (ARB_point_sprite, ARB_point_parameters): a particle is one
// point, not a quad of four corners, so the arrays hold one vertex and one
// colour a particle (draw_geometry).
#  define VERTS_A_PARTICLE 1
#else
#  define VERTS_A_PARTICLE 4
#endif
ParticleSystem::ParticleSystem ( int num, float create_rate, int ttf, float sz)
        : ssgVtxTable(VERTS_A_PARTICLE == 1 ? GL_POINTS : GL_QUADS,
                      fullArray<ssgVertexArray>  (num*VERTS_A_PARTICLE),
                      fullArray<ssgNormalArray>  (num*VERTS_A_PARTICLE),
                      fullArray<ssgTexCoordArray>(num*VERTS_A_PARTICLE),
                      fullArray<ssgColourArray>  (num*VERTS_A_PARTICLE)
                     )
{
#ifdef DEBUG
    setName("particle-system");
#endif
    m_turn_to_face = ttf;
    m_create_error = 0 ;
    m_create_rate  = create_rate;
    m_size         = sz;
#ifdef XODK
    m_additive     = false;
    m_texture      = 0;
    m_fade_near    = 0;
    m_fade_far     = 0;
#endif

    bsphere.setRadius(100);  // a better value is computed in update
    bsphere.setCenter(0, 0, 0);

    m_num_particles = num ;
    m_num_verts     = num * VERTS_A_PARTICLE ;

    m_particles = new Particle[num];

    int i ;

    for ( i = 0 ; i < m_num_verts ; i++ )
    {
        sgSetVec3 (getNormal(i), 0, -1, 0   );
        sgSetVec4 (getColour(i), 1, 1, 1, 1 );
        sgZeroVec3(getVertex(i)             );
  }

#ifndef XODK
  for ( i = 0 ; i < m_num_particles ; i++ )
  {
    sgSetVec2(getTexCoord(i*4+0), 0, 0 );
    sgSetVec2(getTexCoord(i*4+1), 1, 0 );
    sgSetVec2(getTexCoord(i*4+2), 1, 1 );
    sgSetVec2(getTexCoord(i*4+3), 0, 1 );
  }
#endif

  m_num_active = 0 ;
  scene->add(this);
}   // ParticleSystem

//-----------------------------------------------------------------------------
void ParticleSystem::init(int initial_num)
{
    for ( int i = 0 ; i < initial_num ; i++ )
        particle_create(i, & m_particles [ i ] ) ;
}   // init

//-----------------------------------------------------------------------------
/** Update the bounding sphere for this particle system. This function is only 
 *  called during setup, from then on the bounding sphere is always updated
 *  during update(), and so the correct value is always set. So no actual
 *  computation is done here.
 */
void ParticleSystem::recalcBSphere()
{
    bsphere.setRadius( 1000.0f );
    bsphere.setCenter( 0, 0, 0 );
}   // recalcBSphere

//-----------------------------------------------------------------------------
#ifdef XODK
/** Draws the live particles as point sprites, one GL_POINTS draw: the
 *  texture (unit 0) runs across each point (GL_COORD_REPLACE), and the points
 *  shrink with distance as the camera-facing quads did. A quad was m_size x
 *  the particle's size wide in the world; a point is the live particles'
 *  average of that (one size a draw), in pixels side x focal / distance, the
 *  focal length taken from this view's projection and viewport. The NV2A
 *  draws points up to 63 pixels: nearer than that they stay 63. */
void ParticleSystem::draw_geometry ()
{
    int j = 0 ;
    float size_sum = 0 ;
    // A distance fade (setDistanceFade) needs each particle's distance from
    // this view's camera: the depth from the modelview matrix (per view, so
    // split-screen fades each view on its own).
    GLfloat modelview[16] ;
    const bool fade = m_fade_far > m_fade_near ;
    if ( fade ) glGetFloatv ( GL_MODELVIEW_MATRIX, modelview ) ;
    for ( int i = 0 ; i < m_num_particles ; i++ )
    {
        if ( m_particles[i].m_time_to_live <= 0.0f )
            continue ;
        sgCopyVec4 ( getColour ( j ), m_particles[i].m_col ) ;
        if ( fade )
        {
            const float *p = m_particles[i].m_pos ;
            const float d = -( modelview[2]*p[0] + modelview[6]*p[1] + modelview[10]*p[2] + modelview[14] ) ;
            if ( d > m_fade_near )
            {
                float f = 1.0f - ( d - m_fade_near ) / ( m_fade_far - m_fade_near ) ;
                if ( f <= 0.0f ) continue ;   // too far to show: not drawn at all
                getColour ( j ) [ 3 ] *= f ;
            }
        }
        sgCopyVec3 ( getVertex ( j ), m_particles[i].m_pos ) ;
        size_sum += m_particles[i].m_size ;
        j++ ;
    }
    if ( j == 0 ) return ;

    const float MAX_POINT = 63.0f ;
    GLfloat projection[16] ;
    GLint   viewport[4] ;
    glGetFloatv  ( GL_PROJECTION_MATRIX, projection ) ;
    glGetIntegerv( GL_VIEWPORT, viewport ) ;
    const float focal = projection[5] * viewport[3] * 0.5f ;   // pixels a unit at distance 1
    const float side  = m_size * size_sum / j ;                // the quad's width in the world
    float k = MAX_POINT / ( side * focal ) ;                   // pixels = 63 / (k d) = side x focal / d
    if ( !( k > 0.0f ) ) return ;
    const GLfloat attenuation[3] = { 0.0f, 0.0f, k * k } ;

    glDisable   ( GL_CULL_FACE ) ;
    glDepthMask ( 0 ) ;
    if ( m_additive ) glBlendFunc ( GL_SRC_ALPHA, GL_ONE ) ;
    glPointSize ( MAX_POINT ) ;
    glPointParameterfv ( GL_POINT_DISTANCE_ATTENUATION, attenuation ) ;
    glPointParameterf  ( GL_POINT_SIZE_MIN, 1.0f ) ;
    glPointParameterf  ( GL_POINT_SIZE_MAX, MAX_POINT ) ;
    glActiveTexture ( GL_TEXTURE0 ) ;
    GLint state_texture = 0 ;
    if ( m_texture )
    {
        glGetIntegerv ( GL_TEXTURE_BINDING_2D, &state_texture ) ;
        glBindTexture ( GL_TEXTURE_2D, m_texture ) ;
    }
    glTexEnvi ( GL_POINT_SPRITE, GL_COORD_REPLACE, GL_TRUE ) ;
    glEnable  ( GL_POINT_SPRITE ) ;
    glNormal3f ( 0, -1, 0 ) ;
    glEnableClientState ( GL_VERTEX_ARRAY ) ;
    glEnableClientState ( GL_COLOR_ARRAY ) ;
    glVertexPointer ( 3, GL_FLOAT, 0, getVertex ( 0 ) ) ;
    glColorPointer  ( 4, GL_FLOAT, 0, getColour ( 0 ) ) ;
    glDrawArrays ( GL_POINTS, 0, j ) ;
    glDisableClientState ( GL_COLOR_ARRAY ) ;
    glDisableClientState ( GL_VERTEX_ARRAY ) ;
    glDisable ( GL_POINT_SPRITE ) ;
    if ( m_texture ) glBindTexture ( GL_TEXTURE_2D, state_texture ) ;   // PLIB keeps track of its own
    glTexEnvi ( GL_POINT_SPRITE, GL_COORD_REPLACE, GL_FALSE ) ;
    glPointSize ( 1.0f ) ;
    const GLfloat no_attenuation[3] = { 1.0f, 0.0f, 0.0f } ;
    glPointParameterfv ( GL_POINT_DISTANCE_ATTENUATION, no_attenuation ) ;
    if ( m_additive ) glBlendFunc ( GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA ) ;   // PLIB's translucency
    glDepthMask ( 1 ) ;
    glEnable ( GL_CULL_FACE ) ;
}   // draw_geometry
#else
void ParticleSystem::draw_geometry ()
{
    sgVec3 nxny, xxny, xxyy, nxyy ;

    float SZ = m_size / 2.0f ;

    if ( m_turn_to_face )
    {
        sgMat4 mat ;

        glGetFloatv ( GL_MODELVIEW_MATRIX, (float *) mat ) ;

        sgVec3 xx, yy ;

        sgSetVec3 ( xx, mat[0][0] * SZ, mat[1][0] * SZ, mat[2][0] * SZ ) ;
        sgSetVec3 ( yy, mat[0][1] * SZ, mat[1][1] * SZ, mat[2][1] * SZ ) ;

        sgSetVec3 ( nxny, -xx[0]-yy[0], -xx[1]-yy[1], -xx[2]-yy[2] ) ;
        sgSetVec3 ( nxyy, -xx[0]+yy[0], -xx[1]+yy[1], -xx[2]+yy[2] ) ;
        sgSetVec3 ( xxny,  xx[0]-yy[0],  xx[1]-yy[1],  xx[2]-yy[2] ) ;
        sgSetVec3 ( xxyy,  xx[0]+yy[0],  xx[1]+yy[1],  xx[2]+yy[2] ) ;
    }
    else
    {
        sgSetVec3 ( xxny ,  SZ, 0, -SZ ) ;
        sgSetVec3 ( nxny , -SZ, 0, -SZ ) ;
        sgSetVec3 ( nxyy , -SZ, 0,  SZ ) ;
        sgSetVec3 ( xxyy,   SZ, 0,  SZ ) ;
    }

    int j = 0 ;

    for ( int i = 0 ; i < m_num_particles ; i++ )
    {
        /* Make them disappear if not needed */

        if ( m_particles[i].m_time_to_live <= 0.0f )
            continue ;

        sgCopyVec4 ( getColour ( j + 0 ), m_particles[i].m_col ) ;
        sgCopyVec4 ( getColour ( j + 1 ), m_particles[i].m_col ) ;
        sgCopyVec4 ( getColour ( j + 2 ), m_particles[i].m_col ) ;
        sgCopyVec4 ( getColour ( j + 3 ), m_particles[i].m_col ) ;

        sgAddScaledVec3 ( getVertex ( j + 0 ), m_particles[i].m_pos,
                          nxny, m_particles[i].m_size ) ;
        sgAddScaledVec3 ( getVertex ( j + 1 ), m_particles[i].m_pos,
                          xxny, m_particles[i].m_size ) ;
        sgAddScaledVec3 ( getVertex ( j + 2 ), m_particles[i].m_pos,
                          xxyy, m_particles[i].m_size ) ;
        sgAddScaledVec3 ( getVertex ( j + 3 ), m_particles[i].m_pos,
                          nxyy, m_particles[i].m_size ) ;

        j += 4 ;
    }

    rawSetNumVertices ( j ) ; /* Avoid drawing more than 'j' vertices. */

    if ( j > 0 )
    {
        glDisable   ( GL_CULL_FACE ) ;
        glDepthMask ( 0 ) ;
        ssgVtxTable::draw_geometry () ;

        glDepthMask ( 1 ) ;
        glEnable ( GL_CULL_FACE ) ;
    }
}   // draw_geometry
#endif

//-----------------------------------------------------------------------------
ParticleSystem::~ParticleSystem ()
{
    // TODO we should call particle_delete here, but that's not possible, because
    // the functions are virtual (illegal in destructor)

    delete[] m_particles ;
}   // ~ParticleSystem

//-----------------------------------------------------------------------------
void ParticleSystem::update ( float t )
{
    int i ;

    m_create_error += m_create_rate * t ;

    m_num_active = 0 ;

    /* Call the update routine for all the particles */
    for ( i = 0 ; i < m_num_particles ; i++ )
        if ( m_particles [ i ] . m_time_to_live > 0.0f )
        {
            m_particles [ i ] . update ( t ) ;
            particle_update( t, i, & m_particles [ i ] ) ;
        }

    Vec3 xyz_min(10000), xyz_max(-10000);
    /* Check for death of particles */
    for ( i = 0 ; i < m_num_particles ; i++ )
    {
        if ( m_particles [ i ] . m_time_to_live <= 0.0 )
        {
            particle_delete ( i, & m_particles [ i ] ) ;

            m_particles [ i ] . m_pos [ 2 ] = -1000000.0f ;

            if ( m_create_error >= 1.0f )
            {
                particle_create( i, & m_particles [ i ] ) ;
                m_create_error -= 1.0f ;
                Vec3 p(m_particles[i].m_pos);
                xyz_min.min(p);
                xyz_max.max(p);
            }
        }
        else   // m_time_to_live >0
        {
            m_num_active++ ;
            Vec3 p(m_particles[i].m_pos);
            xyz_min.min(p);
            xyz_max.max(p);
        }
    }   // for i

    // Update the bounding sphere
    // ==========================
    // Determine a bounding sphere by taking the medium of min and max as the
    // center. Then use the longest distance along one axis(!) to get a maxium
    // boundary box - the radius of a boundary sphere can then be estimated to
    // be less then sqrt(x*x+y*y+z*z) = sqrt(3*max(x,y,z)^2) = max(xyz)*sqrt(3)
    // (This avoids more expensive computations for the distance of each 
    // particle: a 2nd loop to determine the distance of each particle to the
    // center to get the correct maximum distance, which is the radius).
    Vec3 center = 0.5*(xyz_min+xyz_max);
    bsphere.setCenter(center.toFloat());
    float diameter = xyz_max.getX() - xyz_min.getX();
    diameter = std::max(diameter, xyz_max.getY() - xyz_min.getY());
    diameter = std::max(diameter, xyz_max.getZ() - xyz_min.getZ());
    if(diameter<0) diameter= 0;  // happens if no particles exist.
    // add the size of the actual quad to the radius on both ends
    bsphere.setRadius((diameter*0.5f+2*m_size)*1.733f);   // 1.733 approx. sqrt(3)
    bsphere_is_invalid = 0;
}   // update

/* EOF */

