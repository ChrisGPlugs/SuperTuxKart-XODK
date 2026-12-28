//  $Id: config_display.cpp 3083 2009-01-30 04:56:50Z hikerstk $
//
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

#include "config_display.hpp"
#include <algorithm>

#if defined(WIN32) && !defined(__CYGWIN__)
#  define snprintf _snprintf
#endif

#include "main_loop.hpp"
#include "widget_manager.hpp"
#include "user_config.hpp"
#include "menu_manager.hpp"
#include "sdldrv.hpp"
#include "utils/translation.hpp"
#ifdef XODK
#  include "xbox/xbox_platform.hpp"
#  include <cstdio>
#  include <xodk/title/title.hpp>
#endif


enum WidgetTokens
{
    WTOK_TITLE,

    WTOK_FULLSCREEN,
    WTOK_NEXT_BACKGROUND,
#ifdef XODK
    WTOK_NITRO,
    WTOK_NITRO_FADE,
    WTOK_SMOKE,
    WTOK_SMOKE_DENSITY,
    WTOK_COLOUR,
#endif
    WTOK_INCR_RES,
    WTOK_DECR_RES,
    WTOK_CURRENT_RES,
    WTOK_APPLY_RES,
    WTOK_CLEAR_BLACKLIST,

    WTOK_QUIT
};

ConfigDisplay::ConfigDisplay()
{
    getScreenModes(); //Fill the vector m_sizes with possible resolutions

    m_curr_width = m_sizes[m_curr_res].first;
    m_curr_height = m_sizes[m_curr_res].second;

    widget_manager->switchOrder();
    widget_manager->addTitleWgt( WTOK_TITLE, 60, 7, _("Display Settings"));
    widget_manager->hideWgtRect(WTOK_TITLE);
    
#ifdef XODK
    // The console has no windows: no "Window mode" button (its place is kept).
    widget_manager->addEmptyWgt( WTOK_FULLSCREEN, 1, 7);
#else
    if( isBlacklisted( m_curr_width, m_curr_height ))
    {
        widget_manager->addEmptyWgt( WTOK_FULLSCREEN, 1, 7);

        if (user_config->m_fullscreen)
        {
            std::cerr << "Warning: current screen mode is blacklisted.\n";
        }
    }
    else
    {
        if(user_config->m_fullscreen)
        {
            widget_manager->addTextButtonWgt( WTOK_FULLSCREEN, 60, 7,
                _("Window mode"));
        }
        else
        {
            widget_manager->addTextButtonWgt( WTOK_FULLSCREEN, 60, 7,
                _("Fullscreen mode"));
        }
    }
#endif

    widget_manager->addTextButtonWgt(WTOK_NEXT_BACKGROUND, 60, 7, _("Next background"));
#ifdef XODK
    // The nitro effect: classic (upstream's) or modern (PORT_NOTES.md):
    // left, right or A on the D-pad.
    widget_manager->addTextButtonWgt(WTOK_NITRO, 60, 7, "");
    // The nitro's particles fade out (on) or not (off, upstream's look).
    widget_manager->addTextButtonWgt(WTOK_NITRO_FADE, 60, 7, "");
    widget_manager->addTextButtonWgt(WTOK_SMOKE, 60, 7, "");
    // The modern smoke's density: left and right by 10 %, A up by 10 % and
    // round to 10 %.
    widget_manager->addTextButtonWgt(WTOK_SMOKE_DENSITY, 60, 7, "");
    showNitroStyle();
    // The screen's colour, 32 or 16 bits: left, right or A pick it; A on a
    // choice other than the one in use saves it and restarts the game, as the
    // screen is made once (sdldrv.cpp).
    widget_manager->addTextButtonWgt(WTOK_COLOUR, 60, 7, "");
    m_colour_choice = user_config->getColourBitsInUse();
    showColour();
#endif
    widget_manager->addEmptyWgt( WidgetManager::WGT_NONE, 60, 2 );

#ifdef XODK
    // The screen size is picked like the effects: "Resolution  < 720x480 >"
    // (left, right or A: the next of the sizes this console offers), then
    // Apply (the user's request; upstream: Current, Increase, Decrease).
    widget_manager->addTextButtonWgt( WTOK_INCR_RES, 60, 7, "");
    widget_manager->addEmptyWgt( WidgetManager::WGT_NONE, 1, 2 );
    widget_manager->addTextButtonWgt( WTOK_APPLY_RES, 60, 7, _("Apply"));
    showResolution();
#else
    char msg [MAX_MESSAGE_LENGTH];
    //I18N: displays current resolution
    snprintf( msg, MAX_MESSAGE_LENGTH, _("Current: %dx%d"), m_curr_width, m_curr_height );
    widget_manager->addTextWgt( WTOK_CURRENT_RES, 60, 7, msg);
    widget_manager->hideWgtRect(WTOK_CURRENT_RES);

    widget_manager->addTextButtonWgt( WTOK_INCR_RES, 60, 7,
        _("Increase Resolution"));
    widget_manager->addTextButtonWgt( WTOK_DECR_RES, 60, 7,
        _("Decrease Resolution"));

    widget_manager->addEmptyWgt( WidgetManager::WGT_NONE, 1, 2 );
    widget_manager->addTextButtonWgt( WTOK_APPLY_RES, 60, 7, _("Apply "));
#endif
    widget_manager->addEmptyWgt( WidgetManager::WGT_NONE, 1, 2 );

    widget_manager->addEmptyWgt( WTOK_CLEAR_BLACKLIST, 60, 7);
    widget_manager->setWgtText( WTOK_CLEAR_BLACKLIST,
        _("Clear from Blacklist") );

    widget_manager->addEmptyWgt( WidgetManager::WGT_NONE, 1, 2 );

    widget_manager->addTextButtonWgt( WTOK_QUIT, 60, 7, STK_PRESS_TO_GO_BACK);
    widget_manager->setWgtTextSize( WTOK_QUIT, WGT_FNT_SML );

    widget_manager->layout( WGT_AREA_ALL );
}

