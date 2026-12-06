// SuperTuxKart for XODK: paths and serial markers (xbox_platform.hpp).

#include "xbox/xbox_platform.hpp"
#include "xbox/audio_mixer.hpp"
#include "xbox/frame_profile.hpp"
#include "xbox/run_log.hpp"
#include "xbox/loading_screen.hpp"

#include <xodk/console/saves.hpp>
#include <xodk/runtime/memory.hpp>
#include <xodk/graphics/gpu.hpp>
#include <xodk/title/title.hpp>

#include <SDL3/SDL_timer.h>
#include <SDL3/SDL_video.h>
#include <SDL3/SDL_properties.h>

#include <cstdio>
#include <malloc.h>
#include <cstring>

extern size_t g_skid_mark_bytes;   // graphics/skid_marks.cpp

namespace XboxPlatform
{

// The save STK's config and highscores go in, as the dashboard's memory screen names it.
static const char *SAVE_NAME = "Settings and records";

const char *dataRoot()
{
    return "D:";
}   // dataRoot

const std::string &saveDir()
{
    static std::string dir;
    static bool opened = false;
    if (!opened)
    {
        opened = true;
        std::string path;
        xodk::console::saves::SaveResult result = xodk::console::saves::OpenSave(SAVE_NAME, &path);
        if (result == xodk::console::saves::SaveResult::SUCCESS)
        {
            // STK adds "/<file>" itself.
            if (!path.empty() && (path.back() == '\\' || path.back() == '/'))
                path.pop_back();
            dir = path;
            printf("STK: saves in %s\n", dir.c_str());
            // The log goes in the title's folder (E:\UDATA\<title ID>), next to the save.
            size_t slash = dir.find_last_of("\\/");
            if (slash != std::string::npos) XboxRunLog::openFile(dir.substr(0, slash));
        }
        else
        {
            printf("STK: cannot open the save '%s' (%s): settings and records will not be saved\n", SAVE_NAME,
                   xodk::console::saves::DescribeSaveResult(result));
        }
    }
    return dir;
}   // saveDir

float freeMegabytes()
{
    return xodk::runtime::memory::GetAvailableMemoryBytes() / (1024.0f * 1024.0f);
}   // freeMegabytes

void releaseHeap(const char *when)
{
    const float before = freeMegabytes();
    malloc_trim(0);
    printf("STK: %s: malloc gave back %.1f MB (free %.1f MB)\n", when, freeMegabytes() - before, freeMegabytes());
}   // releaseHeap

void outOfMemory(const char *what, size_t bytes)
{
    printf("STK: out of memory: %s needs %.2f MB in one piece, %.1f MB free in all; going back to the dashboard\n", what,
           bytes / 1048576.0, freeMegabytes());
    fflush(stdout);
    XboxRunLog::flush();
    xodk::title::LaunchDashboard(xodk::title::DashboardPage::ERROR);
}   // outOfMemory

void restart(const char *why)
{
    char path[260];
    if (!xodk::title::GetImagePath(path, sizeof(path)))
        return;
    printf("STK: restart (%s): %s\n", why, path);
    fflush(stdout);
    XboxRunLog::flush();
    if (!xodk::title::LaunchTitle(path, nullptr))
        printf("STK: restart failed\n");
}   // restart

// The video mode's size; the mode changes only at a start (restart above).
static void videoModeSize(int *width, int *height)
{
    const SDL_DisplayMode *mode = SDL_GetCurrentDisplayMode(SDL_GetPrimaryDisplay());
    *width  = mode != nullptr ? mode->w : 640;
    *height = mode != nullptr ? mode->h : 480;
}   // videoModeSize

float screenAspect()
{
    static float aspect = 0.0f;
    if (aspect == 0.0f)
    {
        int width, height;
        videoModeSize(&width, &height);
        const bool widescreen = SDL_GetBooleanProperty(SDL_GetDisplayProperties(SDL_GetPrimaryDisplay()),
                                                       "XODK.display.widescreen", false);
        aspect = (height >= 720 || widescreen) ? 16.0f / 9.0f : 4.0f / 3.0f;
        printf("STK: screen %dx%d shown at %s\n", width, height, aspect > 1.5f ? "16:9" : "4:3");
    }
    return aspect;
}   // screenAspect

float pixelAspect()
{
    int width, height;
    videoModeSize(&width, &height);
    return screenAspect() * height / width;
}   // pixelAspect

static std::vector<std::string> &testFlags()
{
    static std::vector<std::string> flags;
    return flags;
}

bool testFlag(const char *name)
{
    for (const std::string &f : testFlags())
        if (f == name) return true;
    return false;
}

std::vector<char*> testArguments(char *argv0, const char *args)
{
    static std::vector<std::string> words;
    words.clear();
    std::string word;
    for (const char *c = args; ; c++)
    {
        if (*c == 0 || *c == ' ')
        {
            if (!word.empty()) words.push_back(word);
            word.clear();
            if (*c == 0) break;
        }
        else
            word += *c;
    }
    std::vector<char*> argv(1, argv0);
    printf("STK: test arguments:");
    for (std::string &w : words)
    {
        if (w.compare(0, 7, "--xodk-") == 0)
        {
            testFlags().push_back(w.substr(7));
            printf(" %s", w.c_str());
            continue;
        }
        argv.push_back(&w[0]);
        printf(" %s", w.c_str());
    }
    printf("\n");
    argv.push_back(nullptr);
    return argv;
}   // testArguments

void logStage(const char *name)
{
    // The race's loading bar (gui/start_race_feedback.cpp) moves by these stages, weighted by the console's times
    // (tuxtollway, 7 s): the track's models 60% (filled as PLIB reads them, ssgXodkLoadProgress), the physics mesh
    // 18% (Track::createPhysicsModel), the rest of the track 12%, the karts and the end 7%.
    static const struct { const char *stage; float from, to; } RACE_BAR[] = {
        {"race: world created", 0.01f, 0.02f}, {"race: physics", 0.02f, 0.03f}, {"race: items", 0.03f, 0.62f},
        {"race: track physics mesh", 0.80f, 0.92f}, {"race: track loaded", 0.92f, 0.97f},
        {"race: karts created", 0.97f, 1.0f},
    };
    for (const auto &step : RACE_BAR)
        if (std::strcmp(name, step.stage) == 0) XboxLoading::phase(step.from, step.to);
    if (std::strcmp(name, "BOOT") == 0)
    {
        XboxRunLog::start();
        printf("STK: BOOT: free %.1f MB of %.1f MB\n", freeMegabytes(),
               xodk::runtime::memory::GetTotalMemoryBytes() / (1024.0f * 1024.0f));
    }
    else
    {
        // The GPU heap (textures, buffers) keeps freed space for its next allocations and gives memory back to the
        // system only in whole 1 MB regions, so "free" alone does not show texture memory that was freed.
        xodk::graphics::gpu::MemoryStatistics gpu = xodk::graphics::gpu::GetMemoryStatistics();
        // malloc's heap, like the GPU heap, keeps freed space for itself: "free" does not count it.
        struct mallinfo heap = mallinfo();
        printf("STK: stage %s: free %.1f MB, GPU heap %.1f of %.1f MB used, malloc %.1f MB in use, at %.1f s\n", name,
               freeMegabytes(), gpu.usedBytes / 1048576.0, gpu.reservedBytes / 1048576.0, heap.uordblks / 1048576.0,
               SDL_GetTicks() / 1000.0);
    }
    fflush(stdout);
    XboxRunLog::flush();
}   // logStage

namespace
{
    /** One race's numbers, for its summary line. */
    struct RaceStatistics
    {
        bool        running         = false;
        bool        starting        = false;  // the race is ready: counting starts at its next frame
        std::string track;
        int         karts           = 0;
        Uint64      start           = 0;
        Uint64      frames          = 0;
        Uint64      slow_frames     = 0;      // longer than 33.3 ms: under 30 fps
        float       slowest_second  = 0;      // the lowest per-second frame rate
        float       worst_frame_ms  = 0;
        float       lowest_free     = 0;
    };
    RaceStatistics g_race;

