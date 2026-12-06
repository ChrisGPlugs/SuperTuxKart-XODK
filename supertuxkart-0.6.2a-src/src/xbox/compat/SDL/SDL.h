// SuperTuxKart for XODK: the part of SDL 1.2 that STK 0.6.2a uses, on SDL3.
//
// STK includes <SDL/SDL.h> and calls SDL 1.2. This header gives it SDL 1.2's types, constants and event layout. Its
// functions are renamed (stk_sdl12_*) because SDL3, linked into the same title, has many functions of the same names
// with other signatures. They are implemented in src/xbox/sdl12_compat.cpp, the only file that sees SDL3's headers
// beside these.
//
// Gamepads appear as SDL 1.2 joysticks with a fixed layout (sdl12_compat.cpp says which axis and button is which).

#ifndef STK_XODK_SDL12_COMPAT_H
#define STK_XODK_SDL12_COMPAT_H

#include <stddef.h>
#include <stdint.h>

typedef uint8_t Uint8;
typedef int8_t Sint8;
typedef uint16_t Uint16;
typedef int16_t Sint16;
typedef uint32_t Uint32;
typedef int32_t Sint32;

#define SDL_LIL_ENDIAN 1234
#define SDL_BIG_ENDIAN 4321
#define SDL_BYTEORDER SDL_LIL_ENDIAN

// --- Initialisation

#define SDL_INIT_TIMER 0x00000001u
#define SDL_INIT_AUDIO 0x00000010u
#define SDL_INIT_VIDEO 0x00000020u
#define SDL_INIT_JOYSTICK 0x00000200u

#define SDL_QUERY -1
#define SDL_DISABLE 0
#define SDL_ENABLE 1

// --- Video

#define SDL_SWSURFACE 0x00000000u
#define SDL_HWSURFACE 0x00000001u
#define SDL_OPENGL 0x00000002u
#define SDL_FULLSCREEN 0x80000000u

typedef struct SDL_Rect {
    Sint16 x, y;
    Uint16 w, h;
} SDL_Rect;

// Only the fields STK reads.
typedef struct SDL_Surface {
    Uint32 flags;
    int w, h;
    Uint16 pitch;
    void *pixels;
} SDL_Surface;

typedef enum {
    SDL_GL_RED_SIZE,
    SDL_GL_GREEN_SIZE,
    SDL_GL_BLUE_SIZE,
    SDL_GL_ALPHA_SIZE,
    SDL_GL_BUFFER_SIZE,
    SDL_GL_DOUBLEBUFFER,
    SDL_GL_DEPTH_SIZE,
    SDL_GL_STENCIL_SIZE,
} SDL_GLattr;

// --- Keyboard: SDL 1.2's key values (letters and digits are their ASCII codes)

typedef enum {
    SDLK_UNKNOWN = 0,
    SDLK_BACKSPACE = 8,
    SDLK_TAB = 9,
    SDLK_RETURN = 13,
    SDLK_ESCAPE = 27,
    SDLK_SPACE = 32,
    SDLK_PLUS = 43,
    SDLK_COMMA = 44,
    SDLK_MINUS = 45,
    SDLK_PERIOD = 46,
    SDLK_SLASH = 47,
    SDLK_0 = 48, SDLK_1, SDLK_2, SDLK_3, SDLK_4, SDLK_5, SDLK_6, SDLK_7, SDLK_8, SDLK_9,
    SDLK_a = 97, SDLK_b, SDLK_c, SDLK_d, SDLK_e, SDLK_f, SDLK_g, SDLK_h, SDLK_i, SDLK_j, SDLK_k, SDLK_l, SDLK_m,
    SDLK_n, SDLK_o, SDLK_p, SDLK_q, SDLK_r, SDLK_s, SDLK_t, SDLK_u, SDLK_v, SDLK_w, SDLK_x, SDLK_y, SDLK_z,
    SDLK_DELETE = 127,
    SDLK_KP_ENTER = 271,
    SDLK_UP = 273,
    SDLK_DOWN = 274,
    SDLK_RIGHT = 275,
    SDLK_LEFT = 276,
    SDLK_INSERT = 277,
    SDLK_HOME = 278,
    SDLK_END = 279,
    SDLK_PAGEUP = 280,
    SDLK_PAGEDOWN = 281,
    SDLK_F1 = 282, SDLK_F2, SDLK_F3, SDLK_F4, SDLK_F5, SDLK_F6, SDLK_F7, SDLK_F8, SDLK_F9, SDLK_F10, SDLK_F11, SDLK_F12,
    SDLK_CAPSLOCK = 301,
    SDLK_RSHIFT = 303,
    SDLK_LSHIFT = 304,
    SDLK_RCTRL = 305,
    SDLK_LCTRL = 306,
    SDLK_RALT = 307,
    SDLK_LALT = 308,
    SDLK_LAST = 323
} SDLKey;

