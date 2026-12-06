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
#  include "audio/sfx_manager.hpp"
#  include "audio/sfx_base.hpp"
#endif

enum WidgetTokens
{
    WTOK_TITLE,

    WTOK_MUSIC,
    WTOK_SFX,
#ifdef XODK
    WTOK_ENGINE,
#endif

    WTOK_QUIT,
};

ConfigSound::ConfigSound()
{
    widget_manager->switchOrder();
    widget_manager->addTitleWgt(WTOK_TITLE, 50, 7, _("Sound Settings"));
    widget_manager->hideWgtRect(WTOK_TITLE);

    widget_manager->setInitialActivationState(true);
#ifdef XODK
    // Music and effects volumes, 0 (off) to 10 (full), and the engines as a
    // proportion of the effects (PORT_NOTES.md, the Sound menu's volumes):
    // left and right on the D-pad.
    m_move_preview   = sfx_manager->newFlatSFX(SFXManager::SOUND_MOVE_MENU);
    m_engine_preview = sfx_manager->newFlatSFX(SFXManager::SOUND_ENGINE_SMALL);
    m_engine_left    = 0;
    widget_manager->addTextButtonWgt( WTOK_MUSIC,  50, 7, "" );
    widget_manager->addTextButtonWgt( WTOK_SFX,    50, 7, "" );
    widget_manager->addTextButtonWgt( WTOK_ENGINE, 50, 7, "" );
    showVolumes();
#else
    if( user_config->doMusic() )
    {
        widget_manager->addTextButtonWgt( WTOK_MUSIC, 50, 7, _("Turn off music"));
    }
    else
    {
        widget_manager->addTextButtonWgt( WTOK_MUSIC, 50, 7, _("Turn on music"));
    }

    if( user_config->doSFX() )
    {
        widget_manager->addTextButtonWgt( WTOK_SFX, 50, 7, _("Turn off sound effects"));
    }
    else
    {
        widget_manager->addTextButtonWgt( WTOK_SFX, 50, 7, _("Turn on sound effects"));
    }
#endif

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
    sfx_manager->deleteSFX(m_move_preview);
    sfx_manager->deleteSFX(m_engine_preview);
    // Options saves when it is left; this keeps the setting after an IGR too.
    user_config->saveConfig();
#endif
}

#ifdef XODK
//-----------------------------------------------------------------------------
void ConfigSound::showVolumes()
{
    char text[48];
    const int music = user_config->getMusicVolume(), sfx = user_config->getEffectsVolume();
    if (music == 0) snprintf(text, sizeof(text), "Music volume  < off >");
    else            snprintf(text, sizeof(text), "Music volume  < %d >", music);
    widget_manager->setWgtText(WTOK_MUSIC, text);
    if (sfx == 0)   snprintf(text, sizeof(text), "Effects volume  < off >");
    else            snprintf(text, sizeof(text), "Effects volume  < %d >", sfx);
    widget_manager->setWgtText(WTOK_SFX, text);
    snprintf(text, sizeof(text), "Engine level  < %d >", user_config->getEngineVolume());
    widget_manager->setWgtText(WTOK_ENGINE, text);
}

//-----------------------------------------------------------------------------
/** One step of a row's volume: the music stops at 0 and plays above it, the
 *  effects likewise; each effects step plays the menu sound, each engine step
 *  an engine for a second. */
void ConfigSound::changeVolume(int row, int step)
{
    int old_volume = row == WTOK_MUSIC ? user_config->getMusicVolume()
                   : row == WTOK_SFX   ? user_config->getEffectsVolume()
                                       : user_config->getEngineVolume();
    int v = old_volume + step;
    if (v < 0)  v = 0;
    if (v > 10) v = 10;
    if (v == old_volume) return;
    if (row == WTOK_MUSIC)
    {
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
    }
    else if (row == WTOK_SFX)
    {
        user_config->setEffectsVolume(v);
        XboxAudio::setEffectsLevel(v / 10.0f);
        user_config->setSFX(v > 0 ? UserConfig::UC_ENABLE : UserConfig::UC_DISABLE);
        if (v > 0) m_move_preview->play();
        printf("STK: effects volume %d\n", v);
    }
    else
    {
        user_config->setEngineVolume(v);
        XboxAudio::setEngineLevel(v / 10.0f);
        if (m_engine_left <= 0)
        {
            m_engine_preview->speed(1.0f);
            m_engine_preview->loop();
            m_engine_preview->play();
        }
        m_engine_left = 1.0f;
        printf("STK: engine level %d\n", v);
    }
    showVolumes();
}

//-----------------------------------------------------------------------------
void ConfigSound::update(float dt)
{
    if (m_engine_left > 0)
    {
        m_engine_left -= dt;
        if (m_engine_left <= 0) m_engine_preview->stop();
    }
    BaseGUI::update(dt);
}

//-----------------------------------------------------------------------------
void ConfigSound::handle(GameAction ga, int value)
{
    const int row = widget_manager->getSelectedWgt();
    if (!value && (row == WTOK_MUSIC || row == WTOK_SFX || row == WTOK_ENGINE) &&
        (ga == GA_CURSOR_LEFT || ga == GA_CURSOR_RIGHT))
    {
        changeVolume(row, ga == GA_CURSOR_LEFT ? -1 : 1);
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
#ifdef XODK
    case WTOK_MUSIC:
    case WTOK_SFX:
    case WTOK_ENGINE:
        // A on a volume: nothing (left and right change it).
        break;
#else
    case WTOK_MUSIC:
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
#endif
    case WTOK_QUIT:
        menu_manager->popMenu();
        break;
    default: break;
    }
}



