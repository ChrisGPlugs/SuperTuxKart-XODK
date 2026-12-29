# SuperTuxKart 0.6.2a on the original Xbox (XODK)

Port notes: decisions, XODK pitfalls, memory budget and per-phase status. Kept current with every phase.

## Status
Updated 2026-12-28. Public pre-releases: v0.1.0-beta.1 to beta.3 (beta.3: build `261212.002 08abd20`). `main` has the
720p default since beta.3. The sections below are in the order the work was done; each says what it found and changed.

| Phase | State | Console |
|---|---|---|
| 0 Import and baseline | done | n/a |
| 1 It builds | done (XODK v0.1.13, LLVM 21) | n/a |
| 2 Boots to the menu, memory budget | done: loading screen, DXT textures, only the racing karts' textures in a race | yes |
| 3 Controller and audio | done: pad map and Player Config, SDL_mixer sound and music, Sound menu levels, nitro sound, engine fades | yes |
| 4 Speed | done for one player: about 58-60 fps on a 1.6 (draw merging, HUD vertex arrays, faster loads) | yes |
| 5 Split screen, IGR, saves | split screen works (2-4 players; 4 players about 35 fps, CPU-bound); in-game reset on every BIOS; settings and records saved | yes |
| Video | 640x480, 720x480, 720p on 128 MB (the default there), 16:9, 16- or 32-bit colour | 720p on a 128 MB 1.4 |
| BIOSes | OXOS; Cerbios 2.4.2 and 3.1.0; M8plus in xemu (Other BIOSes) | 1.1, 1.4 (two), 1.6 |

**Open items**
- The nitro fade and smoke density options: the user picks the values, then they become fixed and the options go.
- 4-player speed (each view sends the scene again: the CPU bounds it).
- startrack's load time (about 42 s, others 16-20 s).
- The teardown use-after-free at quit (upstream; The teardown bug).
- The music stopping once (not seen again; Music stopping).
- Testers' reports: Grand Prix, challenges, softmods.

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

## XODK facts, checked against `sdk/current` (v0.1.7; the port moved to v0.1.10 on 2026-12-06, below)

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

