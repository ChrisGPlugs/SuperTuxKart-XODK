// SuperTuxKart for XODK: where a race frame's time goes (frame_profile.hpp).

#include "xbox/frame_profile.hpp"

#include <xodk/graphics/gpu.hpp>
#include <plib/ssg.h>

#include <cstdio>
#include <cstring>

namespace XboxProfile
{

namespace
{
    const double CYCLES_PER_MS = 733333.0;      // the console's 733 MHz Pentium III
    const char  *NAMES[PARTS]  = {"input", "logic", "scene", "hud", "sound", "swap", "other"};
    // The order of the printed parts: the main loop's, the swap last.
    const Part   ORDER[PARTS]  = {INPUT, LOGIC, SCENE, HUD, SOUND, OTHER, SWAP};
    const float  SLOW_FRAME_MS = 50.0f;
    const int    SLOW_REPORTS_A_SECOND = 3;

    /** Cycles and GPU wait cycles by part, and push buffer words. */
    struct Times
    {
        uint64_t cycles[PARTS];
        uint64_t gpu_wait[PARTS];
        uint64_t words;
        uint64_t frames;
        // The scene graph's draws (ssgXodkStatistics): leaves drawn, of them translucent, texture binds, spheres
        // tested, and the cycles in the leaves' draws and in ssgCullAndDraw as a whole.
        uint64_t leaves, translucent, binds, cull_tests, draw_cycles, graph_cycles;
        void clear() { memset(this, 0, sizeof(*this)); }
        void add(const Times &t)
        {
            for (int i = 0; i < PARTS; i++)
            {
                cycles[i]   += t.cycles[i];
                gpu_wait[i] += t.gpu_wait[i];
            }
            words  += t.words;
            frames += t.frames;
            leaves       += t.leaves;
            translucent  += t.translucent;
            binds        += t.binds;
            cull_tests   += t.cull_tests;
            draw_cycles  += t.draw_cycles;
            graph_cycles += t.graph_cycles;
        }
    };

    Times    g_frame, g_second, g_race;
    uint64_t g_last_tsc = 0, g_last_wait = 0, g_last_words = 0;
    uint64_t g_sound_loads = 0, g_sound_load_cycles = 0;
    uint64_t g_slow_by_part[PARTS];
    uint64_t g_slow_frames = 0;
    int      g_slow_reports = 0;
    bool     g_race_on = false;

    double ms(uint64_t cycles) { return cycles / CYCLES_PER_MS; }

    /** "logic 6.1 scene 9.8 (gpu 3.0) ..." for TIMES, averaged over its frames, into BUFFER. */
    void describe(const Times &t, char *buffer, size_t size)
    {
        const double frames = t.frames ? (double)t.frames : 1.0;
        size_t used = 0;
        for (int i = 0; i < PARTS && used < size; i++)
        {
            const Part p = ORDER[i];
            used += snprintf(buffer + used, size - used, "%s%s %.1f", i ? " " : "", NAMES[p], ms(t.cycles[p]) / frames);
            if (t.gpu_wait[p] && used < size)
                used += snprintf(buffer + used, size - used, " (gpu %.1f)", ms(t.gpu_wait[p]) / frames);
            if (p == SCENE && used < size)
                used += snprintf(buffer + used, size - used, " [tree %.1f draws %.1f rest %.1f]",
                                 ms(t.graph_cycles - t.draw_cycles) / frames, ms(t.draw_cycles) / frames,
                                 ms(t.cycles[SCENE] - t.graph_cycles) / frames);
        }
    }

    /** "draws 812 (40 translucent), texture binds 230, spheres tested 1900" a frame, for TIMES, into BUFFER. */
    void describeDraws(const Times &t, char *buffer, size_t size)
    {
        const double frames = t.frames ? (double)t.frames : 1.0;
        snprintf(buffer, size, "draws %.0f (%.0f translucent), texture binds %.0f, spheres tested %.0f a frame",
                 t.leaves / frames, t.translucent / frames, t.binds / frames, t.cull_tests / frames);
    }

    /** Moves the scene graph's statistics since the last call into the frame's. */
    void takeSceneStatistics()
    {
        g_frame.leaves       = ssgXodkStatistics.leaves;
        g_frame.translucent  = ssgXodkStatistics.translucent_leaves;
        g_frame.binds        = ssgXodkStatistics.texture_binds;
        g_frame.cull_tests   = ssgXodkStatistics.cull_tests;
        g_frame.draw_cycles  = ssgXodkStatistics.draw_cycles;
        g_frame.graph_cycles = ssgXodkStatistics.graph_cycles;
        memset(&ssgXodkStatistics, 0, sizeof(ssgXodkStatistics));
    }

