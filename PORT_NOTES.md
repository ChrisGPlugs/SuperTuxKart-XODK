# SuperTuxKart 0.6.2a on the original Xbox (XODK)

Port notes: decisions, XODK pitfalls, memory budget and per-phase status. Kept current with every phase.

## Status

| Phase | State | Verified in xemu | Needs a console test |
|---|---|---|---|
| 0 Import and baseline | done | n/a | n/a |
| 1 It builds | in progress | | |
| 2 Boots to the menu | not started | | |
| 3 One race, input, audio | not started | | |
| 4 Speed | not started | | |
| 5 Split-screen, IGR, saves (ask first) | not started | | |

## The source

- **Version: SuperTuxKart 0.6.2a** (`configure.ac`: `AC_INIT(supertuxkart, 0.6.2a)`), in `supertuxkart-0.6.2a-src/`.
- Tag **`upstream-0.6.2a`** (commit 45e4345) is the import, untouched.
- I checked the import against the official tarball, `SuperTuxKart/0.6.2/supertuxkart-0.6.2a-src.tar.bz2` on SourceForge
  (sha256 `f9d946a145c8acc7fceccaf518b5874808532620cc419de4636f15f4a608b62d`).
  - It has the same files, and 1160 of them are byte-identical.
  - The other 314 differ only in line endings: the tarball has CRLF and the repo has LF, because the repo's
    `.gitattributes` (`* text=auto`) normalised them when the tree was committed. These are mostly Bullet sources and some
    `.ac`/`.loc`/`.drv*` data files, and PLIB's loaders read both kinds of line ending.

### The pre-read, checked

