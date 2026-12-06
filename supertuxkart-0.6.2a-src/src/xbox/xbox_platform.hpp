// SuperTuxKart for XODK: the Xbox's paths, and the serial log's markers.
//
// The markers (one line each on the debug output, which the serial kernel copies to serial.log):
//   STK: BOOT                                  main() starts
//   STK: stage <name>: free <MB> MB            after each init stage, with the memory still free
//   READY                                      the main menu's first frame is on screen
//   STK: fps <n> frame <ms> ms free <MB> MB worst <ms> ms lowest <MB> MB
//                                              once a second: the average frame, then the second's worst frame and
//                                              lowest free memory
//   STK: race summary: ...                     when a race ends
//   STK: frame parts / slow frame / race parts during races: where the frame time goes (frame_profile.hpp)
// All of it also goes to E:\UDATA\<title ID>\stk-log.txt (run_log.hpp).
// Elsewhere the XODK_* macros below do nothing.

#ifndef HEADER_XODK_PLATFORM_HPP
#define HEADER_XODK_PLATFORM_HPP

#ifdef XODK

#include <string>
#include <vector>

namespace XboxPlatform
{
    /** The folder of the title's own files: the disc, or the folder the XBE was started from. */
    const char *dataRoot();
    /** STK's config and highscore folder: a save in E:\UDATA\<title ID>\, without the closing slash. Empty when no
     *  save could be opened (the config is then not saved). */
    const std::string &saveDir();
    /** Prints a stage marker with the free memory. */
    void logStage(const char *name);
    /** Called after each frame is shown: prints READY on the first main-menu frame, the per-second line, and a race's
     *  summary when it ends. */
    void frameShown(bool main_menu_active, bool race_active);
    /** A race is ready to start (its summary counts from its next frame). */
    void raceReady(const char *track, int karts);
    /** argv for built-in test arguments (make STK_ARGS=...): argv0, the words of args, then NULL. */
    std::vector<char*> testArguments(char *argv0, const char *args);
    /** True when the test arguments had --xodk-<name> (those are taken out before STK reads the rest). */
    bool testFlag(const char *name);
    /** Free memory, in MB. */
    float freeMegabytes();
    /** Hands the free space at the top of malloc's heap back to the system (malloc_trim), for the GPU heap's
     *  textures: before a race loads, after the last one was freed. WHEN: for the log line. */
    void releaseHeap(const char *when);
    /** An allocation of BYTES for WHAT failed: logs it (serial and stk-log.txt) and returns to the dashboard's error
     *  page, instead of carrying on with NULL. Does not return. */
    [[noreturn]] void outOfMemory(const char *what, size_t bytes);

    /** Starts the game again from its own image (a new screen size takes effect only at a start: XODK cannot change
     *  the video mode while the GPU shows frames). WHY: for the log line. Returns only when it cannot. */
    void restart(const char *why);

    /** The picture's shape on the TV, width over height: 16:9 at 720p, and at 640x480 and 720x480 when the dashboard's
     *  widescreen setting is on (anamorphic: the TV stretches the picture); 4:3 otherwise (letterbox included). */
    float screenAspect();
    /** How much wider than tall a pixel is shown: screenAspect() over the video mode's width/height (1 at 640x480
     *  and 720p, 4/3 at 640x480 widescreen, 8/9 at 720x480 4:3, 32/27 at 720x480 widescreen). */
    float pixelAspect();
}

#define XODK_STAGE(name) XboxPlatform::logStage(name)
#define XODK_FRAME_SHOWN(main_menu_active, race_active) XboxPlatform::frameShown(main_menu_active, race_active)

#else

#define XODK_STAGE(name)
#define XODK_FRAME_SHOWN(main_menu_active, race_active)

#endif

#endif
