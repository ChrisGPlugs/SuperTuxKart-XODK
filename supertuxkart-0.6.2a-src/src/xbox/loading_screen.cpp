// SuperTuxKart for XODK: the start-up loading screen (loading_screen.hpp).

#include "xbox/loading_screen.hpp"

#include <SDL/SDL.h>
#include <plib/ssg.h>

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "file_manager.hpp"
#include "user_config.hpp"

namespace XboxLoading
{

namespace
{
    // The bar's slot in the picture, in 640x480 screen pixels from the top left (tools/make_loading.py: BAR_*).
    const float BAR_LEFT = 160, BAR_TOP = 424, BAR_RIGHT = 480, BAR_BOTTOM = 440;
    const Uint32 REDRAW_MS = 150;

    bool   g_active  = false;
    GLuint g_texture = 0;
    float  g_from = 0, g_to = 0, g_shown = -1;
    Uint32 g_last_draw = 0, g_started = 0;
    int    g_draws = 0;
    void (*g_drawer)(float) = NULL;   // beginWith: draws the screen itself (the race's loading); NULL: the picture

    /** Reads the picture (magic "XLS1", width, height, RGB rows top first) into a texture; false if it is missing. */
    bool loadPicture()
    {
        const std::string path = file_manager->getTextureFile("xodk-loading.bin");
        FILE *f = path.empty() ? NULL : fopen(path.c_str(), "rb");
        if (!f)
        {
            printf("STK: loading screen: no xodk-loading.bin, staying black\n");
            return false;
        }
        char magic[4];
        uint32_t size[2];
        bool ok = fread(magic, 1, 4, f) == 4 && memcmp(magic, "XLS1", 4) == 0 && fread(size, 4, 2, f) == 2
                  && size[0] > 0 && size[0] <= 1024 && size[1] > 0 && size[1] <= 1024;
        std::vector<unsigned char> pixels;
        if (ok)
        {
            pixels.resize(size_t(size[0]) * size[1] * 3);
            ok = fread(pixels.data(), 1, pixels.size(), f) == pixels.size();
        }
        fclose(f);
        if (!ok)
        {
            printf("STK: loading screen: xodk-loading.bin is not a loading picture\n");
            return false;
        }
        glGenTextures(1, &g_texture);
        glBindTexture(GL_TEXTURE_2D, g_texture);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, size[0], size[1], 0, GL_RGB, GL_UNSIGNED_BYTE, pixels.data());
        glBindTexture(GL_TEXTURE_2D, 0);
        return true;
    }   // loadPicture

    void drawPicture(float filled);

    /** The screen with the bar filled to FILLED (0 to 1): the caller's (beginWith), else the picture. */
    void draw(float filled)
    {
        if (!g_drawer)
        {
            drawPicture(filled);
            return;
        }
        g_drawer(filled);
        g_shown     = filled;
        g_last_draw = SDL_GetTicks();
        g_draws++;
    }   // draw

    /** The picture over the whole screen and the bar filled to FILLED (0 to 1). */
    void drawPicture(float filled)
    {
        glPushAttrib(GL_ALL_ATTRIB_BITS);
        glMatrixMode(GL_PROJECTION);
        glPushMatrix();
        glLoadIdentity();
        glOrtho(0, 640, 480, 0, -1, 1);                       // the picture's 640x480 frame, top left first
        glMatrixMode(GL_MODELVIEW);
        glPushMatrix();
        glLoadIdentity();
        glViewport(0, 0, user_config->m_width, user_config->m_height);
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_LIGHTING);
        glDisable(GL_FOG);
        glDisable(GL_CULL_FACE);
        glDisable(GL_ALPHA_TEST);
        glDisable(GL_BLEND);
        glShadeModel(GL_SMOOTH);

        glEnable(GL_TEXTURE_2D);
        glBindTexture(GL_TEXTURE_2D, g_texture);
        glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
        glColor4f(1, 1, 1, 1);
        glBegin(GL_QUADS);
        glTexCoord2f(0, 0); glVertex2f(0, 0);                 // the file's first row is the picture's top
        glTexCoord2f(1, 0); glVertex2f(640, 0);
        glTexCoord2f(1, 1); glVertex2f(640, 480);
        glTexCoord2f(0, 1); glVertex2f(0, 480);
        glEnd();
        glBindTexture(GL_TEXTURE_2D, 0);
        glDisable(GL_TEXTURE_2D);

        // The fill: the logo's yellow at the top to its orange-red at the bottom.
        const float right = BAR_LEFT + (BAR_RIGHT - BAR_LEFT) * filled;
        if (right > BAR_LEFT)
        {
            glBegin(GL_QUADS);
            glColor3f(1.0f, 0.86f, 0.15f); glVertex2f(BAR_LEFT, BAR_TOP);  glVertex2f(right, BAR_TOP);
            glColor3f(0.93f, 0.33f, 0.05f); glVertex2f(right, BAR_BOTTOM); glVertex2f(BAR_LEFT, BAR_BOTTOM);
            glEnd();
        }

        glMatrixMode(GL_MODELVIEW);
        glPopMatrix();
        glMatrixMode(GL_PROJECTION);
        glPopMatrix();
        glMatrixMode(GL_MODELVIEW);
        glPopAttrib();
        SDL_GL_SwapBuffers();
        g_shown     = filled;
        g_last_draw = SDL_GetTicks();
        g_draws++;
    }   // drawPicture
}

void begin()
{
    if (g_active || !loadPicture()) return;
    g_active = true;
    g_from = g_to = 0;
    g_draws = 0;
    g_started = SDL_GetTicks();
    draw(0);
    draw(0);                                                  // both buffers, so the next swap shows it too
}   // begin

void beginWith(void (*drawer)(float filled))
{
    if (!drawer || (g_active && !g_drawer)) return;   // a race load left unfinished (an error) starts again
    g_active  = true;
    g_drawer  = drawer;
    g_from = g_to = 0;
    g_draws   = 0;
    g_started = SDL_GetTicks();
    draw(0);
    draw(0);                                                  // both buffers
}   // beginWith

void phase(float from, float to)
{
    g_from = from;
    g_to   = to;
    raceProgress(0);   // (either loading: it draws when the bar has moved)
}   // phase

void progress(float fraction)
{
    // The race's loading moves its bar by its own stages and the track model's reading (raceProgress), not by the
    // material files the start-up's bar follows.
    if (g_drawer) return;
    raceProgress(fraction);
}   // progress

void raceProgress(float fraction)
{
    if (!g_active) return;
    if (fraction < 0) fraction = 0;
    if (fraction > 1) fraction = 1;
    const float filled = g_from + (g_to - g_from) * fraction;
    if (filled - g_shown < 0.004f) return;                    // under a pixel of the bar
    if (SDL_GetTicks() - g_last_draw < REDRAW_MS) return;
    draw(filled);
}   // raceProgress

void end()
{
    if (!g_active) return;
    draw(1);
    if (g_drawer)
    {
        printf("STK: race loading: %d pictures in %.1f s\n", g_draws, (SDL_GetTicks() - g_started) / 1000.0f);
        g_drawer = NULL;
        g_active = false;
        return;
    }
    printf("STK: loading screen: %d pictures in %.1f s\n", g_draws, (SDL_GetTicks() - g_started) / 1000.0f);
    g_active = false;
    glDeleteTextures(1, &g_texture);
    g_texture = 0;
}   // end

}   // namespace XboxLoading