| Pre-read | Finding |
|---|---|
| STK 0.6.x (0.6.1a or 0.6.2) | **0.6.2a** |
| Autotools, plus MSVC and maybe CMake/Xcode | Autotools (`configure.ac`, `Makefile.am`), MSVC vc8/vc9 and Xcode in `src/ide/`. **No CMake.** None of them is used here. |
| Code is GPLv2+ | **Corrected: GPLv3 or later** (every header says "either version 3"; `COPYING` is GPLv3, and so is the repo's `LICENSE`) |
| PLIB sg, ssg, ul, fnt, maybe pw/js | sg, ssg, ul, fnt, and **ssgAux** for one thing: `ssgaSphere`, in two debug views (`default_robot.cpp` and `track.cpp`). **No pw, no js, no pu/pui.** STK needs PLIB 1.8.4 or later. |
| SDL 1.2 | Yes. It uses a small part of SDL: `SDL_SetVideoMode` with GL attributes, the event loop (keys, mouse, joystick axes/buttons), `SDL_AddTimer`, `SDL_GetTicks`, `SDL_LoadWAV` (sound effects), and `SDL_endian.h`. Everything is in `sdldrv.cpp`, `main.cpp`, `main_loop.cpp`, `sfx_manager.cpp`, `user_config.cpp` and a few GUI files. |
| OpenAL + ogg/vorbis | Yes, behind a clean interface: `SFXBase` (`sfx_openal.cpp`) and `Music` (`music_ogg.cpp`), with `sound_manager.cpp` owning the ALC device. |
| Bullet bundled in `src/bullet/` | Yes, **Bullet 2.68**. `src/bullet/Demos/OpenGL` (GLUT) is only for the `HAVE_GLUT` physics debug view. |
| ENet bundled in `src/enet/` | Yes; networking (`src/network/`) is in this version. |
| gettext/fribidi | gettext only (`HAVE_GETTEXT`, `data/po/`). No fribidi. |
| GUI on PLIB/fnt (`src/gui/`) | Yes: `widget_manager`, `font.cpp` on `fntTexFont` (`.txf` fonts in `data/fonts/`). |
| Input in `src/input/` or `sdldrv.cpp` | `sdldrv.cpp`, with `actionmap.cpp` and `input.hpp`. |
| Config in `user_config.cpp`, `~/.supertuxkart` | Yes (`%APPDATA%`-style path under `WIN32`). |
| Data is tens of MB | **183 MB** (below). |
| GLUT | Not in the pre-read. `HAVE_GLUT` adds an optional physics debug view; it stays off. |
| Minimum system | The upstream README asks for **128 MB of RAM** and a 450 MHz CPU. That is twice the Xbox's memory: see the memory budget. |

## XODK facts, checked against `sdk/current` (v0.1.7)

| Question | Answer (and where it comes from) |
|---|---|
| Predefined macros | **`WIN32`, `_WIN32`, `_XBOX`, `XODK`** (`xodk-c++ -dM -E`), with `-std=gnu++23` and `__GNUC__` 4. STK's `#ifdef WIN32` branches **turn on**: they pull in `<windows.h>` (not available to titles), `<io.h>`/`<direct.h>` (available), and `%APPDATA%` paths. The port guards its own changes with **`XODK`**. |
| GL features | `docs/opengl.md`: OpenGL 1.5 compatibility profile. It has immediate mode, display lists, client arrays, VBOs, matrix stacks, fixed-function lighting and fog, texgen, four texture units with `GL_COMBINE`, `GL_CLAMP_TO_EDGE`, mipmaps and `GL_GENERATE_MIPMAP`, non-power-of-two textures (linear, no mipmaps, clamped), DXT1/3/5 (with compression on upload), and two-sided stencil. **No GLU** (no `<GL/glu.h>`); PLIB's ssg and fnt do not use it. |
| GL speed | `PERFORMANCE.md`: state changes cost push-buffer words (a matrix load is 57 words, `glBindTexture` about 18, `glTexEnv` about 110). Display lists and VBOs keep vertices on the GPU; client arrays are copied each draw. Use 16-bit colour with Z16. |
| SDL3 | SDL 3.4 with video (a single full-screen window), GL contexts, gamepads, audio (on the APU), threads, files, plus SDL_image, SDL_mixer, SDL_ttf and SDL_net (`docs/sdl3.md`). |
| Audio | SDL audio plays on the APU. **SDL_mixer decodes Ogg Vorbis (stb_vorbis) and WAV.** `xodk::audio::apu` has hardware voices with 3D HRTF, and `effects.hpp` has DSP effects. There is no OpenAL. |
| Files | D: is the title's folder; saves are in `E:\UDATA\<title ID>\` (`docs/system.md`, `SDL_GetPrefPath`). `/` and `\` both separate folders. `<fstream>` and `std::filesystem` work. FATX names are at most 42 characters. |
| Threads | `std::thread`, SDL threads and C11 threads all work. Threads get 128 KB stacks and `main` gets 256 KB (`docs/porting.md`). |
| Exceptions | Off by default; STK throws `std::runtime_error`, so `XODK_EXCEPTIONS := yes`. |
| Free RAM | `xodk::runtime::memory::GetAvailableMemoryBytes()`. About 62.6 MB is free at `main` for a small SDL+GL title; an OpenGL context at 640×480 with depth costs 5.9 MB, of which 2 MB is the staging ring (`PERFORMANCE.md` §11). |
| Bundled libraries | zlib, libpng, libjpeg-turbo, FreeType and SDL_* are inside libxodk.a. The port must not link a second copy of any of them. |

## Dependency inventory and plan

| Dependency | Plan | How |
|---|---|---|
| PLIB 1.8.5 (sg, ssg, ul, fnt; one ssgAux file) | **Port** | Vendor the official tarball's sources for those libraries only, in `third_party/plib/`. Licence: LGPL v2 with Steve Baker's special exception for static linking (`COPYING`). Its GL is fixed-function 1.x, which XODK has; it uses no GLU. Tarball sha256 `485b22bf6fdc0da067e34ead5e26f002b76326f6371e2ae006415dea6a380a32`. |
| SDL 1.2 | **Replace** with SDL3 through a thin compatibility layer (`src/xbox/`) | STK uses about 50 SDL symbols, so the shim maps them to SDL3 and leaves STK's input and window code as it is. |
| OpenAL | **Replace** (proposal below) | |
| libogg / libvorbis | **Replace** with SDL_mixer's stb_vorbis | |
| Bullet 2.68 (bundled) | **Keep** | Compiled as it is, with fixes only where clang 21 refuses. Demos/OpenGL is left out. |
| ENet (bundled) and `src/network/` | **Drop** for now | Compiled out. |
| gettext | **Drop** | `HAVE_GETTEXT` stays undefined, so `_()` returns the English text, and `data/po` stays off the disc. |
| GLUT | **Drop** | `HAVE_GLUT` stays undefined. |

### Audio proposal (for your approval before I write it)

Cheapest route: **new `SFXBase` and `Music` backends on SDL_mixer 3.**

- STK already puts its audio behind two small interfaces. `SFXBase` has play, loop, stop, pause, resume, speed, position
  and status; `Music` has load, play, stop, pause, resume, volume, fade and the faster tempo for the last lap.
- XODK's SDL_mixer decodes Ogg and WAV and plays through SDL audio on the APU. That replaces OpenAL, libogg and
  libvorbis with no third-party code and no OpenAL emulation.
- Pitch (`speed`, used for engine sounds and the last-lap music speed-up) and positional panning need checking against
  SDL_mixer 3's API before I commit to this. If SDL_mixer cannot change pitch, the engine sound would go to
  `xodk::audio::apu` voices, which pitch in hardware.

Phase 1 builds with audio off and logs `audio disabled` once.

## data/: 183 MB on disk

| Folder | Size | Notes |
|---|---|---|
| tracks | 122 MB | 21 tracks. The largest are startrack 22.1, racetrack 12.4, mines 11.3, tuxtollway 10.8, skyline 10.1, islandtrack 8.3, city 7.8 and xr591 7.2 MB. |
| music | 24 MB | 17 Ogg files, all streamed |
| textures | 21 MB | shared textures |
| karts | 13 MB | 11 karts; hexley2 alone is 4.4 MB |
| sfx | 2 MB | 23 WAV files |
| po | 0.8 MB | translations, not shipped |
| fonts | 0.6 MB | `.txf` |
| models, items, rest | under 1 MB | |

By type: 107 MB of `.rgb` (SGI images, the textures), 39 MB of `.ac` (AC3D models), 33 MB of `.ogg`, 2 MB of `.wav`.
There are no PNGs. Only one track is loaded at a time, but STK 0.6 loads **every kart model** at start for the
kart-selection screen. The memory budget is measured in Phase 2.

## Licences

- **Code:** GPLv3 or later. Bullet 2.68 is zlib. ENet is MIT (not built). PLIB is LGPL v2 with a static-linking
  exception.
- **Data:** mostly GPL or CC-BY-SA 3.0, which is fine for a public repo with attribution (`data/CREDITS` and the
  `License.txt` files stay in the repo). **Before the repo goes public, these need your decision:**

| Asset | Licence | Problem |
|---|---|---|
| `sfx/goo.wav`, `sfx/strike.wav` | SoundSnap licence | Not a free licence. SoundSnap's terms restrict redistributing the sounds themselves. |
| `tracks/islandtrack/*` and `textures/grass2, palmtree3, sand2, dirt, dirt2sand, grass2dirt` | image*after terms | Not a free licence: no redistribution "as part of an online resource site". These textures are also used by other tracks. |
| `tracks/mines/` music | "use this music only for Supertuxkart", CC-SA | The use restriction is not free. We are still STK, so this is probably acceptable. |
| `sfx/bowling_roll, gp_end, horn, parachute, shoot, engine_small.wav` | CC Sampling Plus 1.0 | Retired by Creative Commons; Debian treats it as non-free. |
| `music/kart_grand_prix.ogg`, `Lava_Lagoon_2`, `Ethereal_Spectrum`, `KingArthursCastle` | "CC" with no variant named | Unclear. |

These files are all in the official 0.6.2a release. Upstream later replaced several of them. I have not changed or
removed anything.

## Decisions

- Layout: the upstream tree stays in `supertuxkart-0.6.2a-src/` so the diff against `upstream-0.6.2a` stays readable.
  The XODK Makefile is at the repo root (for `xodk-run.sh ports/supertuxkart`), port code is in
  `supertuxkart-0.6.2a-src/src/xbox/`, and vendored PLIB is in `third_party/plib/`.
- Platform guard: `XODK` (XODK's own define).
- Title: "SuperTuxKart". **Proposed title ID `53544B06`** ("ST", then 0x4B06 for "K" and 0.6). It is not 0 and is
  outside XODK's sample and test ranges.

## XODK pitfalls found

- `WIN32` is predefined, so every `#ifdef WIN32` in 2009 code is taken, including `<windows.h>` includes.
