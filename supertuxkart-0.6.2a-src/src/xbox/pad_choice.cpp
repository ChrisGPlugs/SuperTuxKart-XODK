//  SuperTuxKart for the Xbox (XODK): Player Config's first step, choosing the
//  player's controller (PORT_NOTES.md, choosing the controller).
#include "xbox/pad_choice.hpp"

#include <SDL/SDL.h>
#include <cstdio>

#include "sdldrv.hpp"
#include "user_config.hpp"
#include "gui/menu_manager.hpp"
#include "gui/widget_manager.hpp"
#include "utils/translation.hpp"

namespace
{
enum WidgetTokens
{
    WTOK_TITLE,
    WTOK_NOW,
    WTOK_HINT
};
}

XboxPadChoice::XboxPadChoice(int player) : m_player(player)
{
    char text[96];
    snprintf(text, sizeof(text), "%s: press A on your controller",
             user_config->m_player[m_player].getName().c_str());
    widget_manager->switchOrder();
    widget_manager->addTitleWgt(WTOK_TITLE, 70, 7, text);
    widget_manager->hideWgtRect(WTOK_TITLE);
    widget_manager->addEmptyWgt(WidgetManager::WGT_NONE, 70, 5);

    const int pad = user_config->getPlayerPad(m_player);
    const int port = pad >= 0 ? stk_xbox_PadPort(pad) : 0;
    if (port > 0)
        snprintf(text, sizeof(text), stk_xbox_PadConnected(pad) ? "Now: controller in port %d"
                                                               : "Now: port %d (not connected)", port);
    else
        snprintf(text, sizeof(text), "Now: no controller");
    widget_manager->addTextWgt(WTOK_NOW, 70, 7, text);
    printf("STK: Player Config: player %d's controller: port %d\n", m_player + 1, port);
    widget_manager->addEmptyWgt(WidgetManager::WGT_NONE, 70, 5);
    widget_manager->addTextWgt(WTOK_HINT, 70, 7, STK_PRESS_TO_GO_BACK);
    widget_manager->setWgtTextSize(WTOK_HINT, WGT_FNT_SML);
    widget_manager->layout(WGT_AREA_ALL);
}

XboxPadChoice::~XboxPadChoice()
{
    widget_manager->reset();
}

void XboxPadChoice::select()
{
}

void XboxPadChoice::handle(GameAction ga, int value)
{
    if (m_locked || value) return;   // on release, as the other menus
    switch (ga)
    {
    case GA_ENTER:
    {
        // The pad whose button was pressed last; a key (keyboard) keeps the
        // player's pad.
        const int pad = inputDriver->getLastPad();
        if (pad >= 0)
        {
            user_config->setPlayerPad(m_player, pad);
            printf("STK: Player Config: player %d uses the controller in port %d\n",
                   m_player + 1, stk_xbox_PadPort(pad));
        }
        // In place of this screen: B in Player Config goes back to the list
        // of players.
        menu_manager->popMenu();
        menu_manager->pushMenu((MenuManagerIDs)(MENUID_CONFIG_P1 + m_player));
        break;
    }
    case GA_LEAVE:
        menu_manager->popMenu();
        break;
    default:
        break;   // no selection to move
    }
}