//-----------------------------------------------------------------------------
ConfigDisplay::~ConfigDisplay()
{
    widget_manager->reset();
#ifdef XODK
    // Options saves when it is left; this keeps the setting after an IGR too.
    user_config->saveConfig();
#endif
}

#ifdef XODK
//-----------------------------------------------------------------------------
void ConfigDisplay::showNitroStyle()
{
    widget_manager->setWgtText(WTOK_NITRO,
        user_config->getNitroStyle() == UserConfig::NITRO_MODERN
        ? "Nitro effect  < Modern >" : "Nitro effect  < Classic >");
    widget_manager->setWgtText(WTOK_SMOKE,
        user_config->getSmokeStyle() == UserConfig::NITRO_MODERN
        ? "Smoke effect  < Modern >" : "Smoke effect  < Classic >");
    widget_manager->setWgtText(WTOK_NITRO_FADE,
        user_config->getNitroFade() ? "Nitro fade  < On >" : "Nitro fade  < Off >");
    char msg[MAX_MESSAGE_LENGTH];
    snprintf(msg, MAX_MESSAGE_LENGTH, "Smoke density  < %d%% >", user_config->getSmokeDensity());
    widget_manager->setWgtText(WTOK_SMOKE_DENSITY, msg);
}

//-----------------------------------------------------------------------------
/** The colour row: "Colour  < 16-bit >", with "A: restart" when it is
 *  not the colour in use. */
void ConfigDisplay::showColour()
{
    const bool now = m_colour_choice == user_config->getColourBitsInUse();
    widget_manager->setWgtText(WTOK_COLOUR,
        m_colour_choice == 16 ? (now ? "Colour  < 16-bit >" : "Colour  < 16-bit >  A: restart")
                              : (now ? "Colour  < 32-bit >" : "Colour  < 32-bit >  A: restart"));
}

//-----------------------------------------------------------------------------
/** The size row ("< 720x480 >", "(now)" when it is the size in use) and the
 *  Apply button ("Apply 720x480" when another size is picked). */