    uint64_t readCycles() { return __builtin_ia32_rdtsc(); }
}

void lap(Part part)
{
    const uint64_t now = readCycles();
    const xodk::graphics::gpu::PushBufferStatistics stats = xodk::graphics::gpu::GetPushBufferStatistics();
    if (g_last_tsc)
    {
        g_frame.cycles[part]   += now - g_last_tsc;
        g_frame.gpu_wait[part] += stats.waitCycles - g_last_wait;
        g_frame.words          += stats.words - g_last_words;
    }
    g_last_tsc   = now;
    g_last_wait  = stats.waitCycles;
    g_last_words = stats.words;
}   // lap

void noteSoundLoad(uint64_t cycles)
{
    g_sound_loads++;
    g_sound_load_cycles += cycles;
}   // noteSoundLoad

void raceStart()
{
    g_second.clear();
    g_race.clear();
    g_frame.clear();
    memset(&ssgXodkStatistics, 0, sizeof(ssgXodkStatistics));   // not the loading's draws
    memset(g_slow_by_part, 0, sizeof(g_slow_by_part));
    g_slow_frames = 0;
    g_sound_loads = g_sound_load_cycles = 0;
    g_race_on = true;
}   // raceStart

void raceFrame(float frame_ms)
{
    g_frame.frames = 1;
    takeSceneStatistics();
    if (frame_ms > 1000.0f / 30.0f)
    {
        // Which part was largest; the swap counts too (the GPU finishing, or the frame just missing a blank).
        int largest = 0;
        for (int i = 1; i < PARTS; i++)
            if (g_frame.cycles[i] > g_frame.cycles[largest]) largest = i;
        g_slow_by_part[largest]++;
        g_slow_frames++;
    }
    if (frame_ms > SLOW_FRAME_MS && g_slow_reports < SLOW_REPORTS_A_SECOND)
    {
        g_slow_reports++;
        char parts[320], draws[128];
        describe(g_frame, parts, sizeof(parts));
        describeDraws(g_frame, draws, sizeof(draws));
        if (g_sound_loads)
            printf("STK: slow frame %.1f ms: %s; push buffer %.0f KB; %s; %u sounds loaded (%.1f ms)\n", frame_ms, parts,
                   g_frame.words * 4 / 1024.0, draws, (unsigned)g_sound_loads, ms(g_sound_load_cycles));
        else
            printf("STK: slow frame %.1f ms: %s; push buffer %.0f KB; %s\n", frame_ms, parts, g_frame.words * 4 / 1024.0,
                   draws);
    }
    g_second.add(g_frame);
    g_race.add(g_frame);
    g_frame.clear();
    g_sound_loads = g_sound_load_cycles = 0;
}   // raceFrame

void otherFrame()
{
    g_frame.clear();
    memset(&ssgXodkStatistics, 0, sizeof(ssgXodkStatistics));
    g_sound_loads = g_sound_load_cycles = 0;
}   // otherFrame

void printSecond()
{
    g_slow_reports = 0;
    if (!g_race_on || g_second.frames == 0) return;
    char parts[320], draws[128];
    describe(g_second, parts, sizeof(parts));
    describeDraws(g_second, draws, sizeof(draws));
    printf("STK: frame parts: %s ms; push buffer %.0f KB a frame; %s\n", parts,
           g_second.words * 4 / 1024.0 / g_second.frames, draws);
    g_second.clear();
}   // printSecond

void printRace()
{
    if (!g_race_on) return;
    g_race_on = false;
    if (g_race.frames == 0) return;
    char parts[320], draws[128];
    describe(g_race, parts, sizeof(parts));
    describeDraws(g_race, draws, sizeof(draws));
    char slow[160] = "";
    size_t used = 0;
    for (int i = 0; i < PARTS && used < sizeof(slow); i++)
        if (g_slow_by_part[ORDER[i]])
            used += snprintf(slow + used, sizeof(slow) - used, "%s%s %u", used ? ", " : "", NAMES[ORDER[i]],
                             (unsigned)g_slow_by_part[ORDER[i]]);
    printf("STK: race parts: %s ms a frame; push buffer %.0f KB a frame; %s; frames over 33 ms by largest part: %s\n",
           parts, g_race.words * 4 / 1024.0 / g_race.frames, draws, g_slow_frames ? slow : "none");
}   // printRace

}   // namespace XboxProfile
