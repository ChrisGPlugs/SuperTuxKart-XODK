//  $Id: num_players.cpp 3034 2009-01-23 05:23:22Z hikerstk $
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

#include "gui/num_players.hpp"

#include "race_manager.hpp"
#include "user_config.hpp"
#include "xbox/xbox_platform.hpp"
#include <cstdio>
#include "gui/menu_manager.hpp"
#include "gui/widget_manager.hpp"
#include "network/network_manager.hpp"
#include "utils/translation.hpp"

enum WidgetTokens
{
    WTOK_PLAYER_2 = 2,
    WTOK_PLAYER_3,
    WTOK_PLAYER_4,

    WTOK_QUIT,
#ifdef XODK
    WTOK_PLAYER_2_SIDE   // two players side by side (the user, 2026-12-28)
#endif
};

NumPlayers::NumPlayers()
{
    widget_manager->switchOrder();
#ifdef XODK
    // Two players one above the other (upstream's split) or side by side.
    widget_manager->addTextButtonWgt( WTOK_PLAYER_2, 50, 7, "Two Players, top and bottom" );
    widget_manager->addTextButtonWgt( WTOK_PLAYER_2_SIDE, 50, 7, "Two Players, side by side" );
    widget_manager->addTextButtonWgt( WTOK_PLAYER_3, 50, 7, _("Three Players") );
    widget_manager->addTextButtonWgt( WTOK_PLAYER_4, 50, 7, _("Four Players") );
    widget_manager->addEmptyWgt( WidgetManager::WGT_NONE, 50, 7 );
    widget_manager->addTextButtonWgt( WTOK_QUIT, 50, 7, STK_PRESS_TO_GO_BACK );
    widget_manager->setWgtTextSize( WTOK_QUIT, WGT_FNT_SML );
    widget_manager->layout(WGT_AREA_ALL);
    // The split that suits the TV comes up selected (the user): side by side on a widescreen picture (each view nearly
    // square), top and bottom on 4:3. Coming back to the menu keeps the entry last used.
    widget_manager->setSelectedWgt(XboxPlatform::screenAspect() > 1.5f ? WTOK_PLAYER_2_SIDE : WTOK_PLAYER_2);
    return;
#endif
    widget_manager->addTextButtonWgt( WTOK_PLAYER_2, 35, 7, _("Two Players") );
    widget_manager->addTextButtonWgt( WTOK_PLAYER_3, 35, 7, _("Three Players") );
    widget_manager->addTextButtonWgt( WTOK_PLAYER_4, 35, 7, _("Four Players") );

    widget_manager->addEmptyWgt( WidgetManager::WGT_NONE, 35, 7 );

    widget_manager->addTextButtonWgt( WTOK_QUIT, 35, 7,
        STK_PRESS_TO_GO_BACK );
    widget_manager->setWgtTextSize( WTOK_QUIT, WGT_FNT_SML );

    widget_manager->layout(WGT_AREA_ALL);
}

// -----------------------------------------------------------------------------
NumPlayers::~NumPlayers()
{
    widget_manager->reset() ;
}

// -----------------------------------------------------------------------------
void NumPlayers::select()
{
    switch ( widget_manager->getSelectedWgt() )
    {
#ifdef XODK
    case WTOK_PLAYER_2_SIDE:
        user_config->m_xodk_split_vertical = true;
        race_manager->setNumLocalPlayers(2);
        printf("STK: two players, side by side\n");
        menu_manager->pushMenu(MENUID_GAMEMODE);
        break;
#endif
    case WTOK_PLAYER_2:
    case WTOK_PLAYER_3:
    case WTOK_PLAYER_4:
#ifdef XODK
        if (widget_manager->getSelectedWgt() == WTOK_PLAYER_2)
        {
            user_config->m_xodk_split_vertical = false;
            printf("STK: two players, top and bottom\n");
        }
#endif
        race_manager->setNumLocalPlayers(widget_manager->getSelectedWgt());
        if(network_manager->getMode()==NetworkManager::NW_CLIENT)
            menu_manager->pushMenu(MENUID_CHARSEL_P1);
        else
            menu_manager->pushMenu(MENUID_GAMEMODE);
        break;
    case WTOK_QUIT:
        menu_manager->popMenu();
        break;
    default:
        break;
    }
}