void ConfigDisplay::showResolution()
{
    char msg[MAX_MESSAGE_LENGTH];
    const int w = m_sizes[m_curr_res].first, h = m_sizes[m_curr_res].second;
    const bool now = w == m_curr_width && h == m_curr_height;
    snprintf(msg, MAX_MESSAGE_LENGTH, now ? "Resolution  < %dx%d >  (now)" : "Resolution  < %dx%d >", w, h);
    widget_manager->setWgtText(WTOK_INCR_RES, msg);
    if (now) snprintf(msg, MAX_MESSAGE_LENGTH, "%s", _("Apply"));
    else     snprintf(msg, MAX_MESSAGE_LENGTH, _("Apply %dx%d"), w, h);
    widget_manager->setWgtText(WTOK_APPLY_RES, msg);
}

//-----------------------------------------------------------------------------
void ConfigDisplay::handle(GameAction ga, int value)
{
    const int row = widget_manager->getSelectedWgt();
    if (!value && row == WTOK_INCR_RES &&
        (ga == GA_CURSOR_LEFT || ga == GA_CURSOR_RIGHT))
    {
        const int n = (int)m_sizes.size();
        m_curr_res = (m_curr_res + (ga == GA_CURSOR_LEFT ? n - 1 : 1)) % n;
        showResolution();
        return;
    }
    if (!value && row == WTOK_SMOKE_DENSITY &&
        (ga == GA_CURSOR_LEFT || ga == GA_CURSOR_RIGHT))
    {
        int density = user_config->getSmokeDensity() + (ga == GA_CURSOR_LEFT ? -10 : 10);
        if (density < 10)  density = 10;
        if (density > 100) density = 100;
        user_config->setSmokeDensity(density);
        showNitroStyle();
        return;
    }
    if (!value && row == WTOK_COLOUR &&
        (ga == GA_CURSOR_LEFT || ga == GA_CURSOR_RIGHT))
    {
        m_colour_choice = m_colour_choice == 16 ? 32 : 16;
        showColour();
        return;
    }
    if (!value && (row == WTOK_NITRO || row == WTOK_NITRO_FADE || row == WTOK_SMOKE) &&
        (ga == GA_CURSOR_LEFT || ga == GA_CURSOR_RIGHT))
    {
        select();   // two choices: either way switches
        return;
    }
    BaseGUI::handle(ga, value);
}
#endif