Phase 1 built with audio off and logged `audio disabled` once; Phase 3 replaced that with SDL_mixer (below).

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
| `Images/Just tux in his kart.png` (the loading screen's Tux; not in 0.6.2a, added by the user) | None named | STK's application icon: identical to stk-code's `data/supertuxkart_256.png` (added 2020-08-16, "Update SuperTuxKart icon files") and the GitHub organisation's avatar. stk-code names no licence or author for it; its `CREDITS` says only "Assets are released under Creative Commons and other licenses". |

These files, except the icon, are all in the official 0.6.2a release. Upstream later replaced several of them. I have not changed or
removed anything.

## Decisions

- Layout: the upstream tree stays in `supertuxkart-0.6.2a-src/` so the diff against `upstream-0.6.2a` stays readable.
  The XODK Makefile is at the repo root (for `xodk-run.sh ports/supertuxkart`), port code is in
  `supertuxkart-0.6.2a-src/src/xbox/`, and vendored PLIB is in `third_party/plib/`.
- Platform guard: `XODK` (XODK's own define).
- Title: "SuperTuxKart". **Title ID `53544B06`** (approved by the user, 2026-12-04) ("ST", then 0x4B06 for "K" and 0.6). It is not 0 and is
  outside XODK's sample and test ranges.

## Phase 1: the build

- `make` at the repo root uses `xodk.mk` (as the SDK samples do). Sources:
  - STK: the list in upstream's `src/Makefile.am` (read by the Makefile), minus `audio/sfx_openal.cpp` and
    `audio/music_ogg.cpp`, plus `src/xbox/*.cpp`.
  - Bullet: all 91 files in `bullet/src`.
  - PLIB: util, sg, ssg, `fnt.cxx`, `fntTXF.cxx`, and ssgAux's shapes.
- `XODK_EXCEPTIONS := yes`, because STK throws `std::runtime_error`. Defines: `VERSION`, `PACKAGE`, `BT_NO_PROFILE`
  (what upstream's configure sets).
- **Diff against `upstream-0.6.2a`:** 14 upstream files, +75/−20 lines, all behind `#ifdef XODK` except the compiler
  fixes listed below. The rest is new files in `src/xbox/` and `utils/random_shuffle.hpp`.

### What changed, and why

| Change | Where | Behind `XODK`? |
|---|---|---|
| SDL 1.2 → SDL3 layer: `SDL_SetVideoMode` makes one full-screen window with a GL context; events, timers, `SDL_LoadWAV`; gamepads appear as SDL 1.2 joysticks (axes LX, LY, RX, RY, LT, RT; buttons in SDL3 gamepad order). STK's input code is unchanged. | `src/xbox/compat/SDL/*.h`, `src/xbox/sdl12_compat.cpp` | new files |
| No `<windows.h>` | `main.cpp`, `main_loop.hpp`, `track.hpp`, `widget.hpp` | yes |
| No OpenAL: in Phase 1 audio was **disabled** and printed `STK: audio disabled (no audio backend in this build)` (replaced in Phase 3 by SDL_mixer, see audio). STK's existing no-sound-card path loads nothing and plays nothing. | `audio/sound_manager.cpp`, `sfx_manager.*`, `music_information.cpp`, `src/xbox/audio_null.hpp` | yes |
| No ENet: an offline ENet interface. `enet_initialize` succeeds (STK exits otherwise) and prints `STK: networking disabled`; hosting or joining fails, so the game stays single-player (`NW_NONE`). Upstream already hides the network menu (`enable_networking #f`). | `src/xbox/enet_offline/`, `src/xbox/enet_offline.cpp` | new files |
| GL entry points XODK lacks (`glPushAttrib`/`glPopAttrib` for the bits STK uses, client attrib stack, name stack) | `src/xbox/gl_compat.cpp` | new file |
| No GLU include (nothing used it) | `gui/widget_manager.cpp` | yes |
| `gethostname` declared (picolibc hides it once `_WINSOCKAPI_` is defined, which STK's own headers do) | `network/connect_message.cpp` | yes |
| `class btRaycastVehicle::btVehicleTuning;` removed: invalid C++, and the class is already defined via `btBulletDynamicsCommon.h` | `karts/kart.hpp` | no: compiler fix |
| `return false` from functions returning `Widget*` → `return NULL` (same value) | `gui/widget_manager.cpp` | no: compiler fix |
| `std::random_shuffle` (removed in C++17) → `randomShuffle`, the same `rand()`-based shuffle libstdc++ did, so AI kart choice is as random as before | `karts/kart_properties_manager.cpp`, `utils/random_shuffle.hpp` | no: compiler fix |
| Bullet takes its non-Windows branch (upstream's Linux configuration), not the MSVC or Xbox 360 one (`_XBOX` meant the 360 in 2008) | `btScalar.h`, `btQuickprof.h` | yes |
| PLIB: a `UL_XODK` platform (POSIX, no `dlopen`), folders listed with `_findfirst`, no GLX context check (PLIB's `CONSOLE` path), `uint`/`ushort` for the FLT loader, no `MessageBox` | `third_party/plib` | yes |
| PLIB `fntBitmap.cxx` (bitmap fonts) is not built: it needs `glBitmap`. STK uses only texture fonts (`.txf`). | Makefile | build list |

No gameplay, physics or AI code changed.

### Warnings: 93 unique, all from 2009 code, none from the port's own files

| Warning | Count | Where | Why it stays |
|---|---|---|---|
| `-Wwritable-strings` | 58 | PLIB headers and sources (57); `material_manager.cpp` (1) | String literals passed as `char *` default arguments, e.g. `char *indent = ""`. The strings are never written. Fixing would touch every PLIB declaration. |
| `-Wdeprecated-enum-float-conversion` | 10 | `gui/widget.cpp` | Compares float scroll positions with enum sentinels on purpose; same result as with g++. |
| `-Wparentheses` | 6 | `kart_control.hpp` (5), PLIB `ssgLoad3ds.cxx` (1) | `getButtonsCompressed` is an **upstream bug** (`?:` binds looser than `+`), but it only packs network messages, which are compiled out. The 3DS loader is not used. |
| `-Wnontrivial-memcall` | 5 | PLIB ASE and FLT loaders | Loaders STK does not use (it loads `.ac`). |
| `-Wimplicit-const-int-float-conversion` | 4 | `default_robot.cpp` (1), PLIB MDL loader (3) | `INT_MAX` stored in a float as "very far"; the rounding is the same as on x86 with g++. |
| `-Wmacro-redefined` | 3 | `file_manager.cpp`, `loader.cpp` | Their `WIN32` branches define `S_ISDIR` and `F_OK`. **These files get XODK paths in Phase 2.** |
| `-Wswitch` | 2 | Bullet `btGjkEpa2.cpp` | Unhandled enum values with no default case; same as upstream. |
| `-Wuninitialized` | 1 | `main_loop.cpp:40` | `m_curr_time` is initialised from `m_prev_time`, which is declared later. Upstream bug, harmless: `run()` sets both before using them. |
| `-Wmismatched-new-delete` | 1 | PLIB `ssgBranch.cxx:467` | `delete` of a `new[]` int array. Upstream bug; libc++ frees both the same way. |
| `-Wtautological-pointer-compare`, `-Wheader-guard`, `-Wcomment` | 3 | PLIB `ssgaPatch`, `material_manager.hpp` (guard typo `_HP`/`_HPP`; the header is never included twice), Bullet `btQuickprof.cpp` | Harmless. |

## Phase 2: boot and the memory budget

### What is wired (all behind `XODK`)
- **Data:** `FileManager`'s root is `D:` (`xbox_platform.cpp`), so files come from `D:\data\...`. `make` runs
  `tools/stage_data.py`, which hard-links upstream's `data/` into `build/stage/data` without `po/`, the autotools files
  and the desktop icons (808 files, 179 MB). `build/xbox/data` links to it, and `make iso` copies it into the image.
  Upstream's `data/` is never edited.
- **Saves:** the config, highscores, challenges and log go to `E:\UDATA\53544b06\Settings and records\`, a save opened
  with `xodk::console::saves::OpenSave` so the dashboard lists it. Confirmed in xemu: `supertuxkart.cfg` and
  `highscore.data` are written there and read back on the next boot.
- **Defaults:** 640x480 full screen, also as the fallback after a crash at another resolution (`sdldrv.cpp`).
- **Serial markers:** `STK: BOOT`, `STK: stage <name>: free X MB` after file manager, config, sound, track and kart
  lists, GL, PLIB, materials, karts, items/powerups/attachments, fonts and menus; `READY` on the first main-menu frame;
  then `STK: fps N frame M ms free X MB` once a second. An uncaught exception prints `STK: FATAL: <what>`.
- The `snprintf` → `_snprintf` defines (five files), and the `WIN32` `<io.h>` branches in `loader.cpp` and
  `file_manager.cpp`, are off under XODK: picolibc has `snprintf`, and `stat`/`S_ISDIR` come from `<sys/stat.h>`.

### First boot in xemu (serial kernel)
```
STK: BOOT: free 56.6 MB of 64.0 MB
STK: stage track and kart lists: free 56.2 MB
STK: stage GL (SDL window and OpenGL context): free 48.2 MB
STK: stage PLIB: free 48.2 MB
STK: stage materials: free 0.3 MB
STK: FATAL: std::bad_alloc
```
The title then aborts, the dashboard restarts it, and the loop repeats until the timeout. The SDL window and GL context
take 8 MB. The 79 shared materials take 47.9 MB; the estimate below is 42.7 MB plus the models' and PLIB's own data.
The texture data is not stored twice, as the numbers show. Loading the karts runs out of memory.

### Where the memory goes
`tools/texture_budget.py data/` reads every SGI texture header. It gives the GPU size of each texture with its mip
chain, at 4 bytes a texel for RGB and RGBA: PLIB uploads with internal formats 3/4, which XODK stores as 32-bit.

| Loaded | When | Textures | GPU memory |
|---|---|---|---|
| Shared materials (`textures/materials.dat`) | at start | 79 | **42.7 MB** |
| Every kart (model, icon, shadow) | at start | 35 | **28.5 MB** |
| The worst track (`startrack`) | at race start | 21 | **43.6 MB** |
| Next: `xr591`, `islandtrack`, `racetrack` | at race start | | 15.7, 15.4, 14.0 MB |

The largest single assets:
- **`st_title_screen.rgb`, `st_title_screen2.rgb`, `menu_background.rgb`, `menu_background2.rgb`:** 1024x1024 RGBA,
  5.3 MB each, 21.3 MB together. They are menu backgrounds, shared materials loaded at start and kept for the whole game.
- **`wilber2neu.rgb`, `hexley2.rgb`, `elephpant-neu.rgb`:** 1024x1024 RGBA kart skins, 5.3 MB each. `puffy.rgb` is
  1024x512, 2.7 MB.
- **`tracks/startrack/stars.rgb` (2048x1024) and the rest of startrack:** 43.6 MB on its own. `xr591` uses the same
  `stars.rgb`. `islandtrack/sky2.rgb` is 2048x512.
- Sizes of all 445 `.rgb` files (largest side): 2048: 3, 1024: 26, 512: 66, 256: 231, 128 and below: 119.

At start, 64 MB holds the kernel and XBE (7.4 MB), GL (8 MB), 71 MB of textures for menus and karts, and then a
track. Nothing else is counted yet (models, Bullet, the heap). **As shipped, the data needs about 115 MB of textures at
peak.**

### Options (each estimated by the same script: shared + karts + worst track)
| Option | Peak texture memory | Changes |
|---|---|---|
| As now, 32-bit | 114.8 MB | — |
| 16-bit internal formats (R5G6B5 / A4R4G4B4) | 57.4 MB | code only (PLIB's upload); still does not fit |
| Halve every side above 256, 32-bit | 35.8 MB | offline script |
| DXT1/DXT5, sizes kept | 22.1 MB | code only (compress on upload, stb_dxt in XODK) or offline |
| Halve above 512, then DXT | 11.4 MB | offline script + DXT |
| Halve above 256, then DXT | 7.5 MB | offline script + DXT |

Not done before the report, by the rule "report before shrinking". Chosen: **DXT on upload, sizes and source data unchanged.**

### DXT on upload (done)
`ssgMakeMipMaps` (PLIB's only texture upload that STK uses) asks for `GL_COMPRESSED_RGB_S3TC_DXT1_EXT` for power-of-two
RGB images and `GL_COMPRESSED_RGBA_S3TC_DXT5_EXT` for RGBA images. XODK compresses them with stb_dxt as it stores them
(`docs/opengl.md`, S3TC). Luminance images (fonts) and other sizes keep PLIB's format. The change is in the `UL_XODK`
branch of `third_party/plib/src/ssg/ssgLoadTexture.cxx`. PLIB still builds each mip level on the CPU and frees it after
upload, so the CPU copy is temporary: at most one image and its mip chain.

Second boot in xemu (serial kernel):
```
STK: stage GL (SDL window and OpenGL context): free 48.2 MB, at 1.2 s
STK: stage materials: free 38.0 MB, at 8.8 s
STK: stage karts: free 26.6 MB, at 16.7 s
STK: stage data loaded (items, powerups, attachments): free 23.9 MB, at 17.7 s
STK: stage fonts and menus: free 22.9 MB, at 17.8 s
READY
STK: fps 60.0 frame 16.7 ms free 22.9 MB     (ten seconds of these, memory steady)
```
- Shared materials: 10.2 MB measured against 9.2 MB estimated. Karts: 11.4 MB against 7.0 MB of textures; the rest is
  their models.
- With the worst track at 5.9 MB of textures (startrack), plus its models and Bullet, a race should fit in 22.9 MB. This
  is checked in Phase 3.
- Loading takes 17.8 s in xemu, most of it compressing textures. xemu's CPU speed is not the console's: **load time
  needs a console run.** If it is too slow, the next step is the offline script (`stage_data.py` writes DXT files, and
  PLIB reads them with `glCompressedTexImage2D`).
- **Not seen yet:** a picture. xemu takes no screenshots offscreen, so the image quality of DXT (banding, alpha edges
  on the menu and kart textures) has not been looked at. It needs `--window` or a console.
- A frame rate on the menu only. Races are Phase 3 and 4.

## Phase 2 follow-up: the crash at race start

**Reported:** the game crashed in xemu when a race was started from the menu.

**Reproduced** with a test build that starts a race at boot: `make STK_ARGS=-N,--track,lighthouse` builds those
arguments in (an Xbox title has no command line; commas or spaces separate them). New serial markers cover race
loading: `race: world created`, `physics`, `items`, `track loaded`, `karts created`, `ready`.
```
STK: stage race: world created: free 23.1 MB
*** unhandled exception 0xc0000005 at 0x8edd3 (vector 14, error 0x2, address 0x0)
```
`llvm-symbolizer-21 --obj=build/bin/main.exe 0x8edd3`: `btPoolAllocator::btPoolAllocator`, called from
`btDefaultCollisionConfiguration` in `Physics::Physics()`.

**Cause:** Bullet 2.68 allocates its pools up front:
- 65535 persistent manifolds at 496 bytes each on i386 (31 MB);
- 65535 collision algorithms at 80 bytes (5 MB);
- a 5 MB stack allocator.

That is 41 MB. A PC only pays for the pages it touches, but the Xbox commits all of it, so `btAlignedAlloc` returned
NULL and the pool's constructor wrote through it.

**Fix (fit to the hardware, no behaviour change):** under `XODK`, `btDefaultCollisionConfiguration.cpp` uses
1024-entry pools and a 1 MB stack allocator.
- Both pools fall back to `btAlignedAlloc` when full (`btCollisionDispatcher.cpp`), so their size changes nothing in
  the simulation.
- The stack allocator serves only GJK/EPA, which is bounded by 256 EPA iterations (about 120 KB a call, freed per
  block). It has no fallback, so 1 MB leaves a wide margin.
- Physics constants, AI and gameplay are unchanged.

**After the fix, in xemu** (one player against the default AI karts, no input, 15-30 s of racing):

| Track | Load to `race: ready` | Free at `race: ready` | Frame rate |
|---|---|---|---|
| lighthouse | 1.2 s after the menu data | 15.8 MB | 19-35 fps at the start, then 60 |
| xr591 | 7.6 s | 5.0 MB | 40-43 fps |
| startrack (the heaviest) | 13.6 s | **2.4 MB** | 47-49 fps |

- **Was open, now improved (next section): startrack left 2.4 MB free.** Free memory also drifts down slowly during a race (0.3 MB in 30 s on
  lighthouse, probably skidmarks and history recording). A full race there may run out. The main lever is loading only
  the karts in the race instead of all eleven (11.4 MB at start), but that changes the kart-selection screen, so it
  waits for a decision.
- xemu's frame rates say nothing about the console.
- Not yet tested: a race started from the menu with the controller, which belongs to Phase 3 (the controller map).

## Only the racing karts' textures during a race (option 3, chosen by the user)

STK loads all eleven karts at start, so the kart-selection screen can turn any of them in 3D. The menus keep them
all, but a race does not need them.
- **During a race:** `World::init` calls `XboxKartTextures::keepOnly` (`src/xbox/kart_textures.cpp`) before the track
  loads. It frees the GL images of the textures that come from a `karts/` folder and that no kart in the race uses,
  then calls `glFinish` so XODK releases them before the track's textures load.
- **Back to the menus:** `CharSel`'s constructor calls `restoreAll`, which loads those images again from their files.
  The kart-selection screen looks and behaves as before.
- **Not touched:** kart models, physics sizes (computed once at load), icons and shadows.
- **Safety net:** if a race ever starts without passing through kart selection, `keepOnly` also reloads any freed
  texture a racing kart needs.
- **PLIB:** gains `ssgTexture::unloadImage`, `reloadImage` and `isImageLoaded` in a `UL_XODK` branch. The reload uses
  the same steps as the constructor that loads from a file.

**Measured in xemu:**
- **What is freed:** 2.7-4.8 MB of the GPU heap, depending on the karts in the race (the AI karts are random). The
  big ones are the 1024x1024 skins of hexley2, wilber2 and elephpant (1.3 MB each as DXT5) and puffy (0.7 MB).
- **How it shows:** the "free" figure rises less than that, because XODK's GPU heap gives memory back to the system
  only in whole 1 MB regions. The track's textures reuse the space, so the stage markers now also print the GPU
  heap's used and reserved size.
- **Startrack:** 5.2-6.5 MB free at `race: ready`, against 2.4 MB before. Lighthouse: 18.5 MB.
- **Reload test** (`make STK_ARGS=-N,--track,lighthouse,--xodk-kart-texture-test`): 5 s into the race, every freed
  texture is reloaded (10 of 10, 4.8 MB back), then freed again (4.8 MB). The race keeps running.
- **Reload limit:** a 1024x1024 RGBA texture needs about 5.3 MB of CPU memory for a moment while PLIB builds its
  mipmaps and XODK compresses it. The same test on startrack (6.5 MB free mid-race) ran out of memory. In real play
  the reload happens on the kart-selection screen after the track has been freed (about 20 MB free), so this limit
  applies only to the test.
- **Not tested:** the real menu path after a race (results → kart selection) needs controller input, which is Phase
  3. The added load time on the kart-selection screen needs a console.

## Phase 3: the controller

### The map (`UserConfig::setXboxPadDefaults`, `src/xbox/pad_bindings.hpp`)
| Control | Menus (any controller) | Race (player N on controller N) |
|---|---|---|
| A | accept | accelerate |
| B | back | brake / reverse |
| X | clear a binding (options) | drift (skid) |
| Y | | nitro |
| Right trigger | | accelerate (analog) |
| Left trigger | | brake |
| Left stick | (not in menus since 2026-12-06: drift moved the selection) | steer (analog) |
| D-pad | move | steer (left/right) |
| Black | | rescue |
| White | | fire |
| Back | back | look behind |
| Start | accept | pause (STK's race menu); B or "Return To Race" resumes |
| Right stick, stick clicks | | unused |

- X and White swapped at the user's request (2026-12-06): drift on X, fire on White. The help page names X for
  the sharp turn. X still clears a binding in Player Config (a menu binding, apart from the race ones). Checked in xemu
  (`--xodk-log-actions`): X → drift, White → fire.
- Y and Black swapped at the user's request (2026-12-05): nitro on Y, easier to reach mid-race; rescue on Black, out
  of the way of a slip.
- XODK reports White as `LEFT_SHOULDER` and Black as `RIGHT_SHOULDER` (`xodk/src/engines/sdl3/joystick/sdl_joystick.cpp`).
  The triggers are axes from 0 to 32767.
- Players 1 and 2 keep STK's keyboard keys as a last binding, for a USB keyboard.
- **The map is fixed:** saved configs are not read for player bindings. STK saves only one input per action, which
  would drop the second (A and the right trigger both accelerate). Rebinding in the options menu lasts until the
  console is turned off.
- **Upstream bug fixed:** `UserConfig::getInputDeviceName` indexed the gamepad configs by pad number before SDL had
  created any, and crashed while the first config was saved. Upstream's keyboard defaults never reached it; the
  gamepad defaults do. It now checks the index.
- **Dead zone 10% (3277 of 32767; upstream 6%, 2000; 7%, 2294, until 2026-12-06, when the user's pads' stick drift
  got through), from the console:** "Penalty time!!" showed now and then at a
  race's start. That is STK's early-start penalty (any race control held during "Ready, Set": one second held after
  "Go"), and a Duke trigger resting just past the dead zone counts as held. A saved config's smaller dead zone (the old
  default) is raised to it; a larger one, set by hand, is kept. Hardware fit only: the penalty itself is unchanged.
- Pads plugged in later are seen since the controller slots (below, "Controller slots").
- One edge case is as upstream: holding A and the right trigger together, then letting one go, stops accelerating
  until the other is pressed again. The last event wins, as with the keyboard and a stick.

### Tests in xemu, unattended (`tools/pad_test.py`)
`tools/pad_test.py ISO STEPS` boots offscreen with OXOS's uinput test pad on controller port 1 (no window), presses
buttons, and follows the serial log. Under XODK, `MenuManager` prints `STK: menu <id>` (`MenuManagerIDs`) on every
menu change. Test-only flags (`make STK_ARGS=...`; never in a normal build):
- `--xodk-log-actions` prints every kart action with its value;
- `--xodk-autopilot` steers the player kart along the driveline at full throttle (rescue when stuck), so a run can
  reach the finish;
- `--xodk-kart-texture-test`.

Results (xemu, serial kernel):
- **Menu to race to result and back** (`--xodk-autopilot`): main menu → game mode → kart selection → track →
  race options → loading → a 4-lap quick race → race result → main menu. No crash. Frames: median 59 fps, minimum
  8 (xemu figures, not a console's).
- **Every binding** (`--xodk-log-actions`): RT → accel 32767, A → accel, stick → left/right, D-pad → left/right,
  LT and B → brake, X → fire, Y → rescue, Back → lookBack, Black → nitro, White → drift.
- **Pause:** Start → race menu, B → back to the race, Start → race menu → "Setup New Race" → kart selection, which
  reloads the freed kart textures (9 textures, 4.1 MB).
- **Not tested:** players 2-4 (Phase 5), a Grand Prix, a real controller on a console.

## Phase 3: audio (SDL_mixer route, approved by the user)

### Design
- **`src/xbox/audio_mixer.cpp`** is the only file that includes SDL3 and SDL_mixer 3. Its header (`audio_mixer.hpp`)
  has no SDL types, so STK's files, which see the SDL 1.2 layer, can use it.
- **`src/xbox/audio_stk.cpp`** implements STK's `SFXBase` (`SFXMixer`) and `Music` (`MusicMixer`) on it, keeping
  `sfx_openal.cpp`'s and `music_ogg.cpp`'s behaviour. `SoundManager`, `SFXManager` and `MusicInformation` use them
  under `XODK`. `audio_null.hpp` is gone.
- **Start-up:** `SoundManager` starts SDL's audio subsystem itself, because it runs before STK's `SDL_Init`. Then
  `MIX_Init` and a mixer on the default device: 44.1 kHz stereo, played by XODK through the APU.
- **Sound effects:**
  - The WAV files are kept as they are on disc (`MIX_LoadAudio`, no predecoding into float samples).
  - Each is loaded when STK first creates an effect that uses it. `gp_end.wav` (838 KB) waits for the end of a Grand
    Prix, and a few files are never loaded.
  - A mixer track is made when an effect first plays. Most of the ~25 effect objects a race creates never play (an
    AI kart's goo or crash sound).
- **Pitch:** `speed()` uses `MIX_SetTrackFrequencyRatio`, clamped to 0.5-2.0 as OpenAL's `AL_PITCH`. Music's
  last-lap speed-up uses the same.
- **3D sound:**
  - SDL_mixer's listener sits at the origin, and its fall-off is OpenAL's default model (inverse distance, clamped)
    with roll-off 1 (`SDL_mixer_spatialization.c`). STK gives each sound its own roll-off (`sfx.config`).
  - So the backend passes the position relative to the camera, in the same direction, at the distance that gives
    OpenAL's gain for that roll-off: `1 + rolloff * (d - 1)`.
  - Positions are recomputed when the listener moves (`SoundManager::positionListener`, each frame).
  - The listener's frame is its forward direction flattened to the horizontal, with Z up. OpenAL used the full
    orientation; STK's cameras look nearly level, so the difference is small.
- **Music:** streamed from the disc as it plays (`MIX_SetTrackIOStream`) and looped. A whole Ogg file decoded would
  be tens of MB. Stopping releases the stream, as `music_ogg.cpp` did; fades set the track's gain.

### Results in xemu (serial kernel, SDL's dummy audio device on the PC)
- **Sound reaches the mix everywhere.** A test-only meter (`--xodk-log-audio-level`, SDL_mixer's post-mix callback)
  logs each second's loudest sample. During a 4-lap autopilot race through the menus, every second had sound:
  menus, kart and track selection, loading, 343 s of racing, results, and back to the main menu. The race menu
  (pause) goes silent after its first second; upstream pauses all sound there.
- **Music:** the title music (`MayDayMayhem.ogg`), the track's own music, and the title music again after the race.
- **Memory:**
  - SDL audio plus the mixer cost about 0.3 MB at boot, and the XBE grew by 0.3 MB.
  - The menus have 22.4 MB free (22.9 without audio).
  - On startrack, 5.1-5.7 MB is free during the race (5.2-6.5 before audio, with different random karts).
  - Before lazy loading and lazy tracks, startrack had only 1.6 MB free.
- **Peaks of 1.0** (full scale) in loud moments: the float mix reaches the limit and is clipped there. Listen for
  distortion on the console. Lowering the mix gain would change the loudness, so it is not done.
- **The xemu frame rate on startrack fell** from about 48 to 36 fps with audio: Ogg decoding and mixing run on the
  CPU. xemu's CPU speed is not the console's, so this goes to the Phase 4 profile. The APU-voice fallback for sound
  effects is still open if it is too slow.
- **Not checked:** how it sounds (xemu's sound output is not recorded: its SDL has no "disk" driver), split-screen
  (STK turns positional sound off for two or more players), and a Grand Prix ending.

## The frame rate display
- **Upstream already has one:** the race screen's frame rate (`RaceGUI::drawFPS`, `displayFPS` in the config).
  Upstream toggles it with the debug key F12, which the Xbox doesn't have.
- **Clicking both thumbsticks** of any controller during a race toggles it (`sdldrv.cpp`, `xboxThumbClick`). Neither
  thumbstick click is bound to anything else. It prints `STK: frame rate display on/off`.
- **Test builds:** `STK_ARGS=--xodk-show-fps` turns it on from the start.
- **On the Xbox** it also shows the average frame time and free memory: `33 fps 30.1 ms 16.1 MB`. Like upstream, it
  is updated every 50 frames.
- **Size:** 40, the race timer's size, on the timer's line (upstream 48; the user, 2026-12-05).
- **The state is saved** with the rest of the config (`displayFPS`), as upstream does.
- **Cost:** a handful of font quads and a `snprintf` every 50 frames. In xemu on lighthouse, alternating 20 s blocks
  with it on and off showed no difference: 33.1 fps on, 30.9 off. The difference is noise; both swing between 15
  and 45 fps with the karts' position on the track.
- **Not seen:** xemu offscreen takes no pictures, so the overlay's placement and legibility are unchecked. The
  console run will show them.

## The log file (for consoles without a serial port)
- **Where:** `E:\UDATA\53544b06\stk-log.txt`, next to the save, fetched over FTP. The run before is kept as
  `stk-log-previous.txt`. It's plain text with CR LF line ends, and each line starts with the seconds since boot.
- **What:** everything the game prints to stdout and stderr: the stage markers, menu changes, music, errors, the
  per-second line, and a summary per race. Lines XODK writes straight to the kernel's debug output (`SDL audio:`,
  `OpenGL:` notices) are not in it.
- **How** (`src/xbox/run_log.cpp`):
  - It wraps the put function of picolibc's stdout and stderr streams (XODK's console streams, which still go to the
    debug output as before) and keeps what was printed in a 16 KB buffer.
  - At each stage marker and once a second, the buffer goes to the file.
  - OXOS's file system cache is write-through, so a crash or a reset loses at most the last second.
  - The file stops at 4 MB; an hour of racing is about 250 KB.
- **The per-second line** now also has that second's worst frame and its lowest free memory, both measured on
  every frame: `STK: fps 33.1 frame 30.2 ms free 5.1 MB worst 45.0 ms lowest 4.8 MB`.
- **Race summary**, when a race ends (or restarts):
  `STK: race summary: lighthouse, 4 karts, 45 s, average 27.1 fps, slowest second 15.5 fps, worst frame 103.0 ms,
  51.4% of frames over 33 ms, lowest free 15.5 MB`. The frame that loaded the race is not counted, but the results
  screen is.
- **Tested in xemu:**
  - The game's lines in the file match the serial log.
  - Two boots on one disk image keep the first run's log as `stk-log-previous.txt`.
  - The menus stay at 60 fps with a worst frame of 18 ms, including the seconds with a write.
- **Test tooling:** `tools/pad_test.py --fetch 'E:\UDATA\53544B06'` copies the folder off the virtual disk after a
  run, and `--hdd IMAGE` keeps a disk between runs.

## First hardware results (reported by the user, 2026-12-04)
- **startrack**, from the frame rate display (updated every 50 frames):
  - lowest frame rate 30 fps;
  - lowest free memory 0.8 MB, against 5.1-5.7 MB in xemu. Why the console has less is not known yet; the log file's
    per-frame lows will show when and where it happens.
- **A crash when using the in-game reset** (OXOS's LT + RT + BACK + BLACK: a toast, then a cold boot after 1 s).
  - Neither STK nor XODK has an in-game reset of its own.
  - In that second the game also sees those buttons (brake, accelerate, look back, nitro).
  - Not yet known what the crash looked like. OXOS logs the shortcut in `C:\OXOS\log\extensions.log`; the game's
    log shows what it was doing up to the reset.
- **startrack, won, then a crash at the end** (the user's log file, 2026-12-04). The race ran to 361 s, then the 10 s
  finish delay (`delay-finish-time`) ran at 60 fps, and the log stopped at 371 s, where the results step starts. It
  had 2.5 MB free.

## The crash at the end of a won race (fixed)
- **Reproduced in xemu** with the test switch `--xodk-finish-early`: the player's kart finishes 20 s into the race
  while the others race on, which is the path after crossing the line first. The serial log showed
  `assertion "kartId >= 0 && kartId < int(m_kart.size())" failed` (`World::getKart`), then the title stopped and the
  console restarted, three times in one run.
  - The console's log file had no assertion line: it was printed less than a second before the stop and never
    written. stderr lines now go to the file at once.
- **Cause, an upstream bug:**
  - `LinearWorld::raceResultOrder` filled `order[position - 1]` for each kart, in an uninitialised array.
  - Two karts can end with the same position: a kart's position freezes when it finishes, at its value from the
    frame before, and `LinearWorld::update` has upstream's own debug check for "the double position error".
  - A position nobody had then left an entry unset, and the results screen (`RaceResultsGUI::displayKartList`) read a
    kart with that garbage id.
  - Only the finish-delay path (the player done, others still racing) hit it in the tests. When every kart has
    finished, the positions were unique.
- **Fix (unconditional, as for `getInputDeviceName`):** `raceResultOrder` lists each kart once, sorted by position,
  then finish time.
  - Positions, points and highscores are unchanged.
  - Two karts with the same position show the same number, as the race had them.
- **Markers:** each race-end step is now a marker that goes to the log file at once (race over, highscores, unlocks,
  estimated times, results screen built). Each kart's result is logged as `STK: race result: 2. nolok, 60.92 s`, with a
  note on a duplicate position.
- **Tested in xemu:**
  - The finish-first path on lighthouse and on startrack (2.8 MB free when the results screen is built): results,
    then back to the main menu, no restart. The log showed the duplicate (`3. tux`, `3. wilber2`, nobody 1st).
  - The normal path (every kart finished): positions 1-4, back to the menu.
- **Not known:** whether the console's race had a duplicate position. The next log file shows it in the
  `race result` lines.
- **Open:**
  - After a startrack race, the main menu has 8.1 MB free against 22 MB at boot, though the world and track are
    deleted. "Free" counts the kernel's free pages; memory the C heap freed stays in the heap and is reused by later
    allocations, but not counted.
  - Whether a second race fits needs a test: two races in a row.

## Second console run (the user's log file, 2026-12-04, with the race-end fix)
- **Two races in a row**, startrack, then lighthouse, both won on the finish-delay path, results screen and back:
  no crash. Positions were unique in both, so this run does not show whether the first crash had a duplicate.
- **startrack:** average 48.4 fps, 2.7% of frames over 33 ms, worst frame 74 ms, lowest free 2.8 MB (at the results
  screen). The track took 19 s to load.
- **lighthouse after startrack:** average 39.2 fps, 14.3% of frames over 33 ms, worst frame 110 ms, lowest free
  5.4 MB.
  - It loaded in 2 s with only 0.5 MB of new memory: what startrack freed was reused, as the C heap keeps freed memory
    without the kernel counting it free.
  - The GPU heap stays at 27.6 MB reserved after startrack (it only gives back whole free 1 MB regions).
  - Whether a second startrack race fits is still untested.
- **Boot to the main menu:** 30 s on the console (17.7 s of it materials, 10 s karts), against about 18 s in xemu.
- **Statistics bug, fixed:** the race summary's "slowest second" included the second that ends on the race's first
  frame, which still holds the track's loading (0.3 fps on startrack). Only seconds that start after the race does
  count now.

## The kernel crash on the in-game reset (fixed)
- **Cause:** not the reset itself.
  - In STK's main menu, B and Back mean "leave", which exits the title at once (`MainMenu::handle`, `GA_LEAVE`).
  - BACK is part of OXOS's reset combination (LT + RT + BACK + BLACK), so pressing it at the main menu quit the title.
  - STK's teardown (`CleanTuxKart`, after the main loop) then crashed: `*** unhandled exception 0xc0000005` writing
    0x2a4b6c in `ItemManager::~ItemManager` (`ssgBase::deRef`), then bug check 0x1E. The console's log ended with
    `STK: menu 14` (MENUID_EXITGAME).
  - Reproduced in xemu by holding the combination at the main menu.
- **The teardown bug (open, upstream):**
  - A model pointer in `ItemManager::m_all_models` held 0x2a4b68, an address in the image's read-only data
    (`.rdata`, where vtables are).
  - So the map's memory was freed and reused by something else before the destructor ran. Nothing deletes the item
    manager twice; the cause is not found.
  - A heap corruption earlier in the run is not ruled out. The debugger (a watchpoint on that map node) would find it.
- **Fix, under XODK:**
  - **Quit:** after the main loop, the config is saved as before, then the title calls
    `xodk::title::LaunchDashboard(MAIN)` and skips STK's teardown. An XODK title returning from main quick-reboots
    into the dashboard anyway, and the kernel takes all memory back.
    - The teardown is skipped, not fixed: it only frees memory the dashboard's start frees anyway.
  - **Main menu:** B and Back no longer quit the title; the Quit entry still does. One press would end the title on a
    console, and BACK is part of the reset combination.
- **Tested in xemu:**
  - LT + RT + BACK + BLACK held at the main menu: the title stays up, and OXOS's kernel power-cycles the console
    after 3 s (its fallback; the xemu disk has no reset extension) to a clean cold boot.
  - B and Back at the main menu: nothing happens.
  - Quit: `STK: quit: back to the dashboard`, then a quick boot, no crash.
  - Not tested: OXOS's 1 s reset with its toast (the extension) during a race. The next console run will show it.

## Fonts: Cantarell, as in STK 1.5 (requested by the user, 2026-12-04)
- **Before:** STK 0.6 draws all text with PLIB texture fonts (TXF), and loaded `DomesticMannersLatin1.txf` (512x512,
  153 characters) twice, as two separate textures for the menus (`font_gui`) and the race screen (`font_race`).
- **The font:**
  - STK 1.5 uses Cantarell for text and Sigmar One for the HUD's digits (`data/stk_config.xml`, `fonts-list`).
  - The user chose Cantarell everywhere: a second font would cost another texture in races, which had 2.8 MB free on
    startrack.
  - `third_party/fonts/Cantarell-Regular.otf` is Cantarell 0.303 from stk-code's tag `1.5`, with SHA-256 in its
    README.
  - **Licence:** SIL OFL 1.1, copyright 2019 The Cantarell Project Authors, with no Reserved Font Name. stk-code's
    OFL file carries Sigmar One's copyright header, so `third_party/fonts/OFL.txt` has Cantarell's own notice from
    the font's name table. The disc carries it as `data/fonts/Cantarell-OFL.txt`.
- **The conversion** (`tools/make_txf.py`, run by `tools/stage_data.py` when its inputs change; upstream data is
  untouched):
  - It draws each character of `DomesticMannersLatin1.txf` with FreeType (Pillow) at the largest size that packs
    into 512x512 with a 3-texel margin for PLIB's mipmaps: 58 px, 153 glyphs.
  - It writes PLIB's byte-format TXF.
  - **Size:** PLIB scales text by the header's height. Matching the old font's capital height made text 26% wider,
    and the menus and HUD are laid out for the old widths. So the height (57) is chosen to match the old font's
    average letter width. Strings now take 95-101% of their old width ("Single Player" 5.84 vs 6.12 heights,
    "0:42.7" 2.84 vs 2.80).
  - `make_txf.py --preview OUT.png A.txf B.txf` reads TXF files back and draws sample text, for checking without a
    console (xemu offscreen takes no pictures).
- **In the code** (`gui/font.cpp`, under XODK): both `Font`s use `Cantarell-Latin1.txf` and share one `fntTexFont`.
- **Results in xemu:**
  - The font loads with no PLIB warning; menus, a race, pause and resume all ran.
  - At the main menu 23.4 MB is free (22.4 before) and the GPU heap has 20.0 MB used (20.6 before): the second copy
    of the font is gone.
- **Not checked:** how it looks on screen (layout, legibility at STK's small sizes). The console run will show it.
- **On the console** (the user, 2026-12-04): the finish message was too long. "You finished the race!" is drawn at size
  60, 48 points at 640x480 (`Font::Print` scales by width/800), so 466 of 640 pixels wide, reaching into the HUD's
  sides; upstream sized it for 800x600.
  - Under XODK it is now two centred lines, "You won" / "You finished" over "the race!" (`PlayerKart::raceFinished`;
    `RaceGUI` stacks consecutive messages top to bottom). The widest line is 267 pixels.
  - The other race messages measure 226-381 pixels at 640x480 and are unchanged.
- **On the console** (the user, 2026-12-04): text sat too low in the menus' boxes, by about half its height.
  - **Cause:** `Widget` draws each line with its baseline half the text size under the box's middle. That offset is
    not scaled at 640x480 while the text is (size 24 is drawn at 19 points, baseline 12 pixels down), so capitals
    are centred when their middle is at 0.63 of the size.
  - The old font's capitals fill 0.07-0.99 of the size (middle 0.53, about 2 pixels low). Cantarell's filled 0-0.70
    (middle 0.35, 5-6 pixels low, the descenders on the box's edge).
  - **Fix**, in `tools/make_txf.py`: all glyphs are raised by 16 texels (0.28 of the size), so the capitals' tops
    are where the old font's are (0.98 against 0.99) and their middle is at 0.63. No ink goes higher than the old
    font's did, so the HUD and messages keep their room; descenders now stay above the baseline (+0.02).
  - Simulated main-menu buttons (old font, before, after) were checked; the console run will confirm.

## Third console run (the user's log file, 2026-12-04)
- OXOS's in-game reset at the main menu worked (B and Back no longer quit there).
- **snowmountain**, 4 karts, the player 3rd, through the finish delay to the results and back: average 40.8 fps,
  slowest second 20.2 fps, worst frame 81 ms, 10.7% of frames over 33 ms, lowest free 8.9 MB.

## The kernel panic after a 3-lap race (fixed, 2026-12-04)
- **On the console:** sandtrack, 3 laps, the player finished first. OXOS showed bug check 0x1E, an access violation at
  0x0011AB73 reading 0x33383433, right after `STK: menu 8` (building the results screen). 0x11AB73 is `free` in
  dlmalloc. 0x33383433 is the text "3483".
- **Reproduced in xemu every time**: through the menus, 3 laps, `--xodk-finish-early`. Same address, 0x33383433.
  - The race results showed the AI karts' estimated finish times as 1.8e26 s.
  - The stack held pieces of "-2147483648".
- **Cause, two upstream bugs:**
  - `LinearWorld::terminateRace` gave each kart still racing the time in `KartInfo::m_estimated_finish`. That is only
    computed during a kart's last lap, and was never initialised, so a kart a lap or more behind got garbage. The
    1-lap tests before never hit it: there every kart is on its last lap.
  - `BaseGUI::TimeToString` printed that time with `%d` minutes (-2147483648) into the results screen's 20-byte
    `sTime`, overflowing the stack. That included the pointer the screen later frees, and `free` faulted on it.
- **Fixes (unconditional, as for the other upstream bugs):**
  - `terminateRace` calls `estimateFinishTimeForKart()`. That function exists for this: average speed so far over
    the distance left, and its comment says it keeps the karts' order.
  - `m_estimated_finish` starts at -1 at race start and restart. The faster-music check already ignores values of 0
    or below.
  - `TimeToString` clamps the time to 0-999 minutes, so its text is at most "999:59:9".
- **Tested in xemu:** the reproducer, 2 runs of 2 races each through the menus, all passed. The estimated times were
  356-510 s and in position order.
- **The teardown use-after-free** (quit, `ItemManager`) is a different bug and stays open: it happened at quit with no
  race played.

## Race HUD inside the TV's safe area (the user, 2026-12-05)
- **On the console:** the energy (nitro) meter was off the screen's right edge, the kart icons sat close to the left
  edge, and each position number ("1st") covered part of its icon.
- **Cause:** upstream places the HUD for a PC monitor. At 640x480 the meter is 8-24 pixels from the right edge, the
  icons 5 pixels from the left, the map 10 pixels from the bottom, and the speedometer 10 pixels from the right and
  bottom. A TV hides 5-10% of each edge (overscan).
  - The position digit started 7 pixels left of its icon, and its suffix was drawn inside the icon. Cantarell's
    heavier digits made that cover more than the old script font did.
- **Fixes** (`gui/race_gui.cpp`, under XODK):
  - `drawStatusText` widens the HUD's projection, so the whole HUD (messages, map, fps, splitscreen views) keeps its
    layout but is drawn into the middle 95% of the screen, 16 pixels in from the sides and 12 from the top and
    bottom. The HUD's elements and text are 5% smaller.
    - The first version used 5% (32 and 24 pixels); the user found that too much.
    - From the edges at 2.5%: the meter 24-39 pixels (upstream 8-26, 18 wide with its border), the speedometer and
      map 26 sideways and 22 from the bottom, the timer about 28 from the top, the position numbers 21.
    - If the TV still cuts something, `SAFE` is the one number to raise.
  - `drawPlayerIcons` gives positions a column of their own, 31 pixels wide, left of the icons: the digit, then its
    suffix raised just after the digit's width, at upstream's heights. The widest ("4"/"8" with "nd"/"th") is 28
    pixels, and races have at most 8 karts, so always one digit.
- **After xemu screenshots** (the user's choices, 2026-12-05):
  - The positions' "st", "nd", "rd", "th" (size 13, 7 pixels tall) were unreadable and are gone. The column holds
    the digit only and is 20 pixels wide (the widest digit is 16).
  - "REV" (under the speedometer when reversing) covered the dial. It moves left by 1.5 times its own width
    (59 pixels at 640x480).
  - The race time is two thirds of upstream's size (40, not 60; digits about 21 pixels tall). It is left-aligned
    where the longest time `TimeToString` shows, "999:59:9" (130 pixels), ends 10 pixels from the right edge, so it
    never moves as it grows. Its top stays where it was.
- **Checked:**
  - A drawing of the HUD's rectangles and text from the code's coordinates, upstream against XODK (at 5%), with a 5%
    band marked.
  - Screenshots of the race in xemu (OXOS's `tools/xemu_screenshot.py`, with `SDL_VIDEODRIVER=x11` on a Wayland
    desktop).
  - A race in xemu through the results and back to the menu.
  - Only the console shows the real picture.

## Loading screen (the user, 2026-12-05)
- **Before:** the screen stayed black for about 45 s on the console before the main menu.
  - Of that, the title's own loading is 30 s. The rest is the disc and the XBE loading before the title runs, which
    the title cannot draw over.
  - The display exists from 2.5 s into the title; then materials take 15 s, karts 10 s, and items and the rest 2 s.
- **The picture** (`tools/make_loading.py`, run by `stage_data.py`; the source art is untouched):
  - It is composed from the sky, clouds and logo of STK's `st_title_screen.rgb`, and Tux in his kart from
    `Images/Just tux in his kart.png` (256x256 with transparency, supplied by the user, 2026-12-05). It is STK's
    application icon from stk-code (`data/supertuxkart_256.png`); its licence is open (Licences).
  - The first version cut Tux out of `st_title_screen2.rgb`'s green circle instead (a key on greenness inside a
    fitted rim). The user's picture replaced it: more detail, and no keying edges.
  - Tux is drawn 250 pixels high (enlarged from 197), with a soft shadow, and "Loading" in Cantarell above an empty bar slot.
  - It is stored as `textures/xodk-loading.bin` (786 KB, 512x512 RGB with a 12-byte header), which the title reads
    without PLIB.
- **In the title** (`src/xbox/loading_screen.cpp`, hooked under XODK):
  - `main.cpp` starts it once GL is up, and sets the bar's range for each part, weighted by the console's times:
    materials 0-55%, karts 55-92%, the rest 92-99%. It ends after the main menu is built.
  - The bar moves within materials by the read position in `materials.dat` (`MaterialManager::pushTempMaterial`), and
    within karts by kart folder (`KartPropertiesManager::loadKartData`). Both calls do nothing after start-up, so
    tracks loading their materials are unaffected.
  - It redraws at most every 150 ms and when the bar would move by less than a pixel it skips.
  - The fill is a yellow-to-orange gradient like the logo's.
  - **Memory:** the texture (about 1 MB of GPU memory) is deleted before the menu. At the main menu the GPU heap is
    the same as before (20.0 MB used) and main memory is 23.2 MB free (23.4 before).
- **xemu:** 28 pictures in 11.7 s, then menus and a race as before; xemu screenshots show the picture and the bar
  filling. The console shows how it looks on a TV.

## Hardware crash 2: starting startrack after another race (fixed, 2026-12-05)
- **On the console** (the Phase 4 build, 5a03b8f): lighthouse to the finish, back through the menus, then startrack.
  OXOS showed bug check 0x1E, an access violation at 0x0009E527 writing to 0x0000000C. The log stops after
  `STK: stage race: items` (12.0 MB free), so it happened while the track loaded.
- **Symbolised** (`llvm-symbolizer` on that build's `build/bin/main.exe`): `btAlignedObjectArray<btVector3>::copy`,
  inlined into `reserve` and `push_back`, from `btTriangleMesh::addTriangle`. That's Bullet building the track's
  collision mesh. Bullet grows the vertex array by doubling. `btAlignedAllocInternal` returned NULL, Bullet never
  checks, and copying the first vertex wrote its 4th float to NULL + 12.
- **Why there was no memory:** startrack's mesh is 25,322 triangles, 1.2 MB of vertices. The last doubling asks for
  1.5 MB in one piece while the old 0.75 MB array is still held. After a race the heap is fragmented: on the console
  free memory at the same stage was 20.4 MB for the first race and 12.0 MB for the second. Loading startrack's model
  and textures takes about 8 MB of that before the physics mesh is built.
- **xemu does not reproduce it.** I added the test flag `--xodk-then-startrack`: 3 s into the results of the first
  race, it goes back to the menus and starts startrack (`make STK_ARGS=-N,--track,lighthouse,--laps,1,--xodk-finish-early,--xodk-then-startrack`).
  Even without the fix startrack loads, with 17.3 MB free at `items` against the console's 12.0 MB. xemu skips the
  menus and kart texture reloads the user went through, and its memory is laid out differently.
- **Fixes (XODK only):**
  - `Track::createPhysicsModel` counts the triangles first (`countTrackTriangles`, the same filter as
    `convertTrackToBullet`) and reserves each mesh at its final size. Bullet's own hook does it:
    `btTriangleMesh::preallocateVertices`, a no-op upstream. Building the mesh is now one allocation of exactly 1.2 MB,
    with no doublings and no old array held. In xemu the mesh step cost 2.6 MB of free memory instead of 3.6 MB.
  - Bullet's allocator (`btAlignedAllocInternal`) now calls `XboxPlatform::outOfMemory` when `malloc` fails. That logs
    `STK: out of memory: <what> needs N MB in one piece, M MB free in all` to serial and `stk-log.txt`, flushes the log
    and returns to the dashboard's error page. Untested: no run has run out of memory there since.
  - New log lines: `STK: track physics: N triangles (MB of vertices) ... free` and the stage
    `race: track physics mesh`.
- **Tested in xemu:** the two-race reproducer with the fix. startrack loads and the race starts, 5.8 MB free at
  `ready`.
- **Found while testing, still open:** in the second race XODK's OpenGL printed
  `OpenGL: out of memory: the command stops with GL_OUT_OF_MEMORY` once while startrack loaded. That's a C++
  allocation failing inside a GL call (`GuardAllocations`), most likely a display list or an array copy of the track.
  It doesn't crash, but some of the track may not be drawn. It doesn't happen when startrack is the first race. Both
  issues come from memory being short after a race, which is the next thing to look at: what a finished race leaves
  allocated.

## Phase 4: profiling on the console (started 2026-12-05)
- **What the console has shown so far** (race summaries): startrack 48.4 fps with 2.8 MB free at the lowest;
  lighthouse 39.2 fps and snowmountain 40.8 fps, with 10-14% of frames over 33 ms and worst frames of 80-110 ms.
- **First, measure where the time goes** (XODK's `PERFORMANCE.md`, section 1: on a console, splitting the CPU's
  work from the waits for the GPU and the vertical blank). `src/xbox/frame_profile.cpp`:
  - The main loop marks the end of each part of a race frame (`XODK_PROFILE_LAP`): input, logic (`World::update`:
    physics, karts, AI, items), scene (`Scene::draw`: the 3D scene), hud (`MenuManager::update`), sound
    (`SoundManager::update`), other (the frame limiter, network calls, history) and swap (`glFlush` and the swap:
    the GPU finishing the frame, then the vertical blank).
  - Each part's time comes from the processor's cycle counter (733 MHz). Each part's wait for push buffer room,
    from `gpu::GetPushBufferStatistics`, is shown as "(gpu N)": the GPU is behind there.
  - Sounds loaded from the disc during a frame (they load on first use) are counted, since they are a likely cause
    of single slow frames.
  - **Lines, during races:**
    - `STK: frame parts: ...` once a second, after the fps line: each part's average a frame, and the push buffer's
      size a frame (a measure of the drawing sent).
    - `STK: slow frame N ms: ...` for a frame over 50 ms, at most 3 a second: its parts, and the sounds loaded in it.
    - `STK: race parts: ...` after the race summary: the race's averages, and how many frames over 33 ms each part
      was the largest in.
  - The audio mixer runs on its own thread; its time falls into whichever part was running. A race with music and
    sound effects off (STK's options) shows its share.
- **xemu** (only that the lines work; its speed is not the console's): on mines the parts add up to the frame time,
  the scene takes most of it, and no GPU waits are reported.
- **First console race with the profile** (lighthouse, 4 karts): `input 0.1 logic 3.7 scene 18.0 hud 3.7 sound 0.0
  swap 0.2 ms a frame; push buffer 163 KB a frame; frames over 33 ms by largest part: input 1, logic 3, scene 822`.
  There are no GPU waits and the swap is short, so the CPU is the limit, and almost all of it is drawing the scene.
- **Console run 2026-12-05** (`console-logs/stk-log-5-12-11-20.txt`, with the crash 2 fix). lighthouse, then
  startrack, then lighthouse again; the third race has no music line, so it was most likely the run with audio off.
  | Race | fps | logic | scene | hud | swap | push buffer | frames over 33 ms (largest part: scene) |
  |---|---|---|---|---|---|---|---|
  | lighthouse | 39.9 | 3.5 | 17.4 | 3.8 | 0.2 | 154 KB | 12.0% (845 of 848) |
  | startrack | 38.1 | 3.6 | 16.4 | 5.8 | 0.2 | 168 KB | 10.8% (1169 of 1174) |
  | lighthouse, audio off | 42.3 | 3.2 | 16.6 | 3.6 | 0.1 | 166 KB | 11.2% (835 of 837) |
  - startrack loaded after lighthouse without a crash; the mesh step took 6.2 MB down to 3.8 MB free. Memory is
    still tight: 2.6 MB free at `ready` and 1.3 MB at the lowest during the race.
  - **CPU-bound:** no GPU waits in any part and the swap is 0.1-0.2 ms, so the GPU and the vertical blank never hold
    a frame. 16-bit colour or the swap interval would not help. The time is the CPU sending the scene: 16-17 ms a
    frame, and the largest part in almost every slow frame. The slowest lighthouse frames sent about 355 KB of push
    buffer, twice the average.
  - Audio costs about 1.5 ms a frame (39.9 vs 42.3 fps).
  - The HUD costs 3.6-5.8 ms a frame, a lot for 2D.
  - Sound loads caused 1 of 85 slow-frame reports.
- **Console run with the draw counts** (`console-logs/stk-log-5-12-12-10.txt`, deployed over the network, audio off):
  | Race | fps | scene | of it: tree walk | draws | draws a frame | texture binds | frames over 33 ms |
  |---|---|---|---|---|---|---|---|
  | lighthouse | 40.9 | 17.7 | 1.8 | 15.8 | 1200 | 35 | 11.7% |
  | startrack | 44.4 | 14.2 | 1.4 | 12.7 | 938 | 35 | 3.9% |
  - Each draw costs about 13 microseconds on the console, and the scene time follows the draw count. Seconds with
    2,200 draws took 28 ms of draws, seconds with 800 took 11 ms. The texture changes are few (about 35 a frame), so
    the draws are many small pieces of the track sharing a handful of textures.
  - **The next change:** merge the leaves that share a state (below).
  - startrack after lighthouse: 1.8 MB free at `ready` and at the lowest, with no crash.
- **Next:** the user's console runs, then changes where the numbers point (from `PERFORMANCE.md`: 16-bit colour,
  swap interval, draw submission, first-use costs).

## Phase 4: merging draws (2026-12-05)
- **Where the draws were** (test flag `--xodk-dump-scene`: the scene graph's top-level entries, 5 s into a race): not
  the track. lighthouse's track model is 24 leaves. Each kart is 427-663 leaves of 5-9 triangles:
  `KartModel::loadModels` runs PLIB's `ssgStripify`, which turns the model into hundreds of short strips, each its
  own draw. Strips of one triangle got no display list either (`SSGHelp::createDisplayLists` skips them), so they
  were drawn from client arrays. 4 karts in view were about 2,100 of the 2,250 draws a frame.
- **`src/xbox/merge_draws.cpp`, `mergeSiblings`,** for kart models after `ssgStripify`: in each branch, the leaves
  that share a state, draw callbacks and face culling become one indexed leaf (`ssgVtxArray`, `GL_TRIANGLES`). They
  stay in the branch's own space, so the wheels' transforms and anything moving are untouched. Example: tux.ac, 634
  leaves into 6.
  - Left as they were: selectors' kids (they pick by number), translucent leaves (drawn last, in tree order), leaves
    without normals or texture coordinates, lines and points, and leaves with traversal callbacks.
  - A group is left as it is when free memory is under twice its estimated size plus 2 MB, or when an allocation
    fails (`std::bad_alloc`).
  - `--xodk-no-merge` (test builds) turns it off, to compare.
- **A track merge was tried and removed:** joining the track's static leaves by state, in pieces of about 1,000
  triangles. A track's model is already few leaves (lighthouse 24 into 11, startrack 19 into 15), and on startrack it
  cost 2.1 MB of free memory. On the console, startrack after lighthouse then ran out of memory in it (`std::bad_alloc`,
  1.3 MB free); STK caught it and quit to the dashboard.
- **The staging ring** for client arrays is 512 KB instead of XODK's default 2 MB (`XODK_GL_STAGING_BYTES`, as
  `PERFORMANCE.md` suggests for titles drawing from display lists).
- **Memory, xemu:** 26.5 MB free when the first race starts (21.4 MB before: hundreds of small leaves cost more than a
  few large ones). startrack after lighthouse: 10.5 MB free at `ready` (3.7 MB before), no `GL_OUT_OF_MEMORY`.
- **Memory a race left behind (found and fixed, xemu):** malloc had 4.1 MB in use when lighthouse started and 7.4 MB at
  the same point of the next race.
  - **How:** `src/xbox/alloc_trace.cpp`. In test builds it replaces operator new and delete and records each live
    allocation's size and caller. With `--xodk-trace-allocations`, as each race after the first loads, it lists by
    caller what the previous race allocated and never freed. The callers are symbolised against
    `build/bin/main.exe` with `llvm-symbolizer`. Normal builds leave operator new alone.
  - **Found:** 2.29 MB still alive from race 1.
    - **1.9 MB: STK's race history** (`History`). It records each kart's controls, position and rotation for the
      last 10,000 frames, for replaying a race on a PC (`--history`). The vectors are sized at the first race and
      kept: 0.5 MB a kart, 3.8 MB with 8 karts. Nothing on the Xbox saves or replays it, so under XODK
      `initRecording` frees them and records nothing unless `--xodk-history` is given (test builds). No gameplay
      change.
    - **300 KB: the particle systems' arrays** (smoke and nitro, 2 a kart). They were made from memory PLIB's arrays
      don't own (`new sgVec3[]`), so they were never freed; upstream marks it "FIXME LEAK". Fixed unconditionally:
      the arrays allocate their own memory, full size, and go with the leaf.
    - **Left:** about 90 KB of display lists of the kart models (kept with the models, rebuilt each race) and the GPU
      heap's bookkeeping.
  - **After:** 0.14 MB still alive from race 1. malloc has 5.2 MB in use when the second race starts (7.4 MB before),
    and 2 MB more is free there.
  - Stage lines show malloc's use, and `malloc_trim` runs before each race loads. It gave back 0-0.1 MB: the space
    malloc keeps is not at its heap's top.

## Console run after the merge and the memory fixes (2026-12-05, new FATX drive, gdb attached)
`console-logs/stk-log-5-12-gdb-14-00.txt` (the gdb session's output). Audio on.
| Race | fps | slowest second | worst frame | frames over 33 ms | scene | draws a frame | free at `ready` / lowest |
|---|---|---|---|---|---|---|---|
| lighthouse | 59.2 | 47.4 | 80 ms | 0.0% | 5.2 ms | 177 | 23.0 / 20.6 MB |
| startrack, after lighthouse | 59.6 | 51.3 | 85 ms | 0.0% | 4.9 ms | 164 | 5.5 / 5.3 MB |
- Before the merge: lighthouse 40.9 fps with 11.7% of frames over 33 ms, startrack 44.4 fps with 3.9%.
- startrack after lighthouse loaded and finished (it ran out of memory twice before).
- **The user checked on the TV:** the merged karts look right, and the frame rate line at the timer's size reads well.
- **Open:** startrack's track took 42 s to load (`items` to `track physics mesh`), against about 16-20 s in the
  earlier console runs. This was the first run on the new drive and with gdb attached; the next runs will show
  which.

## Phase 4: the HUD
- **Measured** with `--xodk-hud-profile` (test builds): `STK: hud parts:` every 120 race frames, each piece's time a
  frame. In xemu on startrack the HUD took about 8 ms, 5 of them the minimap.
- **The minimap** (`Track::draw2Dview`) sent the track's outline in immediate mode every frame: a filled strip, the
  two edges as lines and a point at each joint, 8 vertices a driveline point. Upstream's FIXME there says it should
  be prebuilt. Under XODK the outline is compiled into a display list the first time it is drawn and replayed after
  that; it is rebuilt if its place changes and deleted with the track (`Track::cleanup`). The same GL commands, so
  the same picture (checked in a screenshot). The karts' dots are still drawn each frame.
- **After (xemu, startrack):** the map 5.0 to 0.2 ms, the HUD 8 to 3.3 ms, the push buffer 106 to 80 KB a frame.
- **What's left** is text, about 0.1-0.3 ms a string (each `PrintShadow` draws it twice): kart icons 1.0 ms, the
  frame rate line 0.8 ms (only when shown), lap 0.4, energy meter 0.3, timer 0.3.
- **Console:** not measured yet.

## Phase 4: slow track loads (fixed)
- **On the console** startrack's track took 21 s to load in the morning's runs (exFAT drive), 41 s with gdb attached
  and 33 s without it on the new FATX drive (`console-logs/stk-log-5-12-tracks.txt`). In xemu it takes about 10 s.
- **Ruled out:** the GL staging ring (2 MB and 512 KB load alike in xemu) and the drive's speed (startrack's files
  read back over FTP at 8-10 MB/s, the network's limit).
- **The cause: many small reads.** PLIB's SGI loader read an RLE texture a row and a channel at a time, seeking before
  each read: about 1,500 reads of the disk for a 1024x512 texture. Each costs a trip through the kernel's file
  system, which on the FATX drive is much dearer than on exFAT. Under XODK the file is read whole and decoded from
  memory (`ssgLoadSGI.cxx`; without the memory for it, as before). No difference in xemu, where reads are cheap.
- **Measured:** `STK: track textures: N loaded in T s: files F s, mipmaps M s, GL upload U s` as each track loads
  (PLIB's `ssgXodkLoading`).

| startrack on the console (FATX) | load (`world created` to `ready`) | textures | files | mipmaps | GL upload |
|---|---|---|---|---|---|
| before (row by row) | 34 s | | | | |
| after (whole files), `stk-log-5-12-tracks2.txt` | 12 s | 8.3 s | 1.0 s | 1.1 s | 4.3 s |

- xr591 after it: 6.6 s, its 39 textures 1.9 s (most of them already loaded for the menus).
- **What was left** of startrack's 12 s was mostly the textures: the GL upload is XODK compressing each level to DXT
  (stb_dxt) on the CPU, and decoding the RLE about 2 s.

### Textures compressed offline (DXT files)
- **`tools/make_dxt.py`**, run by `tools/stage_data.py` when the data is staged, writes `TEXTURE.rgb.dds` next to each
  power-of-two RGB or RGBA texture: the levels PLIB and XODK made on the console, made once on the PC:
  - the image as PLIB's SGI loader reads it (rows bottom first; the decoder matches Pillow's, flipped, on the
    textures tried);
  - PLIB's mipmaps (`ssgMakeMipMaps`: 2x2 averages rounded down, alpha their maximum, down to 1x1);
  - XODK's compression on upload (v0.1.7): stb_dxt v1.13 normal mode, DXT1 for RGB (opaque), DXT5 for RGBA, edge
    blocks repeating the last row and column (`tools/dxt_blocks.c`, built for the PC; `third_party/stb/stb_dxt.h`,
    the same file XODK builds with).
- **Result:** 444 of the 445 textures (174 DXT1, 270 DXT5; one grey texture loads as before), 51 MB more data. About
  2 s to make them all; remade when a texture or the converter changes.
- **On the console's side** PLIB's `ssgLoadTexture` (under XODK) looks for `FILENAME.dds` first, checks it (DDS
  header, DXT1 or DXT5, its levels all there, a size the GL takes) and gives the levels to `glCompressedTexImage2D` as
  they are. Without a file, or with one it does not take, the texture loads as before. The track-texture line counts
  them: `21 loaded (21 from DXT files)`.
- **Same picture:** the same algorithm and compressor, so the same blocks. Checked in xemu screenshots of startrack
  and lighthouse: no flipped or changed textures; the still parts of startrack's view differ by 1-2.5 levels of 255 on
  average from a screenshot taken before (the moving karts and HUD differ).
- **xemu:** startrack's track textures 5.6 s to under 0.1 s; startrack's load about 10 s to 4.8 s; the first race
  ready 5.1 s after boot instead of 13.4 s (the menus' and karts' textures too).
- **Console** (`console-logs/stk-log-5-12-dxt.txt`, every texture from its DXT file; the user saw no texture problems):

| | before (SGI, whole-file reads) | DXT files |
|---|---|---|
| boot to the main menu (READY) | 18.6-22.3 s | 9.8 s |
| startrack (`world created` to `ready`) | 12.2 s (34 s with row-by-row reads) | 4.5 s |
| xr591, after startrack | 6.6 s | 5.2 s |
| beach | | 2.2 s |
| lighthouse | about 1 s | 1.0 s |

- The same run's races: startrack 59.7 fps, xr591 54.6 fps (slowest second 31.2, 0.1% of frames over 33 ms: still
  the track's draws), beach 59.0, lighthouse 59.3. No music state change to stopped. Sound and music as a whole are
  to be looked at later (the user).

## Controllers and Player Config: open items from the user's console (2026-12-06, for later)
- **Controller order with three pads (fixed):** the pad in port 3 acted as player 1,
  port 1 as player 2, port 2 as player 3. All three were "Xbox Controller S", so STK's own renumbering (stick
  configs matched by name, `SDLDriver::initStickInfos`) kept the order it was given: SDL's list, in the order XODK
  found the pads on USB, not by port. XODK gives each pad its port less one as its player index
  (`SDL_GetGamepadPlayerIndex`); `stk_sdl12_NumJoysticks` (`xbox/sdl12_compat.cpp`) now numbers the pads in port
  order, without gaps (pads in ports 1 and 3 are players 1 and 2), and logs "STK: gamepad N: NAME, port P". xemu
  gives one pad only (port 1: checked). Console (2026-12-06): four pads, ports 1-4 were players 1-4 (the user
  checked in a 4-player race).
- **Saving the controls (done, to be checked on the console):** STK saved one input per action and Player Config
  set one; the Xbox map has several (A and the right trigger accelerate; stick, D-pad and keyboard steer), so under
  XODK the saved controls were not read at all and a change lasted until the game quit. Now, under XODK:
  - `writeInputNode` writes every input of an action (the first as before, the others in `also-1`...), and the config
    says `xodk-controls 1`. Only such a config's controls are read (`readInputNode` takes them all; a cleared action
    stays cleared); older configs keep the default map. STK's config version stays 7: a new one would make STK's
    version check discard the whole file (unlocks, names).
  - Player Config's new input takes the place of the one it shows (the first); the action's other inputs stay (A
    changed, the right trigger still accelerates). X still clears all of them ("not set").
  - `unsetDuplicates` removes the input from every place in the other actions (it looked at the first only: the right
    trigger given to fire went on accelerating).
  - The config is saved on leaving Player Config (STK saves when it quits; IGR or power-off lost the change).
  - xemu (one boot; its disk is not written back): Fire set to Y, Nitro then shows "L" (player 1's keyboard key, its
    other input); the same after leaving and coming back.
- **Stick drift in Player Config (done):** one dead zone per pad (`DEADZONE_JOYSTICK`, 2294 of 32767, 7%, then; 10%
  since the user asked, 2026-12-06) applies to
  every mode alike (menus, races, sensing), before the mode is looked at. Player Config takes the first input that
  passes it and comes back, so a drifting stick was taken before the button meant. Under XODK, while sensing, a stick
  or trigger counts from half way (`SENSE_AXIS_MIN`, 16384), and a return to the centre ends the sensing only for the
  axis taken. Checked in xemu with OXOS's virtual pad (`tests/virtual_gamepad.py`, the only pad xemu sees): the stick
  held at 37% took nothing, Y then gave "fire: P1 Y", the stick all the way "fire: P1 LS left". Player Config logs
  each change ("STK: Player Config: player 1 fire: P1 Y").
  - **Upstream bug fixed** (all builds): setting any action to a stick direction, when its input was not a stick, also
    set left (right when editing left) to the opposite direction: meant for left/right only. A drifting stick taken
    for fire changed left too (perhaps why the user's player 1 left/right had lost the D-pad).
- **Choosing the controller, customising, "Reset to defaults" (done, to be checked on the console):** the user's
  design (2026-12-06). Options > Player Config > Player N:
  - **"Player N: press A on your controller"** (`src/xbox/pad_choice.cpp`, new menus `MENUID_XBOX_PAD_P1..4` at the
    end of the list, so the logged menu numbers stay): the pad that presses A becomes the player's (all their pad
    inputs move to it; a player who had it gets this player's old pad), B goes back. The input driver keeps the pad of
    the last button pressed (`SDLDriver::getLastPad`), since menus report every pad as pad 0.
  - **The controls screen hears that pad only** (`SDLDriver::setMenuPad`; keyboard keys still count): another pad's
    drift or presses are not taken. Its rows:
    the name, "Controller: Port N" (A: back to the choice), the nine controls with all their pad inputs ("LS left +
    D-pad left", small font), "Reset to defaults", and the hint "A: change   Y: add   X: clear   B: back". A replaces
    the control's pad inputs with the one pressed, Y adds it (a new menu action, `GA_ADD_MAPPING`, Y and Insert), X
    clears them; keyboard keys are not shown and stay. Adding a stick direction to Left adds the opposite one to Right.
    B goes back to the list of players.
  - **Reset to defaults** gives the player's controls back as `setXboxPadDefaults` made them (kept at start,
    `m_xbox_defaults`), on the player's pad.
  - **Off under XODK:** STK's "last configuration" per device name (setting Left gave the player that device's last
    layout, one input per action; every pad is "Xbox Controller S", so setting Left wiped the triggers and the D-pad:
    the user's player 3 after "player 3 left" on 2026-12-06), and its renumbering of pads by saved stick configs
    (matched by name; pads are numbered by port).
  - xemu: one pad (screenshots): Y on Nitro then X gave "Y + X" and Sharp Turn "not set"; X on Brake "not set"; Reset
    gave the defaults. Two virtual pads: port 2's pad took player 1 ("player 1 uses the controller in port 2", player
    2 then "port 1"); port 1's pad was ignored in the controls screen (down, A, Y, B: nothing); port 2's pad set
    Accelerate to Y.
- **Controller slots, Start cancels (done, to be checked on the console):** from the user's console session
  (2026-12-06): pads 3 and 4 plugged in after start were "connected later; not used" (STK counts its joysticks
  once), so players 3 and 4 could not take them and their choice screens showed the wrong ports; and B, then A, were
  assigned while the user tried to leave a "Press a button" wait (only keyboard Escape cancelled).
  - `xbox/sdl12_compat.cpp` now always reports four joysticks, one per controller port (index = port - 1): a pad
    opens into its port's slot whenever it is connected, a pulled one frees it (`SDL_EVENT_GAMEPAD_REMOVED`, not
    handled before), and an empty port is a joystick that sends nothing. All four have the name "Xbox gamepad".
    This replaces the port-order numbering without gaps (pads in ports 1 and 3 were players 1 and 2; now 1 and 3,
    any player can take any pad in Player Config). Log: "gamepad 1: ..., port 2 (connected)", "... disconnected".
  - Start ends a "Press a button" wait without changing anything (it cannot be bound: it pauses, a fixed input). The
    row says "Press a button (Start: cancel)".
  - The choice screen and the Controller row say "(not connected)" for an empty port; Player Config then hears every
    pad (no way to get stuck).
  - xemu, virtual pads: port 2's pad plugged in at the main menu took player 1; Start in a wait changed nothing, the
    next wait took Y; pulling it out logged "port 2: disconnected"; menus went on.
- **Left and right mirror (fixed):** STK gives right the opposite stick direction when left is set to one (and the
  other way round). Under XODK that went through the replacing `setInput`, so right lost its D-pad (the user's
  console, 2026-12-06); and it also ran after Y (add). Now the other side's stick directions are replaced by the
  opposite one (`UserConfig::clearStickMotion`, then `addInput`), or it is added after Y; its D-pad and buttons stay.
  The other side is logged too. xemu, virtual pad: left set to the stick gave right "D-pad right + LS right"; after X
  on right, Y with the stick on left gave right "LS right".
- **Menus move with the D-pad only (2026-12-06, the user's request):** the left stick was a menu direction too
  (`setXboxPadDefaults`), and the user's pads' drift moved the selection. The menu map is not saved, so the defaults
  are enough. xemu, virtual pad: the stick pushed down three times then A opened the first item (menu 7), the D-pad
  three times then A Options (menu 13); in a race the stick still steered ("action left 32000").
- **Player names:** Player Config lets a name be edited, but only from a keyboard. Typing (`SDLDriver::LOWLEVEL`)
  is not MENU mode, so pads kept their own numbers there, and the menu's A and B are bound on pad 0 only (every pad
  is pad 0 in MENU mode): from any other pad (port 1 was pad 1 in the user's three-pad session) only IGR left the
  field.
  - **Fixed:** while typing, every pad is pad 0 too (`sdldrv.cpp`, under XODK), so A keeps the name and B restores
    it from any pad; the stick and D-pad no longer move the selection off the name while typing. Checked in xemu
    (pad 0 only): A starts typing ("nouser<"), down stays, B cancels, A ends, B leaves the menu. Another pad: on the
    console.
  - **Upstream bug fixed** (all builds): an empty name became `_("Player ") + m_player_index`, a pointer plus an
    int ("ayer " for player 2); now "Player N".
  - **Standard names (done):** the default was the PC's user name (`USERNAME`/`USER`/`LOGNAME`), "nouser" on the
    Xbox, for all four players. Under XODK the defaults are "Player 1" to "Player 4", and a saved "nouser" (or empty)
    name loads as the standard one. Checked in xemu: "Choose your controls, Player 3", "Player 1, choose a driver".
  - **Still to do, if wanted:** an on-screen keyboard to type a name with a pad.

## Music stopping (open)
- The user heard the music stop partway through startrack on the console (after a pause and a visit to Options).
  startrack's music is 172 s long; in xemu it loops past that and keeps playing.
- `MusicMixer::update` now logs each change of the music's state (`STK: music FILE: playing/paused/stopped`). In the
  next console run (startrack 418 s with a pause and Options, then xr591) the log shows the music playing, paused and
  playing again, and never stopped.

## The music's level
- The user found the music much louder than the sound effects on the console. Upstream plays both at full gain
  (OpenAL `AL_GAIN` 1 for the music; the effects at their own gains), so the port matched it.
- At the user's request the music now plays at half its level (-6 dB, `MUSIC_LEVEL` in `xbox/audio_mixer.cpp`); STK's
  own fades and pitch changes still apply on top. The effects are unchanged. Not a gameplay change.
- **Music volume in the Sound menu (2026-12-06, the user's design):** "Music volume < 5 >", 0 (off) to 10 (full),
  left and right on the D-pad; it replaces "Turn off music". The mixer's music level is the volume / 10 (linear
  gain; `XboxAudio::setMusicLevel`, applied to the music playing at once), 5 (0.5) by default. STK's own music
  volume, a fixed 0.7, is full under XODK, so the menu alone sets the level. That 0.7 was skipped by the cross-fade
  to a track's fast version (Caribbean, Boom boom boom, Penguin Party: the last lap 3 dB louder), which is gone too.
  At 0 the music stops and "music" is saved off; from 0 up it starts again. Saved as `music-volume` (configs
  without it: 5, or 0 if the music was off), also when the Sound menu is left (IGR).
  - **Louder by default than before:** the music was 0.7 x 0.5 = 0.35; 5 is 0.5 (+3 dB). 3.5 would be the old level.
  - xemu (`--xodk-log-audio-level`, the mix's peak a second, menu music): 5 → 0.52, 10 → 1.00 (full scale: with
    effects on top it can clip), 1 → 0.10, off → 0 and the music stopped, back to 5 → 0.55 and the music played again.

## The Sound menu's effects volume and engine level (2026-12-06, the user's design)
- **Effects volume < 10 >**, 0 (off) to 10: a multiplier (volume / 10) on every effect's own `sfx.config` gain, engines
  included (`XboxAudio::setEffectsLevel`). It replaces "Turn off sound effects": at 0 "sfx" is saved off. 10 by
  default, today's mix. Each step plays the menu sound at the new level.
- **Engine level < 5 >**, 0 to 10, a proportion of the effects volume: both engine sounds (small: Tux, Nolok, Evil Tux;
  large: Gooey, Mozilla) play at effects / 10 x engine / 10 (`XboxAudio::setEngine` marks their voices; their
  `sfx.config` gain, 0.4, is set aside). One level for both: they had the same gain. The user chose 5, a little
  louder (+2 dB) than the old 0.4. Each step plays the small engine for a second (`SFXManager::newFlatSFX`: not
  positional, at the listener).
- Both apply at once to every voice, playing or not (the mixer keeps a set of all voices), so they could go in the
  pause menu later. Saved as `effects-volume` (configs without it: 10, or 0 if "sfx" was off) and `engine-volume`,
  also when the Sound menu is left. Upstream's own `sfx-volume` (a float nothing reads) is left as it was.
- Not changed: the other effects' gains, positional roll-off, engine pitch.
- xemu peaks (music off): menu sound at effects 10 / 9 / 5: 0.39 / 0.35 / 0.20; engine preview at effects x engine
  5x5: 0.25, 5x10 and 10x5: 0.50, 10x9: 0.90; effects off: silent.

**Defaults since the user's console test (2026-12-06): music 6, effects 9, engines 9** (their own settings after
split-screen sound; engines at 0.9 x 0.9 = 0.81, twice the old 0.4). Configs without the settings get these too
(music 0 or effects 0 if "music" or "sfx" was off). The numbers above are the levels as first built.

## Split-screen sound: heard from the nearest player (2026-12-06, the user's choice)
- **Why:** the user found the engines much louder with more than one player, the reason sfx.config's engines are
  low. Upstream (`SFXManager::newSFX`) makes no sound positional with 2+ local players, since one listener cannot
  be at several karts: every kart's engine, and every crash or explosion, plays at full gain wherever it is.
- **Now (XODK):** sounds stay positional in split-screen. The mixer has a listener per player (each camera:
  `XboxAudio::setNumListeners` from `Camera`, `setPlayerListener` from `Camera::update`), and each positional
  sound is placed at its distance from the nearest player, straight ahead (no pan: one set of speakers serves every
  player), with its roll-off as before. The sounds are re-placed once a frame, after the last camera. One player:
  unchanged. Sound only; no gameplay change.
- xemu, 4 players on lighthouse on autopilot (`-N --track lighthouse --xodk-players-4 --xodk-autopilot
  --xodk-log-audio-level`, 4 karts, 234 s, music 5): before, the mix's peak was at full scale in 233 of 234 seconds;
  now median 0.60 (10%: 0.41, 90%: 1.03), 31 seconds at full scale or above (the start and bunched karts).

## Console run with the HUD and load fixes (2026-12-05, `console-logs/stk-log-5-12-tracks2.txt`)
| Race | fps | slowest second | frames over 33 ms | scene | HUD | draws a frame | free at `ready` |
|---|---|---|---|---|---|---|---|
| startrack | 59.8 | 48.8 | 0.0% | 4.8 ms | 2.5 ms (was 5.2-5.5) | 169 | 10.3 MB |
| xr591 | 54.9 | 33.5 | 0.0% | 9.1 ms | 2.4 ms | 294 | 9.1 MB |
- **xr591 is the first track below 60 fps:** 103 of its 440 seconds under 50 fps. In those the scene draws about
  600 leaves (200 translucent, 170 texture binds) and takes 20 ms. Its scene (xemu, `--xodk-dump-scene`): the track
  is one branch of 264 leaves (32,105 triangles, not merged: the track merge was removed), the karts 26-45 leaves
  each, and about 70 items of 1-3 leaves each.

## Phase 4: where xr591's draws come from (measured)
- **How:** test flags `--xodk-draw-census` (PLIB calls `ssgXodkLeafDrawn` for each leaf drawn; every 30 s of race the
  log gives the window's average draws and its busiest frame by owner and texture) and `--xodk-follow-ai` (the camera
  follows the first computer-driven kart, so a test race shows the track as a racing kart sees it). STK's own
  `--profile` mode crashes (upstream: it has no player kart but `resetAllKarts` asks one for its camera), so it is not
  used.
- **xemu, xr591, 3 laps behind a computer kart:** the average climbs from 150 draws a frame in the first 30 s to
  about 250-300; the busiest frames 628 at 16 s, 830-930 later, 1110 at 198 s.

| Busiest frame at 198 s | draws |
|---|---|
| other opaque: **skid marks** (untextured leaves of 0-16 triangles at the scene's root) | about 450 |
| other opaque: items (nitro tanks, gift boxes, bananas: 2-3 textured leaves each) | about 170 |
| other translucent: items (the nitro tanks' glass) | 41 |
| track opaque (264 leaves, not merged; 110 of them untextured) | 246 |
| kart translucent: **mriceblock's 155 translucent leaves** (the merge leaves translucent leaves alone) | 159 |
| kart opaque (after the merge) | 39 |

- **Skid marks** (`graphics/skid_marks.cpp`): each skid adds two leaves (left and right wheel) to the scene, up to
  `max-skidmarks` 100 a kart (`data/stk_config.data`), each fading over 60 s: up to 800 leaves with 4 karts. They
  pile up as the race goes on, on any track where the karts skid; xr591's bends make the computer's karts skid a lot.
- **mriceblock** is in the race when its 159 translucent draws show (its ice block).
- On the console the slow seconds of xr591 had about 600 draws, 200 of them translucent: mriceblock and the items.

## Phase 4: skid marks as two leaves a kart
- **Before:** each skid added two leaves (left and right wheel) to the scene, one draw each, kept until the kart's
  `max-skidmarks` (100) ring reused them: up to 800 draws with 4 karts late in a race.
- **Now (`graphics/skid_marks.cpp`, under XODK):** the `SkidMarkQuads` still hold each mark's vertices and alpha and
  fade exactly as upstream (0.1 steps; upstream's loop fades only the marks before the newest in the ring, kept), but
  they are not in the scene. Each kart has two `SkidMarksLeaf`s: the finished marks, oldest first, in a vertex
  buffer (rebuilt when a mark finishes or is replaced, and for fades at most twice a second, so a fade step shows up
  to 0.5 s late), and the marks being laid, drawn from their array and rebuilt each frame while the kart skids.
  Triangles of the quads' winding, each vertex the mark's colour, the normal up, the same state: the same picture.
- **Tried first:** the finished marks in a display list. Making it took about 65 ms in xemu (11,000-14,000 vertices a
  kart), 5-6 times a second as marks faded: logic went from 4.9 to 14.5 ms a frame. A vertex buffer is filled with a
  copy (`glBufferData`).
- **A bug found on the way:** a leaf's `recalcBSphere` must clear `bsphere_is_invalid` and dirty its parents as
  `ssgVtxTable::recalcBSphere` does; without it the leaves were culled and no marks showed (screenshots against the
  old code, xr591).
- **xemu, xr591, 3 laps behind a computer kart (`--xodk-follow-ai --xodk-draw-census`):**

| | before | after |
|---|---|---|
| average draws a frame (30 s windows) | 150, rising to 250-295 | 116-149, flat |
| busiest frame of a window | 470-1110, rising | 324-433 |
| scene a frame (average) | 9.9 ms | 7.1 ms |
| logic a frame (average) | 4.9 ms | 5.0 ms |

- Marks checked in screenshots: they show as before (dark, fading). Console: not measured yet.

## Phase 4: translucent kart leaves merged in order
- **Found:** the kart merge kept every translucent leaf as it was: mriceblock 155 (its ice block), gnu 197. Each is
  a draw when that kart is in view (159 of xr591's busiest frames' translucent draws). The merge's log line now says
  why leaves were kept (`kept: N translucent, M other`).
- **Change (`xbox/merge_draws.cpp`):** PLIB draws translucent leaves after the rest in the scene's order, without
  sorting, so only runs of consecutive translucent siblings with the same state, callbacks and face culling are
  joined, their triangles in the same order, and each merged leaf takes its run's first leaf's place
  (`replaceKid`). The drawing order is the same as before. Opaque siblings in between do not break a run (they are
  drawn in the other pass); anything else does. A run longer than 30,000 vertices becomes several leaves, each at
  its own first leaf's place.
- **Result:** gnu 235 leaves into 2 (was 38 into 1 plus 197 kept), mriceblock 1,068 into 12 (was 913 into 10 plus
  155 kept). No kart keeps a translucent leaf now.
- **Same picture (xemu screenshots, the player's kart standing at the start, merged against `--xodk-no-merge`):**
  mriceblock identical to the pixel; gnu the same to the eye (the difference covers the road behind it too: gnu
  floats and settles slightly differently each run).

## Phase 4: the track merge, done carefully
- **Measured first (`--xodk-track-census`, test builds):** xr591's model is 264 leaves; 262 opaque ones could join, in
  about 71 states. 122 of them are untextured (a colour each, no texture coordinates), which the first track merge
  (removed earlier, see "Phase 4: merging draws") refused. Every leaf has exactly one colour. tuxtollway: 527 leaves,
  196 translucent, 21 moving physics objects.
- **What went wrong with the first track merge, and the fixes:**
  - *Memory.* Its merged copies were made while the originals' display lists already sat in the GPU heap, and the
    large new arrays could not reuse malloc's small freed holes: malloc's area grew and kept the space. Now the track's
    display lists are made after the merge (`loadTrackModel` keeps the models and makes their lists last), and each
    merged leaf is a display list compiled from one scratch array reused for every piece, so nothing merged stays in
    main memory and malloc does not grow. Merged pieces also keep a leaf's one colour as one colour, not 16 bytes a
    vertex.
  - *Drawing order.* With `GL_LESS`, of two coplanar surfaces the first drawn shows (the start lines on the road).
    Appending merged pieces at the end put the road over lighthouse's, mines' and beach's start lines. Now a merged
    piece is drawn where its first leaf was, in that leaf's parent's space, and a leaf joins a piece only if nothing
    drawn between the piece's place and its own overlaps it (boxes, 5 cm margin); otherwise it starts a new piece.
    Leaves join within cells of 100 m (by their centre) and pieces of about 1,000 triangles, so view culling works.
  - *An XODK or xemu problem found on the way (open):* merged pieces drawn from buffer objects
    (`glVertexPointer` into a `GL_ARRAY_BUFFER`, interleaved position, normal, texture coordinates, stride 32,
    `glDrawRangeElements`) did not show for some pieces in xemu (olivermath's backpack); the same data from client
    arrays did. With an element array buffer for the indices as well, things drawn after them went missing too. Not yet
    narrowed down to a small test; display lists are used instead.
- **Checked:** screenshots of every track's start, merged against three unmerged runs (two unmerged runs differ too:
  the computer karts are random, boxes get taken). All 21 tracks the same; differences are the camera's sway and skid
  marks.
- **xemu, joined (track loaded, race start):** xr591 155 leaves into 57; tuxtollway 243 into 65; olivermath 224 into
  70; lighthouse 8 into 3; startrack none (its 19 leaves do not pair).
- **Memory, the track's own cost (free at "world created" minus at "track loaded", so the random karts cancel):**
  xr591 10.6 MB with and without; tuxtollway 20.7 against 21.7 MB. lighthouse then startrack (the console's earlier
  out-of-memory case): startrack's load costs 13.9 MB with and 14.0 MB without, counting the GPU heap's spare space;
  8.6 MB free in the race.
- **xemu, xr591, 3 laps behind a computer kart:** the track's draws in the busiest frames 129-157 (were 191-245);
  busiest frames 307-335 (were 324-433); scene 6.7 ms a frame (was 7.1). Console: not measured yet.
- `--xodk-no-track-merge` (test builds) turns only this off; `--xodk-no-merge` turns off both merges.
- **Also fixed:** PLIB's `getColour` reads before the array when a leaf has no colours; the kart merge now gives such
  leaves white, as they draw.

## The HUD: start/finish line on the map, penalty message lower (user's requests)
- The minimap shows the start/finish line: a yellow bar 3 pixels thick across the track where a lap is counted (the
  driveline's first point, where the distance along the track wraps to 0), half the track's width longer on each side.
  Drawn as a filled strip: `glLineWidth(3)` lines came out 1-2 pixels wide in xemu. Part of the map's display list.
- "Penalty time!!" (STK's early-start penalty) is drawn at y 100 instead of 200, below "Ready!" and "Go!"; its right
  end touches the speedometer's top left corner.

## xemu versions draw 3D differently (2026-12-05)
- xemu 0.8.136 (the AppImage the workspace used until now) draws the karts' tyres grey; 0.8.139 (Debian package, the
  app menu's) draws them black, as STK's models are. Same ISO and BIOS; 2D (menus, HUD) identical to the pixel. The
  workspace now uses 0.8.139 (`~/.local/bin/xemu` links to `/usr/bin/xemu`). Screenshots in these notes from before
  this date were taken with 0.8.136; each comparison used one version throughout.

## 720p on 128 MB consoles (2026-12-05)
720p is offered only on consoles with 128 MB (upgraded ones; debug kits). The user asked for it that way after the
tests below.

- **On a console (the user, 2026-12-28):** beta.3 (`261212.002`) on OXOS 0.6.11, on the user's 1.4 console upgraded to
  128 MB, with a Focus video chip: Old Mine at 720p "ran smoothly, no issues". The first run on a real 128 MB console,
  and the first with the Focus chip. README: requirements.

- **Why not on 64 MB.** At 720p in 32-bit colour the screen (three colour buffers, 24-bit depth with stencil) takes
  7.3 MB more than at 640x480. On 64 MB tuxtollway ran out of memory: 0 MB free after loading, then `std::bad_alloc` in
  the race (it has about 4 MB to spare at 640x480). 16-bit colour (+4.1 MB) and 16-bit colour with double buffering
  (+2.3 MB) still left it short (0.8 and 1.6 MB after loading, then out of memory); 16-bit depth would have cost the
  menus' stencil. lighthouse fitted every way.
- **On 128 MB** tuxtollway at 720p, 32-bit: 60.5 MB free after loading, the race ran through (xemu, about 57 fps,
  which says nothing about the console: the GPU fills 2.25 times the pixels).
- **The XBE's 64 MB flag.** XODK's cxbe set the header's "limit to 64 MB" init flag (bit 4 at 0x124) on every XBE
  up to v0.1.9; with it, the kernel keeps the title to 64 MB on a 128 MB console (OXOS's title loader checks it, as
  the stock kernel does). A script cleared it after each build until XODK v0.1.10 added the option, which the Makefile
  now sets (`XODK_MEMORY_128MB := yes`; GPU memory stays in the first 64 MB). A 64 MB console is not affected.
- **Which sizes the game offers** (`xbox/sdl12_compat.cpp`, `SDL_ListModes`): 640x480 always; 1280x720 when the console
  has more than 64 MB (`xodk::runtime::memory::GetTotalMemoryBytes`) and its video settings and AV pack allow 720p (XODK
  lists the modes they allow); 720x480 when they allow it, on 64 MB too since 2026-12-06 (720x480 on 64 MB below). 1080i is left out. A saved size the console does not offer (the
  disk moved to a 64 MB console, 720p turned off in the dashboard) falls back to 640x480 at start (`sdldrv.cpp`, log
  line `STK: 1280x720 is not offered on this console: 640x480`). The default is 720p where it is offered, else 640x480
  (720p by default, below).
- **Changing the size restarts the game.** XODK cannot change the video mode while the GPU shows frames (it would need
  the context destroyed, and every texture and model loaded again). On the Xbox, Apply saves the size and starts the
  game again from its own image (`XboxPlatform::restart`, `xodk::title::LaunchTitle`); upstream's 5-second confirm
  screen is not used. Upstream's way, tried first: the GL buffers became 1280x720 while the TV mode stayed 640x480
  (the top-left of the picture shown), and its texture reload (taken because XODK defines `WIN32`) crashed in
  `ItemManager::removeTextures`; that reload is now skipped under XODK.
- **Upstream's crash guard.** Before a size change upstream saves the config marked "crashed" and clears the mark only
  when the game quits; a console is usually switched off, so the next start took the size for one that crashed,
  went back to the old one and blacklisted it. The restart saves the config without the mark; after a real crash the
  window stays full screen on the Xbox (upstream switched to window mode).
- **The Display menu** has no "Window mode" button on the Xbox (its place is kept).
- **HUD at 720p.** It is laid out on a screen 480 high (853x480) and stretched over the real one
  (`RaceGUI::drawStatusText`), so the map, speedometer and icons take the share of the screen they take at 640x480 (in
  pixels they came out at two thirds). Text scales by the smaller of width/800 and height/600 (`Font`): the same as
  upstream at 640x480, and by the height at 16:9, so menus and HUD text keep their size against the screen's height.

## Widescreen and 720x480 (2026-12-05)
The user asked for 720x480 and for anamorphic 16:9 (the dashboard's widescreen setting). Tested in xemu only.

- **The picture's shape** (`XboxPlatform::screenAspect`): 16:9 at 720p, and at 640x480 and 720x480 when the dashboard's
  widescreen setting is on (XODK's `XODK.display.widescreen`); 4:3 otherwise, the letterbox setting included. A
  pixel's shape on the TV (`pixelAspect`) is that over the mode's width/height: 4/3 at 640x480 widescreen, 32/27 at
  720x480 widescreen, 8/9 at 720x480 4:3. Log line: `STK: screen 640x480 shown at 16:9`.
- **The race camera** (`camera.cpp`, `setCameraFOV`): upstream's view is fixed (PLIB's frustum ignores the screen;
  75 by 56.25 degrees for one player), so at 720p the 4:3 view was stretched over 16:9 (a flaw of the 720p work above,
  found here). The vertical view stays and the horizontal one widens by the screen's shape over 4:3 (more is seen at
  the sides); at 4:3 the view is upstream's to the pixel. Split screen the same way. The kart previews (kart
  selection, Grand Prix ending) take the pixel's shape into their field of view.
- **The HUD** is laid out on a screen 480 high with the picture's shape (853x480 at 16:9, 640x480 at 4:3) and
  stretched over the real one, so it keeps its shape on the TV in every mode.
- **The menus** (`WidgetManager::update`): the projection is widened or narrowed by the pixel's shape, so boxes and
  text keep their shape: squeezed towards the middle at anamorphic 16:9, a little wider at 720x480 4:3 (its widest
  boxes still fit).
- **The menu backgrounds and the loading picture stretch** over the screen at every size (the user's choice: cropping
  cut the title picture's logo, and bars at the sides were not wanted).
- **720x480 memory.** It takes 0.9 MB more than 640x480 (XODK's table). tuxtollway at 720x480 on 64 MB (three races,
  test builds with memory equal to a release build's, below): 4.0-5.4 MB free after loading, lowest 1.5, 2.0 and
  0.5 MB during the race, no failures. At 640x480 the same track went down to 1.7 MB. Too close to offer on 64 MB, so
  720x480 is offered on 128 MB consoles only. (Earlier runs that ran out of memory at 720x480 were 2.1 MB short; next
  point.) **Now offered on 64 MB too (next section).**
- **Test builds were 2.1 MB short (fixed).** `xbox/alloc_trace.cpp` (the allocation tracer) is built into every build
  with `STK_ARGS`, and its 2 MB table was static, so it took memory whether tracing was on or not; and only `main.cpp`
  waited for the regenerated `stk_args.h`, so under `make -j` the tracer compiled against the previous build's header
  and some test builds had the table and others not (`STK: BOOT` 54.0 or 56.1 MB on 64 MB). It looked like a console
  setting at first: it is not (fresh boots with every AV pack and video setting gave the same figure). Now the table
  is allocated only when tracing is turned on, and the tracer waits for the header too; test builds are within 72 KB
  of a release build. Release builds (no `STK_ARGS`) never had the table. Memory figures from test builds before
  2026-12-06 may be 2.1 MB low; comparisons made within one build (the track costs) are not affected.
- xemu shows an anamorphic picture squeezed in its 4:3 window; screenshots were stretched to 16:9 to judge them.

## 720x480 on 64 MB (2026-12-06, the user's request)
- **Why now:** since the 720x480 test above, the race memory work freed the menu pictures during races and made opaque
  textures DXT1; the user's console runs at 640x480 went no lower than 9.2 MB free (4 karts on tuxtollway). 720x480
  costs about 1 MB, so it is offered on every console whose video settings and AV pack allow it
  (`stk_sdl12_ListModes` in `xbox/sdl12_compat.cpp`). 720p stays 128 MB only (7.3 MB more). The default stays 640x480.
- xemu, 64 MB, tuxtollway on autopilot, 300 s each, 720x480 against 640x480 (`-s WxH` in `STK_ARGS`):
  | Race | 720x480 lowest free | 640x480 lowest free |
  |---|---|---|
  | 4 players (nolok puffy gooey tux) | 11.8 MB | 13.0 MB |
  | 1 player, heaviest AI karts (`--xodk-heavy-karts`: hexley2 elephpant wilber2) | 7.5 MB | 6.5 MB |
  The single-player pair differ by the race itself (the AI's items and the skid marks), not the size: one run each.
  No failures or GL 0x505. xemu's frame rate says nothing of the NV2A's fill rate (12.5% more pixels): the console
  decides that.
- **The user's console (64 MB, 720x480 at 16:9, `console-logs/stk-log-6-12-720x480.txt`):** no failures or GL errors.
  | Race | fps avg / 10% / lowest | lowest free |
  |---|---|---|
  | tuxtollway, 1 player (eviltux tux nolok mriceblock), finished | 58.5 / 54.1 / - | 10.4 MB |
  | tuxtollway, 4 players, the four largest karts (puffy elephpant wilber2 hexley2), 335 s | 34.1 / 29.0 / 25.3 | 5.9 MB |
  At 640x480 earlier: tuxtollway 1 player 58.6 fps and 9.2 MB (`stk-log-6-12-sound.txt`, other karts); 4 players
  32-41 fps (lighter karts, before the sound changes). So 720x480 costs no clear frame rate on tuxtollway; the 4
  largest karts in 4-player split-screen are the lowest memory seen at 720x480, 5.9 MB.

## Smoke and nitro as point sprites (2026-12-06, the user's request)
- **What:** XODK v0.1.10 has point sprites (ARB_point_sprite, ARB_point_parameters; its `gl_particles` sample).
  STK's `ParticleSystem` (both the skid smoke and the nitro) drew each particle as a camera-facing quad: four
  corners worked out on the CPU each frame, GL_QUADS. Under XODK each particle is now one point
  (`ParticleSystem::draw_geometry`): one GL_POINTS draw from the positions and colours, the particle texture run
  across each point by `GL_COORD_REPLACE` on unit 0, the same blending, lighting and no depth writes as before.
- **Size:** a quad was `m_size` x the particle's size wide in the world; a point is that width x the focal length /
  its distance, in pixels (`GL_POINT_DISTANCE_ATTENUATION` with c alone; the focal length from the view's
  projection and viewport, so 720x480, 720p and split-screen views keep it). One size a draw: the live particles'
  average (a particle shrinks 8% (smoke) to 16% (nitro) over its life). The NV2A draws points up to 63 pixels, so
  particles nearer than that stay 63: the nitro just behind the player's kart is a little narrower than its quads.
- **Memory:** the arrays hold one vertex a particle, not four: about 29 KB less a particle system, 2 a kart (about
  230 KB with 4 karts).
- **Test option** `--xodk-particles-on` (test builds): every kart makes smoke and nitro all the time, for pictures.
  Looks only.
- xemu, lighthouse on autopilot with the option, quads against sprites: the same blue nitro flames and white smoke
  puffs at about the same size; the nearest nitro a little narrower. GPU work: the console decides (the NV2A, not
  xemu).
- **The user's console (64 MB, 640x480, `console-logs/stk-log-6-12-particles.txt`):** "the smoke looks good. the
  puffs in the distance are better than before. Nitro seems just like before." tuxtollway, 1 player (tux gooey
  wilber2 hexley2), finished: 58.6 fps (10%: 53.8), scene 6.6 ms, lowest free 7.5 MB, no errors. The frame rate is as
  before on this track (58.5-58.7): the particles were never a large part of the frame.

## Nitro and smoke effects: Classic or Modern (2026-12-06, the user's request)
- **Display Settings** has "Nitro effect  < Classic >" (left, right or A switch it; saved as `nitro-style`, also
  when the menu is left). Classic is upstream's nitro (on point sprites, above). Modern
  (`graphics/nitro.cpp`, `modernCreate`/`modernUpdate`):
  - **a jet from the back:** particles start half a kart length behind the kart's centre, 0.25 up, at the kart's
    velocity less 6 m/s straight back with a little spread, so they trail about 3 m behind (Classic: from the
    centre, at -0.2 x the kart's velocity plus 2 m/s in a random direction: a cloud);
  - **glow:** drawn adding light (`GL_SRC_ALPHA, GL_ONE`, `ParticleSystem::setAdditive`), so overlaps brighten
    and no sorting is needed;
  - **colour over life:** white, cyan, blue, violet, fading; 0.36-0.54 s; the flame widens as it goes.
  Same texture, same emission rate (5 x speed a second), same 200 particles at most. Looks only: the boost is
  unchanged. The setting is read as particles are made, so switching mid-race (pause menu, Options) shows at once.
  - **Toned down** after the user's console test ("a little too bright with a bit too much white"): pale cyan at
    birth (0.6, 0.95, 1) instead of white, and 0.65 opaque at most instead of 0.9.
- **Smoke effect  < Classic >**, the row under it (saved as `smoke-style`). Modern skid smoke (`graphics/smoke.cpp`)
  was first puffs that rose, grew and faded in and out; the user found it "much the same as the sprite based smoke"
  and asked for it "less puffy and more like it is smouldering off the kart". Now a thin wisp:
  - **a plain soft dot** (32x32 RGBA, alpha (1 - r^2)^2, made once with GL the first time, 4 KB, kept) in place of
    `smoke.rgb`'s lumpy cloud (`ParticleSystem::setTextureOverride`: bound for the draw, PLIB's texture put back);
  - **three times as many particles, small and faint:** 0.25-0.4 to start, growing 0.8 a second, 0.3 opaque at most
    (in over the first 10%, then out), grey 0.75 lightening to 0.95, 0.72-1.08 s;
  - **left in a streak:** a seventh of the kart's velocity, a little spread, 0.2-0.5 m/s up and rising slowly;
  - **0.2 m above the tyre's contact point:** a point sprite is drawn at its centre's depth, so one on the road lost
    its lower half to the road nearer the camera (flat-bottomed sprites stacked like steps in xemu; upstream's puffs
    are cut the same way but rise faster).
  Drawn over what is behind it as before (smoke does not glow). At most 200 particles a kart as before; with three
  times the emission there are more on screen while skidding: watch the fill rate in split-screen.
  - **Thinner, and fading with distance** (the user: "too thick, particularly when seeing the cars in the distance
    emanating a lot of smoke"): 1.5x upstream's emission instead of 3x, 0.2 opaque at most instead of 0.3, and
    faded out between 10 m and 40 m from the camera (`ParticleSystem::setDistanceFade`: each particle's depth from
    the view's modelview matrix, per view, so split-screen fades each view on its own; past 40 m a particle is not
    drawn at all). A far kart's trail packs many particles into few pixels, where they piled up into a blob.
- **The user's console runs (64 MB, 720x480, both effects Modern by their settings; `console-logs/stk-log-6-12-effects*.txt`,
  the earlier file with the thicker smoke):** six single-player races (tuxtollway x5, xr591), the smoke switched
  between Classic and Modern between races: 58.8-59.8 fps average (10%: 54.8-59.9), scene 4.9-7.0 ms, lowest free
  6.4 MB, no errors. No frame rate difference between the styles shows in one player; split-screen not run yet.
- **Modern is the default for both since the console test (2026-12-06, the user's choice).** Configs without the
  settings get Modern; a saved Classic stays.
- Test options `--xodk-nitro-modern` and `--xodk-smoke-modern` (test builds): Modern as if set in the menu.
- xemu (lighthouse, `--xodk-particles-on`): Modern is a bright cyan-white jet behind the kart; Classic a looser blue
  cloud. The menu row fits under "Next background".

## UI changes (2026-12-06, the user's list)
1. **A loading bar in the "Loading race..." box** (`gui/start_race_feedback.cpp`, `drawLoading`): the race loads in
   one call (`race_manager->startNew`), so the screen is redrawn from inside it by `XboxLoading::beginWith` (the
   start-up loading screen's module, now with a caller-drawn mode): the menu background, the box, a light blue bar
   inside it, then the text over the bar. The bar moves by the race's load stages (`logStage` in
   `xbox/xbox_platform.cpp`, weighted by tuxtollway's console times: models 3-62%, physics mesh 62-92%, the rest of
   the track and the karts to 100%) and, through the track's models, by how far PLIB's AC loader has read each file
   (`ssgXodkLoadProgress`, new in `third_party/plib`; a later, smaller file's lower figure is ignored). At most a
   picture every 150 ms. The menu background now stays loaded while the race loads (`XboxMenuPictures::freeAll(true)`;
   a DXT1 picture of a few hundred KB) and is freed when the race is ready, after the bar's last picture. `-N` quick
   starts (test builds) skip this menu and show no bar. xemu: 30, 53, 61, 96% in shots 0.6 s apart.
2. **The finish message** in capitals ("YOU WON" / "YOU FINISHED", "THE RACE!") for 6 s instead of 2 s
   (`PlayerKart::raceFinished`).
3. **Screen size in Display Settings:** "Resolution  < 720x480 >" (left, right or A: the next size the console
   offers, round to the first; "(now)" on the size in use) and "Apply" ("Apply 720x480" when another is picked),
   instead of upstream's Current / Increase / Decrease / Apply. Applying works as before (saved, the game restarts).
4. **The counters beside the player icons** (the time behind the leader): upstream's size (two thirds was too
   small, the user), shorter text instead: no minutes until there are any, and no leading zero on the seconds
   below 10 ("+0:02:7" is "+2:7", "+0:00:6" is "+0:6", "+1:02:7" stays), so they grow outwards only as the numbers
   do (`LinearWorld::getKartsDisplayInfo`).
5. **The music credits at the race's start:** 28 instead of 25, white with a black outline (the text drawn in black
   a pixel off each way first), 6 pixels off the screen's bottom (`RaceGUI::drawMusicDescription`).
7. **Minimap kart markers** (`RaceGUI::drawMap`): circles instead of 3 and 5 pixel squares (the user: too small,
   the player's hard to find, dark ones lost on the map's black edges). Each kart is a disc of radius 3.5 px in its
   colour inside a dark outline (4.5 px); players' are 4.5 px with the outline and a white ring (7 px), drawn after
   the AI's so they are on top. 16-segment triangle fans, at most 8 karts x 3 fans a frame. `Track::mapPoint`
   (new) gives a kart's place on the map.
8. **Minimap edges:** the driveline's "joint" points (`GL_POINTS`, size 2, smoothed) are not drawn on XODK. The NV2A has
   no round points (XODK draws `GL_POINT_SMOOTH` as squares and says so on the debug output), and with up to 800
   points a side the squares made thick, blocky, "railway track" edges for the race's first ~4 s (xemu, Racetrack);
   after that the points stopped being drawn (point state left by other drawing, not tracked down) and the
   smoothed lines showed alone, so the map changed look as the race began (the user). Lines alone: smooth from
   the start.
6. **Track selection:** the pictures 10% from the top instead of 20%, and the credits ("Designed by ...") just
   under them instead of on the screen's bottom edge, where longer ones were cut off. Three centred rows of text
   size 20, centred on the pictures and as wide as the space up to the track list (`setCredits` in
   `gui/track_sel.cpp`): the text split at its own line breaks (some .track files write them as the two characters
   `\n`, now honoured), a credit too wide for one row split in two after its comma, or else into two lines of
   about equal width, and longer ones wrapped at words.

## Skid marks ran a long race out of memory (fixed, 2026-12-06)
The user's xemu session (64 MB, 640x480 widescreen): a 3-lap race on tuxtollway ended in `std::bad_alloc` after about
4.5 minutes. Free memory was 3.9 MB at the start and fell in steps to 0.5 MB. The test races before were 1 lap.

- **Found with** a new log line every 10 s (`STK: memory: free ..., GPU heap ... used, malloc ... in use ...; skid
  marks ... MB`, `xbox/xbox_platform.cpp`) and the test flag `--xodk-no-skid-marks` (no skid marks, to measure them).
- **The cause:** the Phase 4 skid marks (above) kept each kart's finished marks twice: a CPU copy at 28 bytes a vertex
  (three vertices for each point of a mark's strip, the colour in floats; the vector's spare capacity on top) and the
  GPU buffer, refilled at a new size at each rebuild. By the end of the race they held 2.5 MB.
- **Now:** the finished marks are built in one scratch array all karts share and kept only in the GPU buffer, 16 bytes
  a vertex (the colour in bytes); the buffer keeps its size, doubled when the marks outgrow it, and is refilled with
  `glBufferData(size, NULL)` then `glBufferSubData`, so XODK reuses its memory or replaces it with a block of the same
  size, without waiting for the GPU.
- **3 laps of tuxtollway, 4 karts, 64 MB (xemu):**

| | free at the start | lowest free | the skid marks' own memory at the end |
|---|---|---|---|
| Phase 4 skid marks | 3.9 MB | 0.5 MB | 2.5 MB |
| the fix, 100 marks a kart | 3.9 MB | 1.9 MB | 1.2 MB |
| the fix, 50 marks a kart (now) | 5.2 MB | 3.5 MB | 0.6 MB |
| no skid marks (test flag) | 3.3 MB | 2.8 MB | 0 |

  (Free memory at the start differs with the computer karts, which are random.)
- **At most 50 marks a kart** (`stk_config.cpp`, under XODK; upstream's `max-skidmarks` is 100), the user's choice:
  the rest of what the marks take is upstream's own storage, each mark its own scene object with four PLIB arrays
  growing while the kart skids. Older marks vanish sooner; gameplay is the same. malloc grew 1.1 MB over the race
  (1.6 MB with 100).
- Marks checked in screenshots on xr591 behind a computer kart: dark, see-through, as before.

## Kart and track lists stay centred (2026-12-06)
The user's choice (`gui/char_sel.cpp`, `gui/track_sel.cpp`, `handle`, under XODK): left and right do nothing on these
screens, and up/down bring the selection back to the list's centre entry if it was elsewhere. Upstream already scrolled
the list under a centred selection, but left/right moved the selection off the list (to the kart pictures or the
^ / v buttons), where it then stayed while the list scrolled. Checked in xemu screenshots (left, right, up, down on
both screens: the centre entry stays selected and its kart or track is shown).

## Larger names on the kart and track selection screens (2026-12-06)
The user's choice, for reading on a TV (`gui/char_sel.cpp`, `gui/track_sel.cpp`, under XODK): kart names at 27 (1.5
times upstream's small font, 18), track names at 22 (about 1.25 times). The longest, "mr. iceblock" and "Around the
Lighthouse", fit their buttons (xemu screenshots, 640x480).

## Menu text names the Xbox buttons (2026-12-06)
At the user's request, under XODK: "Press <ESC> to go back" is "Press B to go back" on every menu
(`STK_PRESS_TO_GO_BACK`, `gui/widget_manager.hpp`); "Press <ESC> to Cancel" is "Press B to cancel"; a control being
rebound shows "Press a button"; help page one says "button bindings", "the nitro button (Y)" and "the 'sharp turn'
button (White)", the default map's buttons. These new strings have no translations (the Xbox build is English).
- **Player Config** lists the controller's own names, short, after the controller's number
  (`UserConfig::getInputAsString`, under XODK): "P1 A", "P2 White", "P1 D-pad left", "P1 LS right", "P1 RT",
  "P1 RS click"... instead of "joy 0 btn 0" or "joy 0 axis 0 +". "Pad 2: Left stick right" was too wide for its
  button; the short form was the user's choice. Keyboard keys keep their names.

## Anisotropic filtering on the track (2026-12-06)
The user saw the centre lines on tuxtollway go fuzzy in the distance. Upstream asks only for trilinear filtering
(PLIB's `setDefaultGlParams`: `GL_LINEAR_MIPMAP_LINEAR`), so a line seen at a grazing angle comes from a small mip
level and blurs into the road: the PC version does the same. The port had not changed it.

- **Now:** the track's textures load with 4x anisotropic filtering (`GL_TEXTURE_MAX_ANISOTROPY_EXT`, which XODK sets on
  the NV2A): PLIB's `ssgXodkAnisotropy`, set by `World::loadTrack` around `loadTrackModel` (under XODK; karts, menus
  and items keep trilinear). No memory cost.
- **Test options:** `--xodk-anisotropy-off`, `-2`, `-8`; `--xodk-no-dxt` loads the track's textures as PLIB did,
  uncompressed (PLIB's `ssgXodkUncompressed`; it needs a 128 MB console).
- **xemu, tuxtollway start line (screenshots, 128 MB):** off: the second centre line is already a grey smear; 4x and
  8x: the second and third stay crisp, and the marks beyond show; 8x is barely different from 4x. Off without DXT is as
  blurry as with it: DXT is not the cause.
- **Cost:** more texture reads on the GPU (`PERFORMANCE.md`). The console frame is CPU-bound on this track (scene
  8.3 ms, swap 2.9 ms, 60 fps before the change), so it may not show. **Console: not measured yet.**

## XODK v0.1.10 (2026-12-06)
The port moved from XODK v0.1.7 to v0.1.10 (`sdk/current`; v0.1.7 is kept beside it). What it changed here:
- `XODK_MEMORY_128MB := yes` in the Makefile replaces `tools/xbe_allow_128mb.py` (removed); the XBE's init flags are
  0x1 (no 64 MB limit).
- Nothing else in the port changed. Point sprites for particles (`GL_ARB_point_sprite`) are new and not used yet: a
  candidate for the CPU-bound seconds with many translucent draws (smoke, nitro).
- **Checked in xemu:** a clean build; the loading stages' memory is the same as v0.1.7 to the tenth of a MB; 3 laps of
  tuxtollway on 64 MB (4.4 MB free at the start, 3.7 MB lowest, 58 fps); 128 MB: 120 MB free at boot, a 720p race on
  tuxtollway with 59.7 MB free at the start; menus, selection screens and a race in screenshots. A race whose karts
  included hexley2, elephpant and wilber2 (the three 1024x1024 skins) started with 2.0 MB free and ran out of memory:
  the open tuxtollway memory problem, as on v0.1.7. **Console: not run yet.**

## The skid marks wrote to freed memory (fixed, 2026-12-06)
The user's console (XODK v0.1.10 build, 64 MB) stopped on OXOS's panic screen after a race.
- **Read with gdb over `oxos_gdb` while the console sat on the panic screen** (no reboot): access violation
  (`0xc0000005`) reading 0x0f68cd0a in dlmalloc's `free` (consolidating backward, `unlink_chunk`), called from
  `~World` freeing `m_kart`'s storage, from `RaceResultsGUI::update` leaving the results. The chunk before the vector's
  had been overwritten: 0x7149f2ca three times and 0xf149f2ca three times, +1e30f and -1e30f, which
  `SkidMarksLeaf::clear()` writes into `m_min` / `m_max` (the last members of the object, just before the next chunk).
- **Cause (the Phase 4 skid marks, not upstream):** the two `SkidMarksLeaf`s were held only by the scene. The race's
  end empties the scene (`RaceManager::exit_race`: `scene->clear()`, then `delete world`), which deleted them; then each
  kart's `~SkidMarks` called `reset()`, which cleared and committed the deleted leaves (writing into freed memory and
  calling `glBufferData` with a freed buffer name). It happened at every race end; it crashed only when the freed
  chunk was merged afterwards.
- **Now:** `SkidMarks` holds its own reference to both leaves (`ref()`, then `ssgDeRefDelete` in `~SkidMarks` after
  `scene->remove`, which does nothing when the scene has already let go).
- **xemu:** two races (`--xodk-autopilot --xodk-finish-early`) through results, main menu and race again: no crash.
  A use-after-free does not crash every time, so this shows the path works, not that the bug is gone; the memory read
  on the console shows the cause. **Console: to play.**

## The menu pictures (2026-12-06)
STK loads its two title screens and two menu backgrounds (`stk_config.data`; 1024x1024, 1.3 MB each as DXT5) with the
shared materials at start and keeps all four: 5.3 MB of the 9.2 MB the shared materials take on the GPU heap.
- **Now (`xbox/menu_pictures.cpp`, under XODK):** the pair the Display menu has not picked is freed at start
  (`MainLoop::loadBackgroundImages`); the picked pair is freed when a race loads (`World::init`, before the kart
  textures and the track) and loaded again when the menus draw (`MainLoop::run`, then the handles are read again).
  "Next background" loads the other pair and frees the first.
- **Saves** 2.7 MB at all times and 5.3 MB during a race (1.3 MB and 2.7 MB since they are DXT1, below). No change on
  screen. A quick start (`-N`) sets up the race before the main loop runs: `loadBackgroundImages` loads nothing while
  a race is on (it had loaded the pair back at the start of such a race).
- **tuxtollway with the three 1024x1024 skins** (`--xodk-heavy-karts`, a new test option: the computer karts are
  hexley2, elephpant and wilber2), 3 laps, 64 MB, xemu: 6.9 MB free at the start (2.0 MB before, and out of memory),
  4.9 MB lowest, 58 fps.
- **xemu:** two races through the menus (`--xodk-autopilot --xodk-finish-early`): the title screen and backgrounds show
  before, between and after the races; the log: `menu pictures: 2 freed for the race: 2.7 MB`, then `2 loaded` back
  in the menus; "Next background" shows the second title screen (`2 loaded, 2 freed`).

## Opaque RGBA textures as DXT1 (2026-12-06)
167 of the 270 RGBA textures (24 MB as DXT5) have alpha 255 everywhere: the two title screens and two menu
backgrounds, elephpant's and one of wilber2's 1024x1024 skins, islandtrack's sky, startrack's planets, most of the old
mine's walls...
- **Now:** `tools/make_dxt.py` writes such an image as DXT1, as if it were RGB (stb_dxt's colour blocks are the same in
  DXT1 and DXT5, so the colour does not change): half the size. All DXT files: 37.7 MB (about 50 MB before); 341 DXT1,
  103 DXT5.
- **What else changes:** PLIB reports such a texture without alpha (`info.alpha` from the DXT file), and its AC loader
  makes a leaf translucent when its texture has alpha (`ssgLoadAC.cxx`, line 243). Leaves whose texture has no
  materials.dat entry therefore draw with the opaque leaves now (depth written, not sorted, no blending); with alpha 1
  everywhere the blend gave the same pixels.
- **tuxtollway, `--xodk-heavy-karts`, 3 laps, 64 MB, xemu:** 10.4 MB free at the start (6.9 MB before this change),
  8.4 MB lowest, 58 fps; translucent draws a frame about the same (87 against 90 at the same moment).
- **Checked:** xemu screenshots before and after on mines, islandtrack, startrack, skyline and tuxtollway with
  elephpant, wilber2 and hexley2 in the race: the same pictures; the menus' title screen and background the same.
- **Console (2026-12-06):** five races (tuxtollway three times, startrack, xr591): no crash, 58-60 fps, tuxtollway
  8.0-11.9 MB free at the start and 7.6 MB lowest (0.9 MB and out of memory that morning). The user saw no difference
  in the textures.

## XODK pitfalls found

- `xodk.mk` (v0.1.7, line 196): with `XODK_DISC_FILES` unset, `$(shell find $(XODK_DISC_FILES) -type f)` runs `find`
  with no path, which lists the whole title folder (`.git` and data included) on every make. A file there with a `:`
  in its name (a log saved as `stk-log-4-12-9:55.txt`) stopped every build with `*** multiple target patterns`. Fixed
  in XODK v0.1.8 (#2).
- `WIN32` is predefined, so every `#ifdef WIN32` in 2009 code is taken, including `<windows.h>` includes.
- cxbe set the XBE's "limit to 64 MB" flag on every XBE up to v0.1.9, so a title never got a 128 MB console's upper
  half (720p above). v0.1.10 added `XODK_MEMORY_128MB := yes` (#3).
- The video mode cannot change while the GPU shows frames (`SDL_SetWindowSize` then fails with "destroy the renderer
  first"; through SDL 1.2's `SDL_SetVideoMode` the failure went unseen). v0.1.10: `SDL_SyncWindow` reports it (#4);
  the port still restarts the title for a new size.
- `_XBOX` is predefined too: 2008-era code (Bullet) reads it as the Xbox 360 and includes `ppcintrinsics.h`.
- **SDK gap (v0.1.7, still in v0.1.10): `opendir`, `readdir` and `closedir` are declared in `<dirent.h>` but not in any library.** Use
  `_findfirst` (`<io.h>`) or `std::filesystem`. Worth an issue upstream.
- **SDK gap (v0.1.7, still in v0.1.10): `<GL/gl.h>` declares functions that libxodk does not define:** `glPushAttrib`, `glPopAttrib`,
  `glPushClientAttrib`, `glPopClientAttrib`, `glBitmap`, `glPushName`, `glPopName`, `glLoadName` (and maybe more: these
  are the ones STK and PLIB reach). Worth an issue upstream.
- SDL3's headers define macros under SDL 1.2's names (`SDLK_UP`, `SDL_INIT_VIDEO`; `SDL_oldnames.h` turns old
  function names into error macros). An SDL 1.2 layer has to keep its header and SDL3's apart.
- picolibc's `<unistd.h>` hides `gethostname` when `_WINSOCKAPI_` is defined.

## 8 karts and split screen: where the time goes (2026-12-07, xemu)
The user's console: racetrack with 8 karts dropped to 23 fps. Measured in xemu (racetrack, autopilot, ~170 s of
race each, `STK: frame parts` averages; xemu's speed is not the console's, the shares are the point).
- **First runs** (ms a frame):
  | Setup | fps | logic | scene | HUD |
  |---|---|---|---|---|
  | 1 player, 4 karts | 57.7 | 7.3 | 3.8 | 3.5 |
  | 1 player, 8 karts | 16.6 | 48.6 | 6.5 | 8.0 |
  | 2 players, 4 karts | 51.2 | 7.1 | 7.2 | 4.5 |
  | 4 players, 4 karts | 51.8 | 3.7 | 9.9 | 5.4 |
  | 4 players, 8 karts | 18.1 | 26.7 | 19.2 | 10.2 |
  8 karts are held back by the logic (physics and AI), split screen by the scene (each view draws it again).
- **The logic split** (new: `logic [...]` in the frame parts line; `XODK_PROFILE_PIECE` scopes, exclusive, so the
  pieces add up): physics (Bullet's steps, with `steps` a frame), ai (the AI's own decisions), karts, terrain
  (the ground ray), sectors (`findRoadSector`'s full search), items, and inside Bullet's step collide, solve,
  vehicles, ray-mesh and ray-shape (ray tests against the track's meshes and other shapes, with rays, BVH nodes and
  triangles a frame). With 8 karts (1 player): physics stages ~18 ms, sector searches 9.8 ms, AI 1.6 ms, karts 2.6.
- **Sector searches** (fixed): the AI looks ahead of each kart about one kart length at a time and finds each
  point's driveline sector; a point outside the remembered sector tested every sector (648 on racetrack) and
  allocated a vector. `Track::buildSectorGrid`: a 2D grid of the sectors' boxes (with and without tolerance; 4 m
  cells, racetrack 24x32 cells, 4220 entries), searched in the same order: the same answer. Checked
  (`--xodk-check-sectors` runs both and logs any difference): 262,144 searches, 0 differences. Sectors: 9.8 ms ->
  0.3 ms a frame with 8 karts, 3.0 -> 0.1 with 4.
- **Wheel rays** (fixed): Bullet 2.68's `rayTest` tests every collision object (racetrack: 2 track meshes and the
  karts); every wheel ray starts inside its own kart's box, so it was also tested against its own chassis.
  `btKart::updateVehicle` now clears the kart's collision group for its wheel rays, as `Kart::update` does for its
  ground ray. Checked (`--xodk-check-wheel-rays` keeps the old tests and counts own-kart hits): 573,440 wheel rays
  (1 and 4 players, 8 karts), 0 hits. Ray-shape tests: 2.35 -> 0.03 ms a frame with 8 karts.
- **Physics now:** Bullet steps at a fixed 60 Hz (up to 3 steps a frame), so its cost a second does not drop with
  the frame rate. With 8 karts a step costs ~7 ms in xemu, mostly the 32 wheel rays against racetrack's 53,420-
  triangle mesh (~110 BVH nodes and ~5 triangles a ray, ~0.09 ms each), then collision detection. Not changed:
  options are a faster BVH walk for the short vertical wheel rays (same results), or fewer physics steps or wheel
  rays (changes how karts drive: the user's decision).
- **HUD** (`--xodk-hud-profile`, 8 karts): map 2.0-2.5 ms, icons 2-4 ms. PLIB's font drew each character as its own
  draw. First try: a string as one `glBegin(GL_TRIANGLES)` (6 vertices a character), HUD median 7.7 -> 7.3 ms in
  xemu; the minimap's circles the same way doubled the map's time (2.2 -> 4.8 ms) and were reverted. XODK v0.1.12's
  PERFORMANCE.md then measured `glBegin`/`glEnd` at about 3 microseconds a vertex on a 1.6: both now draw from vertex
  arrays (below).
- **After the fixes** (1 player, 8 karts, racetrack): 16.6 -> 34.0 fps average in xemu (10%: 12.7 -> 23.9), logic
  48.6 -> 15.8 ms. 4 players with 8 karts: 18.1 -> ~20 fps (the scene, drawn 4 times, is now the largest part).
- **Not measured on the console yet.**

## XODK v0.1.12 (2026-12-07)
- **Moved from v0.1.10** (`sdk/current` -> `xodk_v0.1.12_linux_x86_64`; v0.1.10 kept beside it). New in v0.1.11 and
  v0.1.12, for this port: draws clipped to the viewport (XODK issue #5, raised from this port's split screen: the
  `glScissor` in `Camera::apply` is no longer needed, kept as it is harmless), tiled colour buffers (about 30% faster
  32-bit fill on a 1.6: split screen is fill- and draw-bound), console screenshots (`xodk screenshot`, OXOS v0.6.8+),
  GPU timer queries (`GL_TIME_ELAPSED`: the GPU's time a frame, on a console only; xemu gives 0), and three buffers
  letting only one frame wait (a fast title drew into the picture on screen).
- **Built clean, ran in xemu** (racetrack, autopilot): 1 player 4 karts 59.8 fps, 8 karts 31.3, 4 players 8 karts
  20.5; no crashes. **Free memory is about 2 MB lower** at its lowest (4 karts 11.7 -> 9.2 MB, 8 karts 5.3-6.7 ->
  4.3 MB): watch it on the 64 MB console.
- **Client arrays for the HUD's text and minimap: tried and taken back.** With each string drawn from one client array
  (`glDrawArrays(GL_QUADS)`) and the minimap's circles from another, the HUD took 3-4 ms instead of 7-8 in xemu, but the
  menus' text flickered: for single frames, one string's letters showed as flat squares (right places, wrong texture
  coordinates), about 5 times in 8 s on the race setup screen (recorded at 60 frames a second with ffmpeg on xemu's
  window). It was the same with an 8 times smaller staging ring (not its reuse), happened less on v0.1.10 (2 in 16 s),
  and never with `glBegin`. xemu or XODK's client-array path: not known without a console; to look at again.
- **Now:** each string is one `glBegin(GL_QUADS)` draw, each character the strip's four corners (bl, tl, tr, br, in its
  winding): the strip's 4 vertices a character, one draw a string instead of one a character. No flicker in 16 s.
  The minimap's circles stay in one client array (`RaceGUI::drawMap`, per-vertex colour, one `glDrawArrays(GL_TRIANGLES)`):
  map 2.0-2.5 -> 0.4-0.9 ms in xemu, about 430 `glBegin` vertices (~1.3 ms on a 1.6) saved with 8 karts; a glitch on a
  moving marker for a frame is acceptable there (the user). 240 frames of an 8-kart race showed none.
- **Not on the console yet.**

## Build stamp (2026-12-07)
- Every build has a stamp, `YYMMDD.NNN HASH[+]` (e.g. `261207.002 e7a2b32+`): the day, that day's build number on this
  PC, the git commit, and `+` when uncommitted changes are in it. Year first so stamps sort by date.
- `tools/build_stamp.py` (run by `make`) writes `build/generated/build_stamp.h`. The number goes up only when the code
  differs from the last build's (commit, uncommitted changes, untracked files, built-in test arguments), so rebuilding
  the same code keeps its number. The day and number are kept in `.build_counter` (git-ignored, outside `build/` so
  `make clean` keeps it); another PC counts on its own, the commit still names the code.
- Shown at the main menu's bottom right (`MainMenu::update`, white with the menus' shadow, size 20) and printed at boot
  (`STK: build ...` in the serial log), so measurement logs and photos of the screen name their build.

## 16-bit colour option and GPU time (2026-12-07)
- **Display Settings, "Colour < 32-bit / 16-bit >"** (`user_config` `colour-bits`, 32 by default). 16-bit asks XODK for
  R5G6B5 colour (`sdldrv.cpp`, before the screen is first made); depth stays 24-bit with stencil, which the menus'
  boxes use (XODK allows 16-bit colour with Z24S8). Nothing in STK or PLIB blends with destination alpha, the one thing
  R5G6B5 lacks. The context and its textures are made once, so picking the other colour shows "A: restart"; A saves
  the setting and starts the game again from its own image (`xodk::title::GetImagePath`, `LaunchTitle`). The log
  says `STK: screen colour N-bit` at start.
- **xemu:** the restart works and the menus and a race look right; the main menu had 1.8 MB more free memory in 16-bit
  (32.9 against 31.1-31.2 MB), the three 640x480 colour buffers at half size (5.3 MB at 720p). The GPU dithers
  R5G6B5; whether smoke, skid marks and other faint blends band on a TV needs the console.
- **GPU time** (`XboxProfile::gpuFrameEnd` before the flush and swap, `gpuFrameBegin` after): GL timer queries in a
  ring of 4, read when their answers have come (never waiting). Appended to the `frame parts` and `race parts` lines:
  `gpu X ms a frame, done Y ms after the CPU (most Z)`. X is `GL_TIME_ELAPSED` from swap to the frame's last draw,
  counting any time the GPU waited for the CPU; Y is how long after the CPU sent the last draw the GPU finished it (a
  `GL_TIMESTAMP` query against the GPU clock read then): near 0 the CPU bounds the frame, large the GPU does. xemu's
  timer queries give 0 (XODK says so in the log): console only.

## Smoke density (2026-12-07)
- **Display Settings, "Smoke density < 50% >"** (`user_config` `smoke-density`, 10 to 100 in tens, 50 by default): the
  modern skid smoke's peak opacity. Left and right change it by 10, A goes up by 10 and round; it applies at once.
- **Why the smoke was so thick** (the setting first did nothing, the user): the smoke's state was lit with its colour
  as the emission (`setColourMaterial(GL_EMISSION)`). Lit, OpenGL takes a vertex's alpha from the material's diffuse
  (1), not from its colour, so every particle was drawn opaque: the modern smoke's 0.2 peak, its fade in and out and
  the density were all lost. The modern smoke now has its own unlit state (`Smoke::m_modern_state`): the same colour
  (the material's other terms are black) and the particle's alpha. 100 % is about the old opaque look (now fading in
  and out), 50 % half. Screenshots (`--xodk-particles-on`, racetrack): solid white puffs before, a faint wisp at 50 %.
- **The nitro** has the same lit state (`nitro.cpp`), so its alpha fade is lost too, in both styles (upstream's
  classic nitro as well). **Display Settings, "Nitro fade < Off / On >"** (`user_config` `nitro-fade`, off by
  default: the look as before): on, the nitro is drawn with its own unlit state (`Nitro::m_nitro_unlit`), so its
  particles fade: the modern flame from 0.65 to nothing over its life, the classic one as upstream wrote it (gone at
  half its life). Applies at once; `--xodk-nitro-fade` turns it on in test builds. Screenshots (racetrack, modern):
  solid bright-blue blobs off, a blue jet thinning behind the kart on.
- The user expects to remove the nitro fade and smoke density settings once the best values are chosen.
- The classic smoke keeps upstream's lit state. Looks only.

## XODK v0.1.13 and OXOS v0.6.9 test kernels (2026-12-09)
- **Moved from v0.1.12** (`sdk/current` -> `xodk_v0.1.13_linux_x86_64`; v0.1.12 kept beside it). No code changes; a
  clean build, no errors. For this port: debug output lines over 255 characters were cut (our `frame parts` lines
  are about 470: console logs before this may have lost their ends), the virtual controller (`xodk pad`) and `xodk log`
  / `xodk status` (with OXOS v0.6.9 on the console: console tests without anyone at it), and DDS textures made at build
  time (`XODK_TEXTURES`, `image::LoadDDS`: the console now compresses every texture with stb_dxt as it loads; a
  bigger change to PLIB's loading, not done).
- **The xemu test kernels** (OXOS `build/kernel/release` and `trace_basic`) rebuilt from OXOS v0.6.9 (61638e3). Its
  serial kernels no longer dump threads while a title sleeps until each frame, which cost the measured runs frames:
  compare runs within one kernel only.
- **xemu, racetrack, autopilot** (v0.1.13, OXOS v0.6.9 kernels): 1 player 4 karts 59.7 fps (lowest free 9.8 MB),
  8 karts 38.2 (10%: 26.0; 4.1 MB), 4 players 8 karts 24.0 (7.5 MB); no crashes. Race-setup screen recorded 16 s at
  60 frames a second: no flicker. Menus, track selection, Display Settings and the race HUD look as before.

## First unattended console runs (2026-12-09, the user's 1.6, OXOS 0.6.10-BETA)
- Test XBEs with built-in arguments, uploaded beside `default.xbe` (same data), started with `xodk console launch`,
  their log read over the network with `xodk log` (no serial cable), a screenshot with `xodk screenshot`.
- **Racetrack, 8 karts, 1 player, autopilot** (build 261209.003): 58.2 fps average over 120 s (10%: 53.3, lowest
  43.9; the user saw 23 fps before the Phase 5 work). Logic 6.5 ms, scene 5.4, HUD 3.0, swap 2.2; GPU 15.1 ms a frame
  but done 0.04 ms after the CPU on average: the GPU keeps up. **Lowest free memory 2.0 MB** (9.4 MB at race start).
- **Racetrack, 8 karts, 4 players** (build 261209.004): 35.3 fps average over 229 s (10%: 27.6, lowest 20.8). Scene
  16.7 ms (297 draws a frame: each view sends the scene again), logic 7.4, HUD 4.6; GPU 29 ms a frame but done 0.11 ms
  after the CPU on average (13 ms at most): the CPU sending the scene four times bounds it, not the GPU. Lowest free
  6.2 MB. No crashes or GL errors in either.
- 4-player screenshot: the bottom-left map shows now; the bottom-left player's lap number does not (under the map?),
  and player 1's finish-time list overlaps its lap text at the race's end. Parked split-screen items, not changed.
- **Driving the console's menus** (`xodk pad --console`, oxos_usb on): the main menu and Display Settings look right;
  "Colour < 16-bit > A: restart" restarted the game in 16-bit. **8-kart race in 16-bit** (build 261209.003): free at
  race start 10.5 MB (32-bit: 9.4), **lowest 3.7 MB (32-bit: 2.0)**; 55.8 fps average over 120 s (32-bit: 58.2, a
  different race: the CPU bounds it, so 16-bit gains memory, not speed). The console is left set to 16-bit.
- **Fixed: the main menu showed an older build's stamp** (`261209.001 fa43855` on build `.002 e3951f7`):
  `gui/main_menu.cpp` was not compiled again when the stamp header changed (order-only prerequisite; the dependency
  files did not catch it). It is now compiled at every make, like `main.cpp`.
- **Race HUD text from client arrays again, menus on glBegin quads** (the user: arrays where they help, glBegin where
  xemu flickered). `fntXodkUseArrays` (fnt.h, XODK) switches `fntTexFont::puts` to one `glDrawArrays(GL_QUADS)` a
  string; `RaceGUI::update` turns it on around `drawStatusText` only. The console showed no flicker with array text
  (the user watched `stk_arraytest.xbe`'s race-setup screen on the TV): the flicker is xemu's. Console, 8 karts,
  16-bit, racetrack: **HUD 3.18 -> 2.35 ms a frame** (logic 7.2 ms in both races). In xemu the race HUD's text may
  show flat squares for a frame now and then; the menus do not.

## Nitro sound (the user, 2026-12-09)
- 0.6.2a has no nitro sound. Added modern STK's `nitro.ogg` (stk-assets/sfx; **CC0**: Nic3_one 2012 on freesound.org,
  edited by Auria 2015), converted to `data/sfx/nitro.wav`, 22050 Hz mono (312 KB; the mixer keeps effects as stored,
  so the rate sets the memory; one copy shared by all karts, loaded at race start). Credited in `data/sfx/License.txt`.
- Played as modern STK does (`Kart::handleNitro`, under XODK): each kart's own positional sound (`sfx.config`: volume
  1.0, roll-off 0.15, as modern STK), started while the boost applies, stopped when nitro is let go or the energy runs
  out; a sound that ends while the boost goes on starts again. The boost itself is unchanged.
- xemu, racetrack, 8 karts (`--xodk-log-actions` logs each start): 212 starts across 7 AI karts in 468 s, no errors,
  37 fps (as before), 10.2 MB free at race start. **Console (build 261209.014 b06f4ee): the user heard it and
  found it right ("perfect").**

## Sound files changed by the port
- `data/sfx/skid.wav`: **1 dB louder**, the user's own edit (2026-12-06, commit "Make the skid sound 1 dB louder");
  same length and format. Noted in `data/sfx/License.txt`, as its CC BY-SA 3.0 licence asks changes to be marked.
- `data/sfx/nitro.wav`: added (Nitro sound, above).

## Other BIOSes (the user, 2026-12-09)
- **Cerbios 2.4.2 beta, in xemu** (the first test on a Microsoft-kernel BIOS, not OXOS): booted to the main menu and a
  race was played to the finish. Not yet tried on a console with a Microsoft BIOS, or with a softmod. Noted in the
  README's requirements.
- **Cerbios 2.4.2 beta on the user's 1.6 console** (2026-12-10): "it ran exactly as I expected". The first
  console test on a BIOS with a Microsoft kernel. README updated.
- **A tester's 1.4 console** (reported through the user, 2026-12-10): Aladdin modchip, Cerbios (version not given),
  internal HDMI (Wii2HDMI): "Plays really smooth ... Played for about an hour". The first report from another
  console, and the first 1.4. README updated.
- **Cerbios 3.1.0 on the user's 1.1 console** (2026-12-11): "it ran well". Racetrack, Old Mine and XR591 played
  with no issues. The first 1.1 and the first Cerbios 3.x. README updated.
- **In-game reset (IGR) only works on OXOS** (the user, 2026-12-11): OXOS has its own (LT + RT + BACK + BLACK,
  above); on Cerbios IGR did not work. Neither STK nor XODK has an in-game reset of its own. Since added: below.
- **M8plus, in xemu** (the user, 2026-12-10): the game ran. The user saw their own kart's modern nitro flame vanish
  for a while, then come back (also on Cerbios; mines, Elephpant, nitro fade off): below.

## The player's modern nitro flame vanishing in xemu (2026-12-10): xemu, not the game
- **Measured** (a test-only check, not kept: each particle's centre in clip space, the player's kart; mines,
  Elephpant, `--xodk-particles-on --xodk-nitro-modern`): about 50 particles a frame, 2 m behind the kart, centred,
  0.37 m up. From the camera behind the kart, about half had their centre below the screen (about 1,300 in 60
  frames) or behind the near plane (about 250); a point sprite whose centre leaves the view is not drawn at all.
- **In xemu no flame showed behind the player's kart** (bursts of 60 fps screenshots, mines and racetrack, fade on
  or off), and with a slower jet (2.5 m/s from 0.45 m: 98% of the particles in view) still none. (The rainbow
  wedges in some frames are the rescue effect, the user pointed out, not nitro.)
- **On the console the flame shows:** the same test XBEs (`stk_nitro_old.xbe`, `stk_nitro_new.xbe`) over the
  network, the original 6 m/s jet: a long blue flame trailing from the kart to the bottom of the screen; the slower
  jet: a short glow at the bumper. So xemu draws these point sprites wrongly; the jet is unchanged. README: known
  issues.

## Audio fades (the user, 2026-12-11)
The user found the engines overpowering after the finish, and the start of a race jarring.
- **The finish:** when a kart finishes (`Kart::raceFinished`, also the estimated finishes `terminateRace` gives the
  karts still racing), its engine fades to silence over 3 s. The fade is squared: an even fall to the ear.
- **The start:** the engines are silent while a race loads (they start as the karts are made, `createPhysics`) and
  fade in over 2 s once it is shown, and again on a restart. The countdown's beeps, the other effects and the music
  are left alone: the menu's music plays on through loading, as upstream, until the track's starts.
- **The mixer moves the fades** (`XboxAudio::update`, every frame from `main_loop.cpp`; `fadeOut`, `clearFade`,
  `silenceEngines`, `fadeInEngines`). A first try moved the finish fade in `Kart::update`: the user finished last,
  every kart had finished, the race ended at once and the karts were no longer updated, so the engines played on at
  full on the results screen. A first try at the start also silenced the music from the start of loading; the user
  wanted the menu's music to play on.
- The first frame after loading has the loading time as its dt: a frame counts for 1/20 s at most.
- On the user's 1.6 console (`261211.003`): "the engines faded out at the finish now".
- The user, later: the finish fade, the start's fade-in and the menu's music through loading: "all good".

## In-game reset (the user, 2026-12-11/12)
IGR worked only on OXOS, which has its own; on Cerbios it did nothing (above). The game now has one for other BIOSes.
- **The buttons:** LT + RT + BACK + START, or LT + RT + BACK + BLACK, on any pad: what most Xbox users know, and the
  same as the user's 2H4U port (`Platform_CheckIGR`). The triggers count past half travel.
- **The reset:** XODK's `xodk::title::Reboot()`, a full restart (2H4U: `HalReturnToFirmware(HalRebootRoutine)`).
  Nothing is saved first: the user, "an IGR is just supposed to reset the console".
- **On OXOS it is left to OXOS** (same buttons, a message, then a reboot), so two resets never race. OXOS is found by
  its own kernel exports (`FindKernelExport(400)`); the log's start says which reset is in charge
  (`STK: kernel ...; in-game reset: OXOS's own` in xemu on OXOS).
- Checked in `stk_sdl12_PollEvent` (`src/xbox/sdl12_compat.cpp`) on each pad button press and trigger move: menus and
  races, not the loading screen (no events are read there).
- Unlike 2H4U, Start and Back still work while both triggers are held: in STK that is brake, accelerate and look
  behind, so holding them back would change the controls. The reset is at once; at worst the pause menu shows first.
- The user (`261212.001`): IGR worked on OXOS (OXOS's) and on Cerbios in xemu (the game's). README: controls.

## 720p by default (the user, 2026-12-28)
"If 720p is supported by the console the game should switch to it by default."
- **Until the player picks a size** in Options, Display, the game starts at 1280x720 where it is offered (128 MB, and 720p
  allowed by the console's video settings and AV pack), else 640x480 (`sdldrv.cpp`). A new setting,
  `xodk-size-chosen`, records the pick (`gui/config_display.cpp`); a picked size is never overridden.
- **Older settings** (beta.3 and before) have no such line: a saved size other than 640x480 counts as picked; 640x480
  (the old default) does not, so those players get 720p on a console that offers it.
- **A start that crashed** (`m_crashed`): the size it falls back to counts as picked, so 720p cannot come back and crash
  again.
- The log's start lists the sizes offered and whether one was picked (`STK: screen sizes offered: 1280x720 720x480
  640x480; picked in Options: no`, then `STK: screen size not picked yet: 1280x720 by default`).
- **Tests:** xemu, 64 and 128 MB: its console offers 720x480 and 640x480 only (720p not allowed in its video settings),
  so 640x480, as it should. The user's 128 MB 1.4 (OXOS 0.6.11, `261228.009` beside beta.3): with the user's saved
  720p, "picked: yes" and 720p kept; with the settings' size set to 640x480 (the user agreed; backed up first and put
  back byte for byte afterwards), "picked: no" and 1280x720 by default.

## 4-player HUD (2026-12-28)
- **What was wrong** (the 1.6, 720x480, racetrack, 4 players, `--xodk-players-4 --xodk-autopilot --xodk-finish-early`):
  the top-left player's "Lap 1/3", then "Finished", sat under the kart position icons, and the bottom-left player's
  under the map. (The earlier note's "finish times over the lap text" was the same thing: the icons column.)
- **Why:** the icons (top left) and the map (bottom left) are drawn once for the whole screen at full size, but
  `RaceGUI::drawLap` moved the lap text in with each view: 120 x the view's width ratio, 60 px in a quarter.
- **Fix:** a view on the screen's left edge keeps the single-player 120 px (`drawLap`, under XODK); the right-hand
  views keep 60. One player and two players are unchanged (ratio 1); three players' top-left view gets the same fix.
- **Checked** on the user's 128 MB 1.4 at 720p (test XBE beside beta.3, then deleted): both left-hand players' lap and
  "Finished" text clear of the icons and the map. The test race wrote a racetrack record into the user's high scores;
  it was taken out again (the file back to its 457 bytes, the Old Mine record alone).
- Seen, not changed: the music credit at the race's start ("title" by "artist", a few seconds) crosses the bottom-right
  player's lap text.

## Two players side by side (the user, 2026-12-28)
"For two player split screen it would be nice to offer both a horizontal and a vertical split."
- **The choice:** the Splitscreen menu has "Two Players, top and bottom" (upstream's split) and "Two Players, side by
  side" (`gui/num_players.cpp`; the Display Settings screen had no room). Saved as `xodk-split-vertical`, though each
  entry sets it.
- **The views** (`Camera::setScreenPosition`): player 1 on the left, each half the width and the full height. Their field
  of view: 60 degrees vertically, the horizontal following the view's shape on the TV (8:9 at 16:9, 2:3 at 4:3;
  `setTallCameraFOV`); the camera 1.2 times one player's distance behind the kart (top and bottom: 1.5) and looking
  down 15 degrees as one player's (top and bottom: 10).
- **The HUD** (`RaceGUI`): each player's items scaled 0.5 across and 1 down, player 2's moved by half the screen.
  Messages ("YOU FINISHED THE RACE!") are sized by the view's width when it is narrower than tall: the font took the
  larger ratio, so they ran into the other half. The lap counter's line spacing follows its font size (it used the
  height ratio: "1/3" sat far below "Lap"). The plunger's face is the half's width.
- **Speed** (the user's 128 MB 1.4 at 720p, racetrack, 6 karts, autopilot, test XBEs beside beta.3, then deleted):
  side by side 45.1 fps on average over the race, top and bottom 40.6, the same track and console. Each view has
  half the screen either way.
- `--xodk-split-vertical` with `--xodk-players-2` starts a side-by-side race in test builds.
- Not seen yet: 640x480 or 720x480 at 4:3, where each view is 2:3.
- The user: most players on a 4:3 TV will use top and bottom, and on 16:9 side by side (each view 8:9, nearly square).
  So the menu comes up with the split that suits the picture selected (`XboxPlatform::screenAspect` above 1.5: side by
  side, else top and bottom); coming back to the menu keeps the entry last used (`MenuManager`'s saved widget). Seen on
  the 128 MB console at 720p (side by side selected); 4:3 not seen on a console.
