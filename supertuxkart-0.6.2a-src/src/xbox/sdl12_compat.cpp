// SuperTuxKart for XODK: SDL 1.2's functions (compat/SDL/SDL.h) on SDL3.
//
// Video: one full-screen window and one OpenGL context, made on the first SDL_SetVideoMode; later calls change the
// window's size (the video mode).
//
// Joysticks: every SDL3 gamepad is an SDL 1.2 joystick, numbered in the order the pads were opened, with this layout:
//   axes    0 left stick X, 1 left stick Y, 2 right stick X, 3 right stick Y, 4 left trigger, 5 right trigger
//           (SDL3's SDL_GamepadAxis order; the triggers go from 0 to 32767)
//   buttons SDL3's SDL_GamepadButton order: 0 A (south), 1 B (east), 2 X (west), 3 Y (north), 4 BACK, 5 GUIDE,
//           6 START, 7 left stick, 8 right stick, 9 left shoulder (WHITE), 10 right shoulder (BLACK), 11-14 D-pad
//           up, down, left, right
// STK counts its joysticks once (SDL_NumJoysticks at start), so there are always four, one per controller port: a pad
// is joystick (port - 1) whenever it is connected, a pad connected later included, and an empty port is a joystick
// that sends nothing (PORT_NOTES.md, controller slots).

// SDL 1.2's header first, in its own namespace, and everything of it this file uses captured under other names: SDL3's
// headers, included next, define macros with the same names (SDLK_UP, SDL_INIT_VIDEO, and with SDL_oldnames.h
// SDL_QUIT, SDL_GLattr, ...).
#include <algorithm>
#include <stddef.h>
#include <stdint.h>

namespace sdl12 {
#include "compat/SDL/SDL.h"
}

namespace c12 {
using Surface = sdl12::SDL_Surface;
using Rect = sdl12::SDL_Rect;
using Event = sdl12::SDL_Event;
using GLattr = sdl12::SDL_GLattr;
using Key = sdl12::SDLKey;
using Joystick = sdl12::SDL_Joystick;
using TimerID = sdl12::SDL_TimerID;
using TimerCallback = sdl12::SDL_NewTimerCallback;
using AudioSpec = sdl12::SDL_AudioSpec;
constexpr unsigned INIT_VIDEO = SDL_INIT_VIDEO, INIT_JOYSTICK = SDL_INIT_JOYSTICK, INIT_AUDIO = SDL_INIT_AUDIO;
constexpr int DISABLE = SDL_DISABLE, ENABLE = SDL_ENABLE;
constexpr int GL_RED = sdl12::SDL_GL_RED_SIZE, GL_GREEN = sdl12::SDL_GL_GREEN_SIZE, GL_BLUE = sdl12::SDL_GL_BLUE_SIZE,
              GL_ALPHA = sdl12::SDL_GL_ALPHA_SIZE, GL_BUFFER = sdl12::SDL_GL_BUFFER_SIZE,
              GL_DOUBLE = sdl12::SDL_GL_DOUBLEBUFFER, GL_DEPTH = sdl12::SDL_GL_DEPTH_SIZE,
              GL_STENCIL = sdl12::SDL_GL_STENCIL_SIZE;
constexpr int QUIT = sdl12::SDL_QUIT, KEYDOWN = sdl12::SDL_KEYDOWN, KEYUP = sdl12::SDL_KEYUP,
              JOYAXISMOTION = sdl12::SDL_JOYAXISMOTION, JOYBUTTONDOWN = sdl12::SDL_JOYBUTTONDOWN,
              JOYBUTTONUP = sdl12::SDL_JOYBUTTONUP, USEREVENT = sdl12::SDL_USEREVENT;
constexpr sdl12::Uint16 AUDIO_U8_ = AUDIO_U8, AUDIO_S8_ = AUDIO_S8, AUDIO_S16LSB_ = AUDIO_S16LSB, AUDIO_S16MSB_ = AUDIO_S16MSB;
constexpr Key K_UNKNOWN = sdl12::SDLK_UNKNOWN, K_F1 = sdl12::SDLK_F1;
// Keys above 127, in the same order as KEYS3 below.
constexpr Key KEYS12[] = {sdl12::SDLK_KP_ENTER, sdl12::SDLK_UP, sdl12::SDLK_DOWN, sdl12::SDLK_RIGHT, sdl12::SDLK_LEFT,
                          sdl12::SDLK_INSERT, sdl12::SDLK_HOME, sdl12::SDLK_END, sdl12::SDLK_PAGEUP,
                          sdl12::SDLK_PAGEDOWN, sdl12::SDLK_CAPSLOCK, sdl12::SDLK_RSHIFT, sdl12::SDLK_LSHIFT,
                          sdl12::SDLK_RCTRL, sdl12::SDLK_LCTRL, sdl12::SDLK_RALT, sdl12::SDLK_LALT};
} // namespace c12

