/* SuperTuxKart for XODK: DXT blocks of one image level, for tools/make_dxt.py (built for the PC, loaded with ctypes).
 *
 * The same blocks XODK's glTexImage2D makes when it compresses on upload (XODK's
 * src/engines/opengl/texture/images.cpp CompressTexels and compression.cpp CompressBlock, v0.1.7): stb_dxt's normal
 * mode; DXT1 for RGB with every texel opaque, DXT5 for RGBA; the blocks at the right and bottom edges of a side that is
 * not a multiple of 4 repeat its last column and row. */

#include <stdint.h>
#include <string.h>

#define STB_DXT_STATIC
#define STB_DXT_IMPLEMENTATION
#include "stb_dxt.h"

/* rgba: width x height texels, 4 bytes each, rows one after the other. out: the blocks, row by row (8 bytes each for
 * DXT1, 16 for DXT5). */
void compress_level(const uint8_t *rgba, int width, int height, int dxt5, uint8_t *out)
{
    const int blocks_wide = (width + 3) / 4, blocks_high = (height + 3) / 4, block_bytes = dxt5 ? 16 : 8;
    uint8_t texels[16 * 4];
    for (int block_row = 0; block_row < blocks_high; block_row++)
    {
        for (int block_column = 0; block_column < blocks_wide; block_column++)
        {
            for (int texel = 0; texel < 16; texel++)
            {
                int x = block_column * 4 + texel % 4, y = block_row * 4 + texel / 4;
                if (x > width - 1)
                    x = width - 1;
                if (y > height - 1)
                    y = height - 1;
                memcpy(texels + texel * 4, rgba + ((size_t)y * width + x) * 4, 4);
                if (!dxt5)
                    texels[texel * 4 + 3] = 255;
            }
            stb_compress_dxt_block(out + ((size_t)block_row * blocks_wide + block_column) * block_bytes, texels, dxt5,
                                   STB_DXT_NORMAL);
        }
    }
}
