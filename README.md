# SuperTuxKart for the original Xbox

![Tux in his kart](Images/Just%20tux%20in%20his%20kart.png)

[SuperTuxKart](https://supertuxkart.net) **0.6.2a** (2009), ported to the original Xbox with
[XODK](https://github.com/kooscode/xodk), an open-source SDK for the original Xbox.

**This is a beta.** It is playable from start to finish, but it needs testing on more consoles. Please report what you
find (see [Reporting problems](#reporting-problems)).

## What works

- The whole 0.6.2a game: its tracks, karts, Grand Prix, challenges, time trial and follow the leader. Single races
  have been played on the tracks; the other modes need more testing.
- Up to 8 karts in a race.
- **Split screen for 2 to 4 players**, one controller each.
- Music and sound effects.
- Saves (settings, unlocks, high scores) in `E:\UDATA\53544b06\`, listed in the dashboard.
- 640x480 and 720x480 on every console; 720p on consoles with 128 MB of RAM.

Measured on a 1.6 console with 64 MB, on Racetrack with 8 karts: about **58 fps** with 1 player and about **35 fps**
with 4 players.

Network play is not included.

## Requirements

- An original Xbox that can run homebrew. The port is tested on [OXOS](https://github.com/kooscode/oxos), an open
  BIOS and kernel (a 1.6 console, and a 1.4 upgraded to 128 MB with a Focus video chip, smooth at 720p), and on
  **Cerbios** (2.4.2 beta on a 1.6 console; 3.1.0 on a 1.1 console, three tracks raced
  without problems; a tester's 1.4 console with an Aladdin modchip and internal HDMI played it for about an hour,
  "really smooth"). XODK titles use only the stock kernel's functions,
  so other setups (softmods, other modchip BIOSes) should work too; **M8plus** has been tried in xemu only (the game
  ran). Reports from other consoles and setups are welcome.
- About 230 MB of free space on the hard disk.
- 64 MB of RAM is enough. 128 MB adds 720p, which the game then starts in unless you pick another size.

## Installing

Download the files from the [Releases](../../releases) page.

- **Hard disk (recommended):** unzip `SuperTuxKart-Xbox-<version>.zip` and copy the `SuperTuxKart` folder to the
  Xbox over FTP, for example to `E:\Games\SuperTuxKart\`. `default.xbe` and the `data` folder must stay together.
  Launch `default.xbe` from your dashboard.
- **Disc image:** `SuperTuxKart-Xbox-<version>.iso` is an Xbox disc image, for xemu or for tools that copy an ISO to
  the hard disk.

The first start takes about 30 seconds on the loading screen.

## Controls

| Button | In menus | In a race |
|---|---|---|
| A / Start | accept | A: accelerate |
| B / Back | back | B: brake and reverse |
| Right trigger | | accelerate (analog) |
| Left trigger | | brake |
| Left stick / D-pad | D-pad: move | steer |
| X | clear a binding (Player Config) | drift |
| Y | | nitro |
| White | | fire the item |
| Black | | rescue |
| Back | | look behind |
| Start | | pause |

Hold **LT + RT + Back + Start** (or **Black**) to reset the console (in-game reset). Nothing is saved first. On OXOS,
OXOS's own in-game reset does it.

In split screen, player N uses the controller in port N. Controls can be changed in Options → Player Config.

## Xbox options

Options → Display Settings has some settings added for the Xbox:

- **Colour:** 32-bit or 16-bit. 16-bit leaves about 1.7 MB more memory free, which helps with 8 karts on 64 MB. Changing it
  restarts the game.
- **Resolution:** the modes your console and AV cable allow.
- **Nitro / Smoke:** the original 2009 effects or modern ones, with **Smoke density** and **Nitro fade** for the modern
  ones. These may be simplified after testing.

The main menu shows the build number at the bottom right (`YYMMDD.NNN` and the source revision). Please include it when
you report a problem.

## Reporting problems

Open an [issue](../../issues) with:

- the build number from the main menu;
- your console (version, RAM), BIOS or kernel, and how you started the game;
- what you did and what happened.

The game writes a log to `E:\UDATA\53544b06\stk-log.txt` (the previous run's in `stk-log-previous.txt`). Fetch it
over FTP and attach it: it records the frame rate, memory and any errors.

## Known issues

- With 4 players, the bottom-left player's lap counter can sit under the track map, and player 1's finish times can
  overlap its lap text.
- 8-kart races on 64 MB consoles run close to the memory limit (about 2 MB free at worst in 32-bit colour).
- In xemu, your own kart's modern nitro flame can disappear for a while, as xemu draws the particles differently from
  the console. On a console it shows.
- In xemu, letters in the race display sometimes show as squares for a single frame. This is an emulator issue: it
  doesn't happen on a console.
- The music once stopped partway through a race on a console; it hasn't happened again.

## Building

The port builds on Linux with XODK v0.1.13 and LLVM 21 (see XODK's README for the setup):

```sh
make XODK_SDK=/path/to/xodk            # build/xbox/default.xbe, with the game data in build/xbox/data
make XODK_SDK=/path/to/xodk iso        # build/SuperTuxKart.iso
```

The upstream 0.6.2a source is in `supertuxkart-0.6.2a-src/`. The Xbox changes are under `#ifdef XODK` or in
`supertuxkart-0.6.2a-src/src/xbox/`, and PLIB is in `third_party/plib/`. [PORT_NOTES.md](PORT_NOTES.md) records how
the port was done, with the measurements and fixes along the way.

## Licences and credits

SuperTuxKart was made by the SuperTuxKart team; see `supertuxkart-0.6.2a-src/AUTHORS` and `data/CREDITS`. This port
is not affiliated with them.

- **Code:** GPL version 3 or later ([LICENSE](LICENSE)). Bullet 2.68 is under the zlib licence; PLIB 1.8.5 is under
  the LGPL v2 with a static-linking exception.
- **Game data:** the official 0.6.2a data, unchanged and distributed as the SuperTuxKart project released it
  (plus the nitro sound, below). Most of
  it is GPL or CC BY-SA 3.0; the `License.txt` files and `data/CREDITS` give each asset's terms. A few files have more
  restrictive terms, as in the original release:
  - `sfx/goo.wav`, `sfx/strike.wav`: SoundSnap licence;
  - the Island track and the textures `grass2`, `palmtree3`, `sand2`, `dirt`, `dirt2sand`, `grass2dirt`: image\*after terms;
  - the Mines track's music: for use with SuperTuxKart only;
  - `sfx/bowling_roll`, `gp_end`, `horn`, `parachute`, `shoot`, `engine_small.wav`: CC Sampling Plus 1.0;
  - `music/kart_grand_prix.ogg`, `Lava_Lagoon_2`, `Ethereal_Spectrum`, `KingArthursCastle`: "CC", with no version named.
- **Nitro sound:** 0.6.2a had none; the port adds the current SuperTuxKart's nitro sound (`data/sfx/nitro.wav`),
  public domain (CC0), by Nic3_one on freesound.org, edited by Marianne "Auria" Gagnon.
- **Fonts:** Cantarell (SIL Open Font License 1.1), as used by later SuperTuxKart versions.
- **Loading screen:** SuperTuxKart's title-screen art, with the SuperTuxKart application icon from the current
  SuperTuxKart project.

If you hold rights to any of this content and want it removed, please open an issue.