// The 1.2 function names are macros for stk_sdl12_*: SDL3's declarations must keep their own names.
#undef SDL_Init
#undef SDL_Quit
#undef SDL_GetError
#undef SDL_GetTicks
#undef SDL_Delay
#undef SDL_GL_SetAttribute
#undef SDL_GL_SwapBuffers
#undef SDL_SetVideoMode
#undef SDL_GetVideoSurface
#undef SDL_FreeSurface
#undef SDL_ListModes
#undef SDL_WM_SetCaption
#undef SDL_ShowCursor
#undef SDL_PollEvent
#undef SDL_PushEvent
#undef SDL_EnableUNICODE
#undef SDL_GetKeyName
#undef SDL_GetMouseState
#undef SDL_NumJoysticks
#undef SDL_JoystickOpen
#undef SDL_JoystickName
#undef SDL_JoystickNumAxes
#undef SDL_JoystickClose
#undef SDL_JoystickEventState
#undef SDL_AddTimer
#undef SDL_RemoveTimer
#undef SDL_LoadWAV
#undef SDL_FreeWAV
#undef SDL_INIT_TIMER
#undef SDL_INIT_AUDIO
#undef SDL_INIT_VIDEO
#undef SDL_INIT_JOYSTICK
#undef SDL_LIL_ENDIAN
#undef SDL_BIG_ENDIAN
#undef SDL_BYTEORDER
#undef AUDIO_U8
#undef AUDIO_S8
#undef AUDIO_U16LSB
#undef AUDIO_S16LSB
#undef AUDIO_U16MSB
#undef AUDIO_S16MSB

#include <SDL3/SDL.h>
#include <xodk/runtime/memory.hpp>
#include <xodk/console/system.hpp>
#include <xodk/title/title.hpp>

#include <cstdio>
#include <cstring>
#include <vector>

namespace {

constexpr int MAX_STICKS = 4;

SDL_Window *g_window = nullptr;
SDL_GLContext g_context = nullptr;
c12::Surface g_surface = {};
bool g_unicode = false;

struct Stick {
    SDL_JoystickID id = 0;
    SDL_Gamepad *pad = nullptr; // null: no pad in this port
};
Stick g_sticks[MAX_STICKS];     // by controller port (index = port - 1)
bool g_listed = false;          // the pads were listed in the log (stk_sdl12_NumJoysticks)

// Opens a gamepad into its port's slot (XODK's player index is the port less one); a pad without a port, or whose
// port is taken, gets the first free slot. -1 when every slot is taken.
int OpenStick(SDL_JoystickID id)
{
    for (int i = 0; i < MAX_STICKS; i++)
        if (g_sticks[i].pad && g_sticks[i].id == id)
            return i;
    SDL_Gamepad *pad = SDL_OpenGamepad(id);
    if (!pad)
        return -1;
    int slot = SDL_GetGamepadPlayerIndex(pad);
    if (slot < 0 || slot >= MAX_STICKS || g_sticks[slot].pad)
    {
        slot = -1;
        for (int i = 0; i < MAX_STICKS && slot < 0; i++)
            if (!g_sticks[i].pad)
                slot = i;
    }
    if (slot < 0)
    {
        SDL_CloseGamepad(pad);
        return -1;
    }
    g_sticks[slot].id = id;
    g_sticks[slot].pad = pad;
    if (g_listed)
        printf("STK: gamepad %d: %s, port %d (connected)\n", slot, SDL_GetGamepadName(pad), slot + 1);
    return slot;
}

// A pad pulled out: its slot is free again (the same port takes it back).
void CloseStick(SDL_JoystickID id)
{
    for (int i = 0; i < MAX_STICKS; i++)
        if (g_sticks[i].pad && g_sticks[i].id == id)
        {
            SDL_CloseGamepad(g_sticks[i].pad);
            g_sticks[i] = Stick();
            printf("STK: gamepad %d, port %d: disconnected\n", i, i + 1);
        }
}

// In-game reset (IGR): LT + RT + BACK + START, or LT + RT + BACK + BLACK, held together on any pad restarts the
// console, as modchip BIOSes' in-game resets do (the same buttons as the user's 2H4U port). Nothing is saved first. OXOS has its own on the same buttons (a message, then a reboot): on OXOS
// this is left to it. PORT_NOTES.md, in-game reset.
bool OxosResets()
{
    static const bool oxos = xodk::console::system::FindKernelExport(400) != nullptr;   // OXOS's own exports
    return oxos;
}

void CheckInGameReset(SDL_JoystickID id)
{
    if (OxosResets())
        return;
    for (int i = 0; i < MAX_STICKS; i++)
    {
        SDL_Gamepad *pad = g_sticks[i].pad;
        if (!pad || g_sticks[i].id != id)
            continue;
        const Sint16 pressed = 16384;   // the triggers more than half way in
        if (SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFT_TRIGGER) > pressed &&
            SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) > pressed &&
            SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_BACK) &&
            (SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_START) ||
             SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER)))   // BLACK
        {
            printf("STK: in-game reset (port %d)\n", i + 1);
            xodk::title::Reboot();
        }
    }
}

