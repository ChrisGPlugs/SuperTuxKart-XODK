//  SuperTuxKart - a fun racing game with go-kart
//  Copyright (C) 2006 SuperTuxKart-Team
//
//  This program is free software; you can redistribute it and/or
//  modify it under the terms of the GNU General Public License
//  as published by the Free Software Foundation; either version 3
//  of the License, or (at your option) any later version.
//
//  This program is distributed in the hope that it will be useful,
//  but WITHOUT ANY WARRANTY; without even the implied warranty of
//  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
//  GNU General Public License for more details.
//
//  You should have received a copy of the GNU General Public License
//  along with this program; if not, write to the Free Software
//  Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA  02111-1307, USA.

#include "start_race_feedback.hpp"

#include "race_manager.hpp"
#include "gui/widget_manager.hpp"
#include "network/network_manager.hpp"
#include "utils/translation.hpp"

enum WidgetTokens
{
    WTOK_MSG
};

#ifdef XODK
#  include <SDL/SDL.h>
#  include <plib/ssg.h>
#  include "user_config.hpp"
#  include "xbox/loading_screen.hpp"
#  include "xbox/menu_pictures.hpp"
#  include "xbox/xbox_platform.hpp"

/** The race's loading screen with its bar filled to FILLED (0 to 1): the menu
 *  background, the "Loading race..." box, a bar inside the box behind the
 *  text, and the text; then shown (XboxLoading::beginWith calls it as the race
 *  loads: race_manager->startNew below). */
static void drawLoading(float filled)
{
    glViewport(0, 0, user_config->m_width, user_config->m_height);
    glClearColor(0, 0, 0, 1);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);

    // The background, as MainLoop::run draws it.
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_LIGHTING);
    glDisable(GL_FOG);
    glDisable(GL_CULL_FACE);
    glDisable(GL_ALPHA_TEST);
    const unsigned int background = XboxMenuPictures::backgroundHandle();
    if (background)
    {
        glEnable(GL_TEXTURE_2D);
        glBindTexture(GL_TEXTURE_2D, background);
        glBegin(GL_QUADS);
        glColor3f(1, 1, 1);
        glTexCoord2f(0, 0); glVertex2i(-1, -1);
        glTexCoord2f(1, 0); glVertex2i( 1, -1);
        glTexCoord2f(1, 1); glVertex2i( 1,  1);
        glTexCoord2f(0, 1); glVertex2i(-1,  1);
        glEnd();
    }

    // The box without its text.
    widget_manager->hideWgtText(WTOK_MSG);
    widget_manager->update(0);

    // The bar inside the box, in the menus' coordinates (WidgetManager::update).
    int x, y, w, h;
    if (widget_manager->getWgtRect(WTOK_MSG, &x, &y, &w, &h))
    {
        glMatrixMode(GL_PROJECTION);
        glPushMatrix();
        glLoadIdentity();
        const double SHOWN = user_config->m_width*XboxPlatform::pixelAspect();
        glOrtho(0.5*(user_config->m_width-SHOWN), 0.5*(user_config->m_width+SHOWN),
                0.0, user_config->m_height, -1.0, 1.0);
        glMatrixMode(GL_MODELVIEW);
        glDisable(GL_TEXTURE_2D);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        const float inset = h / 6.0f;
        const float left = x + inset, right = x + w - inset;
        const float end  = left + (right - left) * (filled < 0 ? 0 : (filled > 1 ? 1 : filled));
        glBegin(GL_QUADS);
        glColor4f(0.45f, 0.75f, 1.0f, 0.6f);
        glVertex2f(left, y + inset);
        glVertex2f(end,  y + inset);
        glVertex2f(end,  y + h - inset);
        glVertex2f(left, y + h - inset);
        glEnd();
        glDisable(GL_BLEND);
        glMatrixMode(GL_PROJECTION);
        glPopMatrix();
        glMatrixMode(GL_MODELVIEW);
    }

    // The text over it.
    widget_manager->showWgtText(WTOK_MSG);
    widget_manager->hideWgtRect(WTOK_MSG);
    widget_manager->update(0);
    widget_manager->showWgtRect(WTOK_MSG);

    glFlush();
    SDL_GL_SwapBuffers();
}   // drawLoading
#endif

/** Constructor for feedback screen. */
StartRaceFeedback::StartRaceFeedback()
{
    m_is_first_frame = true;
    //Add some feedback so people know they are going to start the race
    widget_manager->reset();
    widget_manager->addTextWgt( WTOK_MSG, 60, 7, "" );

    widget_manager->setWgtText(WTOK_MSG, _("Synchronising network..."));

    if(network_manager->getMode()==NetworkManager::NW_NONE)
    {
        // This copies the local player information to the global
        // player information in the race manager.
        network_manager->setupPlayerKartInfo();
    }

    widget_manager->layout(WGT_AREA_ALL);
}   // StartRaceFeedback

//-----------------------------------------------------------------------------
/** Destructor for feedback screen.
 */
StartRaceFeedback::~StartRaceFeedback()
{
    widget_manager->reset();
}   // ~StartRaceFeedback

//-----------------------------------------------------------------------------
/** Updates the feedback screen. Depending on the state of the network manager
 *  it will change the displayed text.
 *  \param delta Time step size.
 */
void StartRaceFeedback::update(float delta)
{
    // First test if we are still waiting
    // ===================================

    // If the server hasn't received all client information, keep on waiting
    if(network_manager->getMode()==NetworkManager::NW_SERVER &&
       network_manager->getState()!=NetworkManager::NS_ALL_REMOTE_CHARACTERS_DONE)
    {
        widget_manager->update(delta);
        return;
    }
    // If the client hasn't received the race data yet, keep on waiting
    if(network_manager->getMode()==NetworkManager::NW_CLIENT &&
        network_manager->getState()==NetworkManager::NS_WAIT_FOR_RACE_DATA)
    {
        widget_manager->update(delta);
        return;
    }

    // Waiting is finished, switch to loading
    // ======================================
    widget_manager->setWgtText(WTOK_MSG, _("Loading race..."));
    widget_manager->update(delta);

    // We can't do the actual loading etc. in the first call here, since then
    // the text 'loading' would not be displayed. So a simple state variable
    // 'is_first_frame' is used to make sure that the text is displayed 
    // before initiating the loading of the race.
    if(!m_is_first_frame)
    {
        if(network_manager->getMode()==NetworkManager::NW_SERVER)
        {
            network_manager->sendRaceInformationToClients();
        } 
#ifdef XODK
        // A bar in the box as the race loads (World ends it when the race is
        // ready, before this menu goes).
        XboxLoading::beginWith(drawLoading);
        ssgXodkLoadProgress = XboxLoading::raceProgress;
#endif
        race_manager->startNew();
    }
    m_is_first_frame = false;

}   // update

