// SuperTuxKart for XODK: paths and serial markers (xbox_platform.hpp).

#include "xbox/xbox_platform.hpp"
#include "xbox/audio_mixer.hpp"

#include <xodk/console/saves.hpp>
#include <xodk/runtime/memory.hpp>
#include <xodk/graphics/gpu.hpp>

#include <SDL3/SDL_timer.h>

#include <cstdio>
#include <cstring>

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
    if (std::strcmp(name, "BOOT") == 0)
        printf("STK: BOOT: free %.1f MB of %.1f MB\n", freeMegabytes(),
               xodk::runtime::memory::GetTotalMemoryBytes() / (1024.0f * 1024.0f));
    else
    {
        // The GPU heap (textures, buffers) keeps freed space for its next allocations and gives memory back to the
        // system only in whole 1 MB regions, so "free" alone does not show texture memory that was freed.
        xodk::graphics::gpu::MemoryStatistics gpu = xodk::graphics::gpu::GetMemoryStatistics();
        printf("STK: stage %s: free %.1f MB, GPU heap %.1f of %.1f MB used, at %.1f s\n", name, freeMegabytes(),
               gpu.usedBytes / 1048576.0, gpu.reservedBytes / 1048576.0, SDL_GetTicks() / 1000.0);
    }
    fflush(stdout);
}   // logStage

void frameShown(bool main_menu_active)
{
    static bool ready = false;
    static Uint64 second_start = 0;
    static int frames = 0;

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
        second_start = now;
        return;
    }
    frames++;
    if (now - second_start >= 1000)
    {
        float seconds = (now - second_start) / 1000.0f;
        printf("STK: fps %.1f frame %.1f ms free %.1f MB\n", frames / seconds, 1000.0f * seconds / frames,
               freeMegabytes());
        // Test builds (STK_ARGS=--xodk-log-audio-level): the loudest sample the mixer sent out in that second.
        if (testFlag("log-audio-level"))
            printf("STK: audio peak %.3f\n", XboxAudio::takePeakLevel());
        fflush(stdout);
        frames = 0;
        second_start = now;
    }
}   // frameShown

}   // namespace XboxPlatform