// The 1.2 number of a pad, or -1.
int StickNumber(SDL_JoystickID id)
{
    for (int i = 0; i < MAX_STICKS; i++)
        if (g_sticks[i].pad && g_sticks[i].id == id)
            return i;
    return -1;
}

// SDL3's key codes for c12::KEYS12, in its order.
const SDL_Keycode KEYS3[] = {SDLK_KP_ENTER, SDLK_UP,       SDLK_DOWN,   SDLK_RIGHT,  SDLK_LEFT,  SDLK_INSERT,
                             SDLK_HOME,     SDLK_END,      SDLK_PAGEUP, SDLK_PAGEDOWN, SDLK_CAPSLOCK, SDLK_RSHIFT,
                             SDLK_LSHIFT,   SDLK_RCTRL,    SDLK_LCTRL,  SDLK_RALT,   SDLK_LALT};
static_assert(sizeof(KEYS3) / sizeof(KEYS3[0]) == sizeof(c12::KEYS12) / sizeof(c12::KEYS12[0]));

// SDL3's key codes to SDL 1.2's: printable ASCII is the same, the rest is translated; unknown for keys STK has no use
// for.
c12::Key KeyFrom3(SDL_Keycode key)
{
    if (key < 128)
        return static_cast<c12::Key>(key);
    if (key >= SDLK_F1 && key <= SDLK_F12)
        return static_cast<c12::Key>(c12::K_F1 + (key - SDLK_F1));
    for (size_t i = 0; i < sizeof(KEYS3) / sizeof(KEYS3[0]); i++)
        if (KEYS3[i] == key)
            return c12::KEYS12[i];
    return c12::K_UNKNOWN;
}

SDL_Keycode KeyTo3(c12::Key key)
{
    if (key < 128)
        return static_cast<SDL_Keycode>(key);
    if (key >= c12::K_F1 && key < c12::K_F1 + 12)
        return SDLK_F1 + (key - c12::K_F1);
    for (size_t i = 0; i < sizeof(KEYS3) / sizeof(KEYS3[0]); i++)
        if (c12::KEYS12[i] == key)
            return KEYS3[i];
    return SDLK_UNKNOWN;
}

struct Timer {
    c12::TimerCallback callback;
    void *param;
    SDL_TimerID id;
};

Uint32 TimerTrampoline(void *userdata, SDL_TimerID, Uint32 interval)
{
    Timer *timer = static_cast<Timer *>(userdata);
    return timer->callback(interval, timer->param);
}

} // namespace

