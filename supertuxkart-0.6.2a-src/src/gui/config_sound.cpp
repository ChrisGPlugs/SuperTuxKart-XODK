//  $Id: config_sound.cpp 3034 2009-01-23 05:23:22Z hikerstk $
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

#include "user_config.hpp"
#include "gui/config_sound.hpp"
#include "gui/menu_manager.hpp"
#include "gui/widget_manager.hpp"
#include "audio/sound_manager.hpp"
#include "utils/translation.hpp"
#ifdef XODK
#  include <cstdio>
#  include "xbox/audio_mixer.hpp"
#endif

enum WidgetTokens
{
    WTOK_TITLE,

    WTOK_MUSIC,
    WTOK_SFX,

    WTOK_QUIT,
};

ConfigSound::ConfigSound()
{
    widget_manager->switchOrder();
    widget_manager->addTitleWgt(WTOK_TITLE, 50, 7, _("Sound Settings"));
    widget_manager->hideWgtRect(WTOK_TITLE);

    widget_manager->setInitialActivationState(true);
#ifdef XODK
    // The music volume, 0 (off) to 10 (full): left and right on the D-pad.
    widget_manager->addTextButtonWgt( WTOK_MUSIC, 50, 7, "" );
    showMusicVolume();
#else
    if( user_config->doMusic() )
    {
        widget_manager->addTextButtonWgt( WTOK_MUSIC, 50, 7, _("Turn off music"));
    }
    else
    {
        widget_manager->addTextButtonWgt( WTOK_MUSIC, 50, 7, _("Turn on music"));
    }
#endif

    if( user_config->doSFX() )
    {
        widget_manager->addTextButtonWgt( WTOK_SFX, 50, 7, _("Turn off sound effects"));
    }
    else
    {
        widget_manager->addTextButtonWgt( WTOK_SFX, 50, 7, _("Turn on sound effects"));
    }

    widget_manager->addEmptyWgt( WidgetManager::WGT_NONE, 1, 5);

    widget_manager->addTextButtonWgt(WTOK_QUIT, 50, 7,STK_PRESS_TO_GO_BACK);
    widget_manager->setWgtTextSize(WTOK_QUIT, WGT_FNT_SML);

    widget_manager->layout(WGT_AREA_ALL);
}

//-----------------------------------------------------------------------------
ConfigSound::~ConfigSound()
{
    widget_manager->reset();
#ifdef XODK
    // Options saves when it is left; this keeps the setting after an IGR too.
    user_config->saveConfig();
#endif
}

#ifdef XODK
//-----------------------------------------------------------------------------
void ConfigSound::showMusicVolume()
{
    char text[48];
    const int v = user_config->getMusicVolume();
    if (v == 0) snprintf(text, sizeof(text), "Music volume  < off >");
    else        snprintf(text, sizeof(text), "Music volume  < %d >", v);
    widget_manager->setWgtText(WTOK_MUSIC, text);
}

//-----------------------------------------------------------------------------
/** One step of the music volume; at 0 the music stops, above it plays. */
void ConfigSound::changeMusicVolume(int step)
{
    const int old_volume = user_config->getMusicVolume();
    int v = old_volume + step;
    if (v < 0)  v = 0;
    if (v > 10) v = 10;
    if (v == old_volume) return;
    user_config->setMusicVolume(v);
    XboxAudio::setMusicLevel(v / 10.0f);
    if (v == 0)
    {
        user_config->setMusic(UserConfig::UC_DISABLE);
        sound_manager->stopMusic();
    }
    else if (old_volume == 0)
    {
        user_config->setMusic(UserConfig::UC_ENABLE);
        sound_manager->startMusic(sound_manager->getCurrentMusic());
    }
    printf("STK: music volume %d\n", v);
    showMusicVolume();
}

//-----------------------------------------------------------------------------
void ConfigSound::handle(GameAction ga, int value)
{
    if (!value && widget_manager->getSelectedWgt() == WTOK_MUSIC &&
        (ga == GA_CURSOR_LEFT || ga == GA_CURSOR_RIGHT))
    {
        changeMusicVolume(ga == GA_CURSOR_LEFT ? -1 : 1);
        return;
    }
    BaseGUI::handle(ga, value);
}
#endif

//-----------------------------------------------------------------------------
void ConfigSound::select()
{
    switch ( widget_manager->getSelectedWgt())
    {
    case WTOK_MUSIC:
#ifdef XODK
        // A on the music volume: nothing (left and right change it).
        break;
#endif
        if(user_config->doMusic())
        {
            user_config->setMusic(UserConfig::UC_DISABLE);
            widget_manager->setWgtText(WTOK_MUSIC, _("Turn on music"));
            sound_manager->stopMusic();
        }
        else
        {
            user_config->setMusic(UserConfig::UC_ENABLE);
            widget_manager->setWgtText(WTOK_MUSIC, _("Turn off music"));
            sound_manager->startMusic(sound_manager->getCurrentMusic());
        }
        break;
    case WTOK_SFX:
        if(user_config->doSFX())
        {
            user_config->setSFX(UserConfig::UC_DISABLE);
            widget_manager->setWgtText(WTOK_SFX, _("Turn on sound effects"));
        }
        else
        {
            user_config->setSFX(UserConfig::UC_ENABLE);
            widget_manager->setWgtText(WTOK_SFX, _("Turn off sound effects"));
        }
        break;
    case WTOK_QUIT:
        menu_manager->popMenu();
        break;
    default: break;
    }
}



