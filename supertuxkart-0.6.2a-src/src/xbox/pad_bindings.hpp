// SuperTuxKart for XODK: the controller's buttons and axes as STK's SDL 1.2 joystick layer sees them.
//
// sdl12_compat.cpp reports each SDL3 gamepad as a joystick whose buttons and axes are numbered as SDL3's
// SDL_GamepadButton and SDL_GamepadAxis. XODK maps the Duke and the Controller S to those: the White button is the
// left shoulder and the Black button the right shoulder (xodk/src/engines/sdl3/joystick/sdl_joystick.cpp). The
// triggers are axes from 0 (let go) to 32767.

#ifndef HEADER_XODK_PAD_BINDINGS_HPP
#define HEADER_XODK_PAD_BINDINGS_HPP

namespace XboxPad
{
    enum Button
    {
        A = 0, B = 1, X = 2, Y = 3, BACK = 4, GUIDE = 5, START = 6, LEFT_THUMB = 7, RIGHT_THUMB = 8,
        WHITE = 9, BLACK = 10, DPAD_UP = 11, DPAD_DOWN = 12, DPAD_LEFT = 13, DPAD_RIGHT = 14
    };
    enum Axis
    {
        LEFT_X = 0, LEFT_Y = 1, RIGHT_X = 2, RIGHT_Y = 3, LEFT_TRIGGER = 4, RIGHT_TRIGGER = 5
    };
}

#endif