extern "C" {

int stk_sdl12_Init(Uint32 flags)
{
    SDL_InitFlags flags3 = 0;
    if (flags & c12::INIT_VIDEO)
        flags3 |= SDL_INIT_VIDEO;
    if (flags & c12::INIT_JOYSTICK)
    {
        flags3 |= SDL_INIT_GAMEPAD;
        printf("STK: kernel %s; in-game reset: %s\n",
               xodk::console::system::FormatKernelVersion(xodk::console::system::GetKernelVersion()).c_str(),
               OxosResets() ? "OXOS's own" : "the game's (LT + RT + BACK + START or BLACK)");
    }
    if (flags & c12::INIT_AUDIO)
        flags3 |= SDL_INIT_AUDIO;
    return SDL_Init(flags3) ? 0 : -1;
}

void stk_sdl12_Quit(void)
{
    for (int i = 0; i < MAX_STICKS; i++)
        if (g_sticks[i].pad)
            SDL_CloseGamepad(g_sticks[i].pad);
    for (int i = 0; i < MAX_STICKS; i++)
        g_sticks[i] = Stick();
    if (g_context)
        SDL_GL_DestroyContext(g_context);
    if (g_window)
        SDL_DestroyWindow(g_window);
    g_context = nullptr;
    g_window = nullptr;
    SDL_Quit();
}

const char *stk_sdl12_GetError(void) { return SDL_GetError(); }
Uint32 stk_sdl12_GetTicks(void) { return static_cast<Uint32>(SDL_GetTicks()); }
void stk_sdl12_Delay(Uint32 ms) { SDL_Delay(ms); }

int stk_sdl12_GL_SetAttribute(c12::GLattr attr, int value)
{
    SDL_GLAttr attr3;
    switch (static_cast<int>(attr)) {
    case c12::GL_RED: attr3 = SDL_GL_RED_SIZE; break;
    case c12::GL_GREEN: attr3 = SDL_GL_GREEN_SIZE; break;
    case c12::GL_BLUE: attr3 = SDL_GL_BLUE_SIZE; break;
    case c12::GL_ALPHA: attr3 = SDL_GL_ALPHA_SIZE; break;
    case c12::GL_BUFFER: attr3 = SDL_GL_BUFFER_SIZE; break;
    case c12::GL_DOUBLE: attr3 = SDL_GL_DOUBLEBUFFER; break;
    case c12::GL_DEPTH: attr3 = SDL_GL_DEPTH_SIZE; break;
    case c12::GL_STENCIL: attr3 = SDL_GL_STENCIL_SIZE; break;
    default: return -1;
    }
    return SDL_GL_SetAttribute(attr3, value) ? 0 : -1;
}

void stk_sdl12_GL_SwapBuffers(void)
{
    if (g_window)
        SDL_GL_SwapWindow(g_window);
}

c12::Surface *stk_sdl12_SetVideoMode(int width, int height, int, Uint32 flags)
{
    if (!g_window) {
        g_window = SDL_CreateWindow("SuperTuxKart", width, height, SDL_WINDOW_OPENGL | SDL_WINDOW_FULLSCREEN);
        if (!g_window)
            return nullptr;
        // Draws come from display lists (kart models merged, merge_draws.hpp), so the ring XODK copies client arrays
        // into each draw needs little room: 512 KB instead of 2 MB, as XODK's PERFORMANCE.md suggests.
        SDL_SetHint("XODK_GL_STAGING_BYTES", "524288");
        g_context = SDL_GL_CreateContext(g_window);
        if (!g_context) {
            SDL_DestroyWindow(g_window);
            g_window = nullptr;
            return nullptr;
        }
    } else if (width != g_surface.w || height != g_surface.h) {
        // The context and its textures stay: the window's size picks the video mode.
        if (!SDL_SetWindowSize(g_window, width, height))
            return nullptr;
    }
    SDL_GetWindowSizeInPixels(g_window, &g_surface.w, &g_surface.h);
    g_surface.flags = flags;
    return &g_surface;
}

c12::Surface *stk_sdl12_GetVideoSurface(void) { return g_window ? &g_surface : nullptr; }

// The only surface STK frees is the video surface, which SDL 1.2 says not to free either.
void stk_sdl12_FreeSurface(c12::Surface *) {}

c12::Rect **stk_sdl12_ListModes(const void *, Uint32)
{
    static std::vector<c12::Rect> rects;
    static std::vector<c12::Rect *> list;
    rects.clear();
    list.clear();
    int count = 0;
    SDL_DisplayMode **modes = SDL_GetFullscreenDisplayModes(SDL_GetPrimaryDisplay(), &count);
    // The sizes STK offers (when the AV pack and the console's video settings allow them): 640x480 and 720x480, and
    // on a console with 128 MB 720p. 720p takes 7.3 MB more, which the larger tracks cannot spare on 64 MB; 720x480
    // takes 0.9 MB, which they can since the race memory work (PORT_NOTES.md, 720x480 on 64 MB). 1080i is left out.
    const bool upper_memory = xodk::runtime::memory::GetTotalMemoryBytes() > (64u << 20);
    for (int i = 0; modes && i < count; i++) {
        const bool offered = (modes[i]->w == 640 && modes[i]->h == 480)
                          || (modes[i]->w == 720 && modes[i]->h == 480)
                          || (upper_memory && modes[i]->w == 1280 && modes[i]->h == 720);
        if (!offered)
            continue;
        bool seen = false;
        for (const c12::Rect &r : rects)
            seen |= r.w == modes[i]->w && r.h == modes[i]->h;
        if (!seen)
            rects.push_back({0, 0, static_cast<Uint16>(modes[i]->w), static_cast<Uint16>(modes[i]->h)});
    }
    SDL_free(modes);
    if (rects.empty())
        return nullptr;
    for (c12::Rect &r : rects)
        list.push_back(&r);
    list.push_back(nullptr);
    return list.data();
}

void stk_sdl12_WM_SetCaption(const char *, const char *) {}

// The console has no pointer to show.
int stk_sdl12_ShowCursor(int) { return c12::DISABLE; }

int stk_sdl12_PollEvent(c12::Event *event)
{
    SDL_Event ev;
    while (SDL_PollEvent(&ev)) {
        std::memset(event, 0, sizeof(*event));
        switch (ev.type) {
        case SDL_EVENT_QUIT:
            event->type = c12::QUIT;
            return 1;
        case SDL_EVENT_KEY_DOWN:
        case SDL_EVENT_KEY_UP: {
            c12::Key key = KeyFrom3(ev.key.key);
            if (key == c12::K_UNKNOWN)
                break;
            event->type = ev.type == SDL_EVENT_KEY_DOWN ? c12::KEYDOWN : c12::KEYUP;
            event->key.keysym.sym = key;
            if (g_unicode && ev.type == SDL_EVENT_KEY_DOWN && key < 128)
                event->key.keysym.unicode = (ev.key.mod & SDL_KMOD_SHIFT) && key >= 'a' && key <= 'z'
                                                ? static_cast<Uint16>(key - 'a' + 'A')
                                                : static_cast<Uint16>(key);
            return 1;
        }
        case SDL_EVENT_GAMEPAD_ADDED:
            OpenStick(ev.gdevice.which);
            break;
        case SDL_EVENT_GAMEPAD_REMOVED:
            CloseStick(ev.gdevice.which);
            break;
        case SDL_EVENT_GAMEPAD_AXIS_MOTION: {
            int n = StickNumber(ev.gaxis.which);
            if (n < 0)
                break;
            event->type = c12::JOYAXISMOTION;
            event->jaxis.which = static_cast<Uint8>(n);
            event->jaxis.axis = ev.gaxis.axis;
            event->jaxis.value = ev.gaxis.value;
            CheckInGameReset(ev.gaxis.which);
            return 1;
        }
        case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
        case SDL_EVENT_GAMEPAD_BUTTON_UP: {
            int n = StickNumber(ev.gbutton.which);
            if (n < 0)
                break;
            event->type = ev.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN ? c12::JOYBUTTONDOWN : c12::JOYBUTTONUP;
            event->jbutton.which = static_cast<Uint8>(n);
            event->jbutton.button = ev.gbutton.button;
            event->jbutton.state = ev.gbutton.down ? 1 : 0;
            if (ev.gbutton.down)
                CheckInGameReset(ev.gbutton.which);
            return 1;
        }
        default:
            if (ev.type == SDL_EVENT_USER) {
                event->type = c12::USEREVENT;
                event->user.code = ev.user.code;
                event->user.data1 = ev.user.data1;
                event->user.data2 = ev.user.data2;
                return 1;
            }
            break;
        }
    }
    return 0;
}

int stk_sdl12_PushEvent(c12::Event *event)
{
    if (event->type != c12::USEREVENT)
        return -1;
    SDL_Event ev = {};
    ev.type = SDL_EVENT_USER;
    ev.user.code = event->user.code;
    ev.user.data1 = event->user.data1;
    ev.user.data2 = event->user.data2;
    return SDL_PushEvent(&ev) ? 0 : -1;
}

int stk_sdl12_EnableUNICODE(int enable)
{
    int was = g_unicode ? 1 : 0;
    if (enable >= 0)
        g_unicode = enable != 0;
    return was;
}

const char *stk_sdl12_GetKeyName(c12::Key key) { return SDL_GetKeyName(KeyTo3(key)); }

Uint8 stk_sdl12_GetMouseState(int *x, int *y)
{
    float fx = 0, fy = 0;
    SDL_MouseButtonFlags buttons = SDL_GetMouseState(&fx, &fy);
    if (x)
        *x = static_cast<int>(fx);
    if (y)
        *y = static_cast<int>(fy);
    return static_cast<Uint8>(buttons);
}

int stk_sdl12_NumJoysticks(void)
{
    // The pads connected at start arrive as SDL_EVENT_GAMEPAD_ADDED; open them all now, each in its port's slot.
    int count = 0;
    SDL_JoystickID *ids = SDL_GetGamepads(&count);
    for (int i = 0; ids && i < count; i++)
        OpenStick(ids[i]);
    SDL_free(ids);
    for (int i = 0; !g_listed && i < MAX_STICKS; i++) // once (STK asks again when it quits)
        if (g_sticks[i].pad)
            printf("STK: gamepad %d: %s, port %d\n", i, SDL_GetGamepadName(g_sticks[i].pad), i + 1);
    g_listed = true;
    return MAX_STICKS;
}

struct sdl12::stk_sdl12_Joystick {
    int index;
};

c12::Joystick *stk_sdl12_JoystickOpen(int index)
{
    static sdl12::stk_sdl12_Joystick handles[MAX_STICKS];
    if (index < 0 || index >= MAX_STICKS)
        return nullptr;
    handles[index].index = index;
    return &handles[index];
}

int stk_xbox_PadPort(int index)
{
    return index >= 0 && index < MAX_STICKS ? index + 1 : 0;
}

bool stk_xbox_PadConnected(int index)
{
    return index >= 0 && index < MAX_STICKS && g_sticks[index].pad;
}

const char *stk_sdl12_JoystickName(int index)
{
    // Every slot has a name, the same for all (STK matches its stick configs by name; an empty port has no pad yet).
    if (index < 0 || index >= MAX_STICKS)
        return "";
    return "Xbox gamepad";
}

int stk_sdl12_JoystickNumAxes(c12::Joystick *) { return SDL_GAMEPAD_AXIS_COUNT; }

// Pads stay open until SDL_Quit.
void stk_sdl12_JoystickClose(c12::Joystick *) {}

int stk_sdl12_JoystickEventState(int) { return c12::ENABLE; }

struct sdl12::stk_sdl12_Timer : Timer {};

c12::TimerID stk_sdl12_AddTimer(Uint32 interval, c12::TimerCallback callback, void *param)
{
    sdl12::stk_sdl12_Timer *timer = new sdl12::stk_sdl12_Timer;
    timer->callback = callback;
    timer->param = param;
    timer->id = SDL_AddTimer(interval, TimerTrampoline, timer);
    if (!timer->id) {
        delete timer;
        return nullptr;
    }
    return timer;
}

int stk_sdl12_RemoveTimer(c12::TimerID timer)
{
    if (!timer)
        return 0;
    bool removed = SDL_RemoveTimer(timer->id);
    delete timer;
    return removed ? 1 : 0;
}

c12::AudioSpec *stk_sdl12_LoadWAV(const char *file, c12::AudioSpec *spec, Uint8 **audio_buf,
                                        Uint32 *audio_len)
{
    SDL_AudioSpec spec3;
    if (!SDL_LoadWAV(file, &spec3, audio_buf, audio_len))
        return nullptr;
    std::memset(spec, 0, sizeof(*spec));
    spec->freq = spec3.freq;
    spec->channels = static_cast<Uint8>(spec3.channels);
    switch (spec3.format) {
    case SDL_AUDIO_U8: spec->format = c12::AUDIO_U8_; break;
    case SDL_AUDIO_S8: spec->format = c12::AUDIO_S8_; break;
    case SDL_AUDIO_S16LE: spec->format = c12::AUDIO_S16LSB_; break;
    case SDL_AUDIO_S16BE: spec->format = c12::AUDIO_S16MSB_; break;
    default: spec->format = 0; break; // 32-bit and float WAVs: STK's loader has no case for them either
    }
    return spec;
}

void stk_sdl12_FreeWAV(Uint8 *audio_buf) { SDL_free(audio_buf); }

} // extern "C"
