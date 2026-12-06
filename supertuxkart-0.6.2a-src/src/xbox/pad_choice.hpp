//  SuperTuxKart for the Xbox (XODK): Player Config's first step, choosing the
//  player's controller (PORT_NOTES.md, choosing the controller).
#ifndef HEADER_XBOX_PAD_CHOICE_HPP
#define HEADER_XBOX_PAD_CHOICE_HPP

#include "gui/base_gui.hpp"

/** "Player N: press A on your controller": the pad that presses A becomes the
 *  player's (a player who had it gets this player's old one), then Player
 *  Config opens, hearing that pad only. B goes back. */
class XboxPadChoice : public BaseGUI
{
public:
    XboxPadChoice(int player);
    ~XboxPadChoice();

    void select();
    void handle(GameAction, int);

private:
    int m_player;   // 0-3
};

#endif