//-----------------------------------------------------------------------------
void ConfigDisplay::select()
{
    switch ( widget_manager->getSelectedWgt() )
    {
    case WTOK_FULLSCREEN:
        inputDriver->toggleFullscreen();
        if( user_config->m_fullscreen )
        {
            menu_manager->pushMenu( MENUID_RESOLUTION_CONFIRM_WIN );
        }
        else
        {
#if defined(WIN32) ||defined(__CYGWIN__)
            // Problem: on windows the textures etc. are deleted
            // so we have to reload this object again (since all display
            // lists in the widget were deleted). So we force to re-create
            // this object by first pushing it from the menu stack, and
            // then adding it again.
            menu_manager->popMenu();
            menu_manager->pushMenu(MENUID_CONFIG_DISPLAY);
            return;
#else
            //FIXME: maybe instead of 'Fullscreen mode' something like
            //'Switch to fullscreen mode' would be more user friendly?
            widget_manager->setWgtText(WTOK_FULLSCREEN, _("Fullscreen mode"));
#endif
        }
        changeApplyButton();
        break;
#ifdef XODK
    case WTOK_NITRO:
        user_config->setNitroStyle(
            user_config->getNitroStyle() == UserConfig::NITRO_MODERN
            ? UserConfig::NITRO_CLASSIC : UserConfig::NITRO_MODERN);
        showNitroStyle();
        printf("STK: nitro effect %s\n", user_config->getNitroStyle() == UserConfig::NITRO_MODERN
               ? "modern" : "classic");
        break;
    case WTOK_SMOKE:
        user_config->setSmokeStyle(
            user_config->getSmokeStyle() == UserConfig::NITRO_MODERN
            ? UserConfig::NITRO_CLASSIC : UserConfig::NITRO_MODERN);
        showNitroStyle();
        printf("STK: smoke effect %s\n", user_config->getSmokeStyle() == UserConfig::NITRO_MODERN
               ? "modern" : "classic");
        break;
#endif
#ifdef XODK
    case WTOK_NITRO_FADE:
        user_config->setNitroFade(!user_config->getNitroFade());
        showNitroStyle();
        printf("STK: nitro fade %s\n", user_config->getNitroFade() ? "on" : "off");
        break;
    case WTOK_SMOKE_DENSITY:
        user_config->setSmokeDensity(user_config->getSmokeDensity() >= 100 ? 10
                                     : user_config->getSmokeDensity() + 10);
        showNitroStyle();
        printf("STK: smoke density %d%%\n", user_config->getSmokeDensity());
        break;
    case WTOK_COLOUR:
        if (m_colour_choice == user_config->getColourBitsInUse())
        {
            m_colour_choice = m_colour_choice == 16 ? 32 : 16;
            showColour();
            break;
        }
        {
            // Saved, then the game starts again from its own image with the new screen.
            user_config->setColourBits(m_colour_choice);
            user_config->saveConfig();
            printf("STK: screen colour %d-bit from the next start: restarting\n", m_colour_choice);
            char path[260];
            if (xodk::title::GetImagePath(path, sizeof(path)) && xodk::title::LaunchTitle(path, nullptr))
                break;
            printf("STK: the restart failed; the colour applies from the next start\n");
        }
        break;
#endif
    case WTOK_NEXT_BACKGROUND:
        user_config->nextBackgroundIndex();
        main_loop->loadBackgroundImages();
        break;
    case WTOK_INCR_RES:
#ifdef XODK
        // A on the size row: the next size, round to the first.
        m_curr_res = (m_curr_res + 1) % (int)m_sizes.size();
        showResolution();
        break;
#endif
        {
            const int NUM_RES = (int)m_sizes.size();
            m_curr_res = std::min(NUM_RES - 1, m_curr_res + 1);

            if ( user_config->m_fullscreen &&
                isBlacklisted( m_curr_width, m_curr_height ))
            {
                showBlacklistButtons();
            }
            else changeApplyButton();
        }
        break;

    case WTOK_DECR_RES:
        m_curr_res = std::max(0,m_curr_res-1);
        if ( user_config->m_fullscreen &&
            isBlacklisted( m_curr_width, m_curr_height ))
        {
            showBlacklistButtons();
        }
        else changeApplyButton();
        break;

    case WTOK_APPLY_RES:
#ifdef XODK
        // XODK cannot change the video mode while the GPU shows frames: the
        // size is saved and the game starts again with it. Only sizes this
        // console offers are listed (640x480, and 720p with 128 MB), and a
        // saved size it does not offer falls back to 640x480 (sdldrv.cpp).
        if (m_curr_width != m_sizes[m_curr_res].first ||
            m_curr_height != m_sizes[m_curr_res].second)
        {
            const int old_width = user_config->m_width, old_height = user_config->m_height;
            const bool old_chosen = user_config->m_xodk_size_chosen;
            user_config->m_width  = user_config->m_prev_width  = m_sizes[m_curr_res].first;
            user_config->m_height = user_config->m_prev_height = m_sizes[m_curr_res].second;
            user_config->m_xodk_size_chosen = true;   // no longer 720p by default (sdldrv.cpp)
            user_config->m_crashed = false;
            user_config->saveConfig();
            XboxPlatform::restart("new screen size");
            user_config->m_width  = user_config->m_prev_width  = old_width;
            user_config->m_height = user_config->m_prev_height = old_height;
            user_config->m_xodk_size_chosen = old_chosen;
            user_config->saveConfig();
        }
        break;
#endif
        if (m_curr_width != m_sizes[m_curr_res].first ||
            m_curr_height != m_sizes[m_curr_res].second)
        {
            changeResolution(m_sizes[m_curr_res].first,m_sizes[m_curr_res].second/*, false*/);

            if (user_config->m_fullscreen)
            {
                menu_manager->pushMenu(MENUID_RESOLUTION_CONFIRM_FS);
            }
            else
            {
                char msg [MAX_MESSAGE_LENGTH];
                snprintf (msg, MAX_MESSAGE_LENGTH, "Current: %dx%d",
                user_config->m_width, user_config->m_height);
                widget_manager->setWgtText(WTOK_CURRENT_RES, msg);

                if ( isBlacklisted( user_config->m_width,
                    user_config->m_height ))
                {
                    widget_manager->hideWgtText(WTOK_FULLSCREEN);
                    widget_manager->hideWgtRect(WTOK_FULLSCREEN);
                    widget_manager->deactivateWgt(WTOK_FULLSCREEN);
                }
                else
                {
                    widget_manager->setWgtText(WTOK_FULLSCREEN, _("Fullscreen mode"));
                    widget_manager->showWgtText(WTOK_FULLSCREEN);
                    widget_manager->showWgtRect(WTOK_FULLSCREEN);
                    widget_manager->activateWgt(WTOK_FULLSCREEN);
                }
                widget_manager->layout();

                user_config->m_prev_width = m_curr_width = user_config->m_width;
                user_config->m_prev_height = m_curr_height = user_config->m_height;
            }
        }
        break;

    case WTOK_CLEAR_BLACKLIST:
        {
            const int NUM_BLACKLISTED = (int)user_config->m_blacklist_res.size();
            int black_width, black_height = 0;
            int id = -1;

            for ( int i = 0; i < NUM_BLACKLISTED; ++i )
            {
                sscanf(user_config->m_blacklist_res[i].c_str(),
                       "%dx%d",& black_width, & black_height);

                if ( m_sizes[m_curr_res].first == black_width &&
                     m_sizes[m_curr_res].second == black_height )
                {
                    id = i;
                    break;
                }
            }

            if( id != -1 )
            {
                user_config->m_blacklist_res.erase(
                    user_config->m_blacklist_res.begin() + id );
            }
            else
            {
                std::cerr << "Warning: tried to erase a resolution that " <<
                    "is not blacklisted.\n";
            }
        }

        changeApplyButton();
        widget_manager->layout();
        break;

    case WTOK_QUIT:
        menu_manager->popMenu();
        break;

    default: break;
    }
}

