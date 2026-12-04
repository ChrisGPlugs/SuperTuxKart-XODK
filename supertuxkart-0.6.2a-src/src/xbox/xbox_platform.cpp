// SuperTuxKart for XODK: paths and serial markers (xbox_platform.hpp).

#include "xbox/xbox_platform.hpp"

#include <xodk/console/saves.hpp>
#include <xodk/runtime/memory.hpp>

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

void logStage(const char *name)
{
    if (std::strcmp(name, "BOOT") == 0)
        printf("STK: BOOT: free %.1f MB of %.1f MB\n", freeMegabytes(),
               xodk::runtime::memory::GetTotalMemoryBytes() / (1024.0f * 1024.0f));
    else
        printf("STK: stage %s: free %.1f MB, at %.1f s\n", name, freeMegabytes(), SDL_GetTicks() / 1000.0);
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
        fflush(stdout);
        frames = 0;
        second_start = now;
    }
}   // frameShown

}   // namespace XboxPlatform