    void printRaceSummary(Uint64 now)
    {
        if (!g_race.running) return;
        g_race.running = false;
        float seconds = (now - g_race.start) / 1000.0f;
        if (g_race.frames == 0 || seconds <= 0) return;
        printf("STK: race summary: %s, %d karts, %.0f s, average %.1f fps, slowest second %.1f fps, worst frame %.1f ms, "
               "%.1f%% of frames over 33 ms, lowest free %.1f MB\n", g_race.track.c_str(), g_race.karts, seconds,
               g_race.frames / seconds, g_race.slowest_second, g_race.worst_frame_ms,
               100.0f * g_race.slow_frames / g_race.frames, g_race.lowest_free);
        XboxProfile::printRace();
    }   // printRaceSummary
}

void raceReady(const char *track, int karts)
{
    Uint64 now = SDL_GetTicks();
    printRaceSummary(now);   // a restarted race: the one before it ends here
    printf("STK: race on %s with %d karts\n", track, karts);
    g_race          = RaceStatistics();
    g_race.track    = track;
    g_race.karts    = karts;
    g_race.starting = true;
}   // raceReady

void frameShown(bool main_menu_active, bool race_active)
{
    static bool   ready          = false;
    static Uint64 second_start   = 0;
    static Uint64 last_frame     = 0;
    static int    frames         = 0;
    static float  worst_frame_ms = 0;
    static float  lowest_free    = 0;

    Uint64 now = SDL_GetTicks();
    if (!ready && main_menu_active)
    {
        ready = true;
        printf("STK: main menu shown: free %.1f MB\n", freeMegabytes());
        printf("READY\n");
        fflush(stdout);
    }
    if (second_start == 0)
    {
        second_start = last_frame = now;
        lowest_free  = freeMegabytes();
        return;
    }

    // Every frame: its time and the free memory (MmQueryStatistics: cheap), so the lows between the per-second lines
    // are seen too.
    float frame_ms = (float)(now - last_frame);
    float free     = freeMegabytes();
    last_frame = now;
    frames++;
    if (frame_ms > worst_frame_ms) worst_frame_ms = frame_ms;
    if (free < lowest_free)        lowest_free    = free;

    if (!race_active)
    {
        printRaceSummary(now);
        XboxProfile::otherFrame();
    }
    else if (g_race.starting)
    {
        // The frame that loaded the race is not counted.
        XboxProfile::raceStart();
        g_race.starting       = false;
        g_race.running        = true;
        g_race.start          = now;
        g_race.slowest_second = 1000.0f;
        g_race.lowest_free    = free;
    }
    else if (g_race.running)
    {
        g_race.frames++;
        if (frame_ms > 1000.0f / 30.0f)     g_race.slow_frames++;
        if (frame_ms > g_race.worst_frame_ms) g_race.worst_frame_ms = frame_ms;
        if (free < g_race.lowest_free)      g_race.lowest_free    = free;
        XboxProfile::raceFrame(frame_ms);
    }
    else XboxProfile::otherFrame();

    if (now - second_start >= 1000)
    {
        float seconds = (now - second_start) / 1000.0f;
        float fps     = frames / seconds;
        printf("STK: fps %.1f frame %.1f ms free %.1f MB worst %.1f ms lowest %.1f MB\n", fps,
               1000.0f * seconds / frames, free, worst_frame_ms, lowest_free);
        XboxProfile::printSecond();
        // Every 10 s, where the memory is: the GPU heap (textures, buffers, display lists) and malloc's heap, each
        // keeping freed space for itself (a slow fall of "free" during a race shows here which one grows).
        static int memory_seconds = 0;
        if (++memory_seconds >= 10)
        {
            memory_seconds = 0;
            const xodk::graphics::gpu::MemoryStatistics gpu = xodk::graphics::gpu::GetMemoryStatistics();
            const struct mallinfo heap = mallinfo();
            printf("STK: memory: free %.1f MB, GPU heap %.2f of %.2f MB used, malloc %.2f MB in use of %.2f MB; skid marks "
                   "%.2f MB\n", free, gpu.usedBytes / 1048576.0, gpu.reservedBytes / 1048576.0, heap.uordblks / 1048576.0,
                   heap.arena / 1048576.0, g_skid_mark_bytes / 1048576.0);
        }
        // Only whole seconds of racing: the second that ends on the race's first frame still holds the loading.
        if (g_race.running && second_start >= g_race.start && fps < g_race.slowest_second)
            g_race.slowest_second = fps;
        // Test builds (STK_ARGS=--xodk-log-audio-level): the loudest sample the mixer sent out in that second.
        if (testFlag("log-audio-level"))
            printf("STK: audio peak %.3f\n", XboxAudio::takePeakLevel());
        fflush(stdout);
        XboxRunLog::flush();
        frames         = 0;
        worst_frame_ms = 0;
        lowest_free    = free;
        second_start   = now;
    }
}   // frameShown

}   // namespace XboxPlatform