//-----------------------------------------------------------------------------
void ConfigDisplay::changeResolution(int width, int height/*, bool reverse*/)
{
    if (/*!reverse && */user_config->m_fullscreen )
    {
        //store previous width and height
        user_config->m_prev_width = user_config->m_width;
        user_config->m_prev_height = user_config->m_height;
    }

    //change to new height and width
    user_config->m_width = width;
    user_config->m_height = height;

#if 0
    // if returning to prev res, change m_crashed to false as we didn't crash and save config
    if (reverse && user_config->m_fullscreen)
    {
        user_config->m_crashed = false;
        user_config->saveConfig();
    }
#endif

    if (/*!reverse && */user_config->m_fullscreen )
    {
        // Store settings in user config file in case new video mode
        // causes a crash
        user_config->m_crashed = true;
        user_config->saveConfig();
    }

    inputDriver->setVideoMode();
    glViewport(0,0,user_config->m_width, user_config->m_height);
}

/**This gets the available screen resolutions available on the hardware and
 * populates a vector with them.
 */
void ConfigDisplay::getScreenModes()
{
    SDL_Rect **modes = SDL_ListModes( NULL, SDL_OPENGL | SDL_FULLSCREEN | SDL_HWSURFACE );

    if (modes == NULL)
    {
        std::cerr << "No fullscreen modes available.\n";

        loadDefaultModes();

        //FIXME: blacklist all resolutions

    }
    else if (modes == (SDL_Rect **)-1) //Any screen size can be used
    {
        loadDefaultModes();
    }
    else
    {
        //modes[i] is used as the breaking condition because that's how SDL's
        //docs use it in their examples.
        for (int i = 0; modes[i]; ++i)
        {
            m_sizes.push_back (std::pair <int, int> (modes[i]->w,
                modes[i]->h));
        }

        std::sort (m_sizes.begin(), m_sizes.end());

        //Prevent use of very small resolutions
        const int MIN_WIDTH = 640;
        const int MIN_HEIGHT = 480;
        const int NUM_RES = (int)m_sizes.size();

        for (int i = NUM_RES - 1; i >= 0; --i)
        {
            if ( m_sizes[i].first < MIN_WIDTH )
            {
                //Remove the resolutions with a width smaller than MIN_WIDTH
                m_sizes.erase( m_sizes.begin(), m_sizes.begin() + i + 1 );
                break;
            }
            else if ( m_sizes[i].first == MIN_WIDTH &&
                m_sizes[i].second < MIN_HEIGHT )
            {
                m_sizes.erase( m_sizes.begin(), m_sizes.begin() + i + 1 );
                break;
            }
        }
    }

    //Set the same resolution as the one in the config file; if it's not
    //found, set it to the lowest resolution available as a sane default.
    m_curr_res = -1;
    const int NUM_RES = (int)m_sizes.size();

    for (int i = 0; i < NUM_RES; ++i)
    {
        if (m_sizes[i].first == user_config->m_width
         && m_sizes[i].second == user_config->m_height)
        {
            m_curr_res = i;
            return;
        }
    }

    m_curr_res = 0;
}