typedef struct SDL_keysym {
    Uint8 scancode;
    SDLKey sym;
    Uint32 mod;
    Uint16 unicode;
} SDL_keysym;

// --- Events

enum {
    SDL_NOEVENT = 0,
    SDL_ACTIVEEVENT,
    SDL_KEYDOWN,
    SDL_KEYUP,
    SDL_MOUSEMOTION,
    SDL_MOUSEBUTTONDOWN,
    SDL_MOUSEBUTTONUP,
    SDL_JOYAXISMOTION,
    SDL_JOYBALLMOTION,
    SDL_JOYHATMOTION,
    SDL_JOYBUTTONDOWN,
    SDL_JOYBUTTONUP,
    SDL_QUIT,
    SDL_USEREVENT = 24
};

typedef struct SDL_KeyboardEvent {
    Uint8 type, which, state;
    SDL_keysym keysym;
} SDL_KeyboardEvent;

typedef struct SDL_MouseMotionEvent {
    Uint8 type, which, state;
    Uint16 x, y;
    Sint16 xrel, yrel;
} SDL_MouseMotionEvent;

typedef struct SDL_MouseButtonEvent {
    Uint8 type, which, button, state;
    Uint16 x, y;
} SDL_MouseButtonEvent;

typedef struct SDL_JoyAxisEvent {
    Uint8 type, which, axis;
    Sint16 value;
} SDL_JoyAxisEvent;

typedef struct SDL_JoyButtonEvent {
    Uint8 type, which, button, state;
} SDL_JoyButtonEvent;

typedef struct SDL_UserEvent {
    Uint8 type;
    int code;
    void *data1;
    void *data2;
} SDL_UserEvent;

typedef union SDL_Event {
    Uint8 type;
    SDL_KeyboardEvent key;
    SDL_MouseMotionEvent motion;
    SDL_MouseButtonEvent button;
    SDL_JoyAxisEvent jaxis;
    SDL_JoyButtonEvent jbutton;
    SDL_UserEvent user;
} SDL_Event;

// --- Joysticks, timers, audio

typedef struct stk_sdl12_Joystick SDL_Joystick;

typedef Uint32 (*SDL_NewTimerCallback)(Uint32 interval, void *param);
typedef struct stk_sdl12_Timer *SDL_TimerID;

#define AUDIO_U8 0x0008
#define AUDIO_S8 0x8008
#define AUDIO_U16LSB 0x0010
#define AUDIO_S16LSB 0x8010
#define AUDIO_U16MSB 0x1010
#define AUDIO_S16MSB 0x9010

typedef struct SDL_AudioSpec {
    int freq;
    Uint16 format;
    Uint8 channels;
    Uint8 silence;
    Uint16 samples;
    Uint32 size;
} SDL_AudioSpec;

// --- Functions, renamed away from SDL3's

#define SDL_Init stk_sdl12_Init
#define SDL_Quit stk_sdl12_Quit
#define SDL_GetError stk_sdl12_GetError
#define SDL_GetTicks stk_sdl12_GetTicks
#define SDL_Delay stk_sdl12_Delay
#define SDL_GL_SetAttribute stk_sdl12_GL_SetAttribute
#define SDL_GL_SwapBuffers stk_sdl12_GL_SwapBuffers
#define SDL_SetVideoMode stk_sdl12_SetVideoMode
#define SDL_GetVideoSurface stk_sdl12_GetVideoSurface
#define SDL_FreeSurface stk_sdl12_FreeSurface
#define SDL_ListModes stk_sdl12_ListModes
#define SDL_WM_SetCaption stk_sdl12_WM_SetCaption
#define SDL_ShowCursor stk_sdl12_ShowCursor
#define SDL_PollEvent stk_sdl12_PollEvent
#define SDL_PushEvent stk_sdl12_PushEvent
#define SDL_EnableUNICODE stk_sdl12_EnableUNICODE
#define SDL_GetKeyName stk_sdl12_GetKeyName
#define SDL_GetMouseState stk_sdl12_GetMouseState
#define SDL_NumJoysticks stk_sdl12_NumJoysticks
#define SDL_JoystickOpen stk_sdl12_JoystickOpen
#define SDL_JoystickName stk_sdl12_JoystickName
#define SDL_JoystickNumAxes stk_sdl12_JoystickNumAxes
#define SDL_JoystickClose stk_sdl12_JoystickClose
#define SDL_JoystickEventState stk_sdl12_JoystickEventState
#define SDL_AddTimer stk_sdl12_AddTimer
#define SDL_RemoveTimer stk_sdl12_RemoveTimer
#define SDL_LoadWAV stk_sdl12_LoadWAV
#define SDL_FreeWAV stk_sdl12_FreeWAV

#ifdef __cplusplus
extern "C" {
#endif

int stk_sdl12_Init(Uint32 flags);
void stk_sdl12_Quit(void);
const char *stk_sdl12_GetError(void);
Uint32 stk_sdl12_GetTicks(void);
void stk_sdl12_Delay(Uint32 ms);
int stk_sdl12_GL_SetAttribute(SDL_GLattr attr, int value);
void stk_sdl12_GL_SwapBuffers(void);
SDL_Surface *stk_sdl12_SetVideoMode(int width, int height, int bpp, Uint32 flags);
SDL_Surface *stk_sdl12_GetVideoSurface(void);
void stk_sdl12_FreeSurface(SDL_Surface *surface);
SDL_Rect **stk_sdl12_ListModes(const void *format, Uint32 flags);
void stk_sdl12_WM_SetCaption(const char *title, const char *icon);
int stk_sdl12_ShowCursor(int toggle);
int stk_sdl12_PollEvent(SDL_Event *event);
int stk_sdl12_PushEvent(SDL_Event *event);
int stk_sdl12_EnableUNICODE(int enable);
const char *stk_sdl12_GetKeyName(SDLKey key);
Uint8 stk_sdl12_GetMouseState(int *x, int *y);
int stk_sdl12_NumJoysticks(void);
SDL_Joystick *stk_sdl12_JoystickOpen(int index);
const char *stk_sdl12_JoystickName(int index);
// XODK only: pad INDEX is the one in controller port INDEX + 1 (sdl12_compat.cpp); 0 for no such pad.
int stk_xbox_PadPort(int index);
// XODK only: whether a pad is in that port now.
bool stk_xbox_PadConnected(int index);
int stk_sdl12_JoystickNumAxes(SDL_Joystick *joystick);
void stk_sdl12_JoystickClose(SDL_Joystick *joystick);
int stk_sdl12_JoystickEventState(int state);
SDL_TimerID stk_sdl12_AddTimer(Uint32 interval, SDL_NewTimerCallback callback, void *param);
int stk_sdl12_RemoveTimer(SDL_TimerID id);
SDL_AudioSpec *stk_sdl12_LoadWAV(const char *file, SDL_AudioSpec *spec, Uint8 **audio_buf, Uint32 *audio_len);
void stk_sdl12_FreeWAV(Uint8 *audio_buf);

#ifdef __cplusplus
}
#endif

#endif