//-----------------------------------------------------------------------------
void ConfigDisplay::changeApplyButton()
{
    // change Apply button text
    char msg [MAX_MESSAGE_LENGTH];
    snprintf(msg, MAX_MESSAGE_LENGTH, _("Apply %dx%d"),
      m_sizes[m_curr_res].first,m_sizes[m_curr_res].second);
    widget_manager->setWgtText(WTOK_APPLY_RES, msg);
    widget_manager->activateWgt(WTOK_APPLY_RES);

    // hide Remove from blacklist button
    widget_manager->hideWgtRect(WTOK_CLEAR_BLACKLIST);
    widget_manager->hideWgtText(WTOK_CLEAR_BLACKLIST);
    widget_manager->deactivateWgt(WTOK_CLEAR_BLACKLIST);
}

//-----------------------------------------------------------------------------
bool ConfigDisplay::isBlacklisted(int width, int height)
{
    int black_width, black_height;
    const int NUM_BLACKLISTED = (int)user_config->m_blacklist_res.size();

    for (int i = 0; i < NUM_BLACKLISTED; ++i)
    {
        sscanf(user_config->m_blacklist_res[i].c_str(),
        "%dx%d", &black_width, &black_height );

        if (width == black_width && height == black_height) return true;
    }

    return false;

}

//-----------------------------------------------------------------------------
void ConfigDisplay::showBlacklistButtons()
{
    //change Apply button to Blacklisted button
    char msg [MAX_MESSAGE_LENGTH];
    snprintf(msg, MAX_MESSAGE_LENGTH, _("%dx%d Blacklisted"),
      m_sizes[m_curr_res].first,m_sizes[m_curr_res].second);
    widget_manager->setWgtText(WTOK_APPLY_RES, msg);
    widget_manager->deactivateWgt(WTOK_APPLY_RES);

    //show Remove from blacklist button
    widget_manager->showWgtRect( WTOK_CLEAR_BLACKLIST);
    widget_manager->showWgtText( WTOK_CLEAR_BLACKLIST);
    widget_manager->activateWgt( WTOK_CLEAR_BLACKLIST);
}

/** loadDefaultModes() populates our list of resolutios manually, sorted from
 *  smallest to biggest, first on the width, then the height. Useful when
 *  no fullscreen resolutions are available or when any resolution is
 *  available. The list of resolutions is taken from
 *  http://www.tamingthebeast.net/blog/web-development/screen-resolution-statistics-0907.htm
 */
void ConfigDisplay::loadDefaultModes()
{
    m_sizes.clear();

    m_sizes.push_back( std::pair <int, int> (800, 600) );  // 4:3
    m_sizes.push_back( std::pair <int, int> (1024, 768) ); // 4:3
    m_sizes.push_back( std::pair <int, int> (1152, 864) ); // 4:3
    m_sizes.push_back( std::pair <int, int> (1280, 768) ); // 5:3
    m_sizes.push_back( std::pair <int, int> (1280, 800) ); // 8:5
    m_sizes.push_back( std::pair <int, int> (1280, 960) ); // 4:3
    m_sizes.push_back( std::pair <int, int> (1280, 1024) );// 5:4
    m_sizes.push_back( std::pair <int, int> (1440, 900) ); // 8:5
    m_sizes.push_back( std::pair <int, int> (1680, 1050) );// 8:5
    m_sizes.push_back( std::pair <int, int> (1920, 1200) );// 8:5
};

