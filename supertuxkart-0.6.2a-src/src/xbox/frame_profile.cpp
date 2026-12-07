// SuperTuxKart for XODK: where a race frame's time goes (frame_profile.hpp).

#include "xbox/frame_profile.hpp"

#include <xodk/graphics/gpu.hpp>
#include <plib/ssg.h>

#include <GL/gl.h>
#include <GL/glext.h>

#include <cstdio>
#include <cstring>

namespace XboxProfile
{

namespace
{
    const double CYCLES_PER_MS = 733333.0;      // the console's 733 MHz Pentium III
    const char  *NAMES[PARTS]  = {"input", "logic", "scene", "hud", "sound", "swap", "other"};
    const char  *PIECE_NAMES[PIECES] = {"physics", "ai", "karts", "terrain", "sectors", "items",
                                        "collide", "solve", "vehicles", "ray-mesh", "ray-shape"};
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
        // The logic part's pieces (Scope), and Bullet's internal steps.
        uint64_t piece_cycles[PIECES];
        uint64_t physics_steps;
        uint64_t mesh_rays, shape_rays, bvh_nodes, bvh_triangles;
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
            for (int i = 0; i < PIECES; i++)
                piece_cycles[i] += t.piece_cycles[i];
            physics_steps += t.physics_steps;
            mesh_rays     += t.mesh_rays;
            shape_rays    += t.shape_rays;
            bvh_nodes     += t.bvh_nodes;
            bvh_triangles += t.bvh_triangles;
        }
    };

    Times    g_frame, g_second, g_race;
    uint64_t g_last_tsc = 0, g_last_wait = 0, g_last_words = 0;
    uint64_t g_sound_loads = 0, g_sound_load_cycles = 0;
    uint64_t g_slow_by_part[PARTS];
    uint64_t g_slow_frames = 0;
    int      g_slow_reports = 0;
    bool     g_race_on = false;
    // The piece being timed (-1: none) and since when.
    int      g_piece = -1;
    uint64_t g_piece_start = 0;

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
            if (p == LOGIC && used < size)
            {
                uint64_t pieces = 0;
                for (int k = 0; k < PIECES; k++)
                    pieces += t.piece_cycles[k];
                used += snprintf(buffer + used, size - used, " [");
                for (int k = 0; k < PIECES && used < size; k++)
                {
                    used += snprintf(buffer + used, size - used, "%s %.1f ", PIECE_NAMES[k], ms(t.piece_cycles[k]) / frames);
                    if (k == PHYSICS && used < size)
                        used += snprintf(buffer + used, size - used, "(steps %.2f) ", t.physics_steps / frames);
                    if (k == RAY_MESH && used < size)
                        used += snprintf(buffer + used, size - used, "(rays %.0f) (nodes %.0f) (tris %.0f) ", t.mesh_rays / frames,
                                         t.bvh_nodes / frames, t.bvh_triangles / frames);
                    if (k == RAY_SHAPE && used < size)
                        used += snprintf(buffer + used, size - used, "(rays %.0f) ", t.shape_rays / frames);
                }
                if (used < size)
                    used += snprintf(buffer + used, size - used, "rest %.1f]",
                                     ms(t.cycles[LOGIC] > pieces ? t.cycles[LOGIC] - pieces : 0) / frames);
            }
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

Scope::Scope(Piece piece)
{
    const uint64_t now = readCycles();
    if (g_piece >= 0)
        g_frame.piece_cycles[g_piece] += now - g_piece_start;
    m_parent      = g_piece;
    g_piece       = piece;
    g_piece_start = now;
}   // Scope

Scope::~Scope()
{
    const uint64_t now = readCycles();
    g_frame.piece_cycles[g_piece] += now - g_piece_start;
    g_piece       = m_parent;
    g_piece_start = now;
}   // ~Scope

void noteBvhWalk(int nodes, int triangles)
{
    g_frame.bvh_nodes     += nodes;
    g_frame.bvh_triangles += triangles;
}   // noteBvhWalk

void noteRayTest(bool mesh)
{
    if (mesh) g_frame.mesh_rays++;
    else      g_frame.shape_rays++;
}   // noteRayTest

void notePhysicsSteps(int steps)
{
    g_frame.physics_steps += steps;
}   // notePhysicsSteps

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
        char parts[640], draws[128];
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

namespace
{
    /** GPU time by GL queries, in a ring so that each is read a few frames after it was made (never waiting):
     *  - elapsed: GL_TIME_ELAPSED from the previous swap to this frame's end of drawing. It counts any time the GPU
     *    waited for the CPU's next draws too, so alone it says little when the CPU is the slower one.
     *  - lag: how long after the CPU had sent the frame's last draw the GPU finished it (a GL_TIMESTAMP query against
     *    the GPU's clock read when it was made). Near 0: the GPU keeps up (the CPU bounds the frame); large: the GPU
     *    bounds it. */
    const int GPU_SLOTS = 4;
    struct GpuSlot { GLuint elapsed, done; GLint64 sent; bool pending; };
    GpuSlot  g_gpu[GPU_SLOTS];
    int      g_gpu_slot     = 0;
    bool     g_gpu_ready    = false;    // queries made
    bool     g_gpu_timing   = false;    // a GL_TIME_ELAPSED query is open
    /** Sums of finished frames, for the second's line and the race's. */
    struct GpuSums
    {
        double elapsed_ms, lag_ms, worst_lag_ms;
        uint64_t frames;
        void clear() { elapsed_ms = lag_ms = worst_lag_ms = 0.0; frames = 0; }
        void add(double elapsed, double lag)
        {
            elapsed_ms += elapsed; lag_ms += lag; frames++;
            if (lag > worst_lag_ms) worst_lag_ms = lag;
        }
    };
    GpuSums  g_gpu_second, g_gpu_race;

    /** Reads the slots whose answers have come. */
    void collectGpu()
    {
        for (int i = 0; i < GPU_SLOTS; i++)
        {
            GpuSlot &slot = g_gpu[i];
            if (!slot.pending) continue;
            GLuint available = 0;
            glGetQueryObjectuiv(slot.done, GL_QUERY_RESULT_AVAILABLE, &available);
            if (!available) continue;
            glGetQueryObjectuiv(slot.elapsed, GL_QUERY_RESULT_AVAILABLE, &available);
            if (!available) continue;
            GLuint64 elapsed = 0, done = 0;
            glGetQueryObjectui64v(slot.elapsed, GL_QUERY_RESULT, &elapsed);
            glGetQueryObjectui64v(slot.done, GL_QUERY_RESULT, &done);
            slot.pending = false;
            const double lag = done > (GLuint64)slot.sent ? (double)(done - (GLuint64)slot.sent) / 1e6 : 0.0;
            if (g_race_on)
            {
                g_gpu_second.add(elapsed / 1e6, lag);
                g_gpu_race.add(elapsed / 1e6, lag);
            }
        }
    }

    /** "; gpu 12.3 ms a frame, done 0.4 ms after the CPU (most 2.1)", or nothing without answers. */
    void describeGpu(const GpuSums &sums, char *out, size_t size)
    {
        out[0] = 0;
        if (sums.frames == 0) return;
        snprintf(out, size, "; gpu %.1f ms a frame, done %.1f ms after the CPU (most %.1f)",
                 sums.elapsed_ms / sums.frames, sums.lag_ms / sums.frames, sums.worst_lag_ms);
    }
}

void gpuFrameEnd()
{
    if (!g_gpu_timing) return;
    GpuSlot &slot = g_gpu[g_gpu_slot];
    glEndQuery(GL_TIME_ELAPSED);
    glQueryCounter(slot.done, GL_TIMESTAMP);
    glGetInteger64v(GL_TIMESTAMP, &slot.sent);
    slot.pending = true;
    g_gpu_timing = false;
    g_gpu_slot = (g_gpu_slot + 1) % GPU_SLOTS;
    collectGpu();
}   // gpuFrameEnd

void gpuFrameBegin()
{
    if (!g_gpu_ready)
    {
        g_gpu_ready = true;
        for (int i = 0; i < GPU_SLOTS; i++)
        {
            glGenQueries(1, &g_gpu[i].elapsed);
            glGenQueries(1, &g_gpu[i].done);
            g_gpu[i].pending = false;
        }
        g_gpu_second.clear();
        g_gpu_race.clear();
    }
    // A slot still waiting for its answer is skipped this frame rather than waited for.
    if (g_gpu[g_gpu_slot].pending) return;
    glBeginQuery(GL_TIME_ELAPSED, g_gpu[g_gpu_slot].elapsed);
    g_gpu_timing = true;
}   // gpuFrameBegin

void printSecond()
{
    g_slow_reports = 0;
    if (!g_race_on || g_second.frames == 0) return;
    char parts[640], draws[128];
    describe(g_second, parts, sizeof(parts));
    describeDraws(g_second, draws, sizeof(draws));
    char gpu[96];
    describeGpu(g_gpu_second, gpu, sizeof(gpu));
    printf("STK: frame parts: %s ms; push buffer %.0f KB a frame; %s%s\n", parts,
           g_second.words * 4 / 1024.0 / g_second.frames, draws, gpu);
    g_second.clear();
    g_gpu_second.clear();
}   // printSecond

void printRace()
{
    if (!g_race_on) return;
    g_race_on = false;
    if (g_race.frames == 0) return;
    char parts[640], draws[128];
    describe(g_race, parts, sizeof(parts));
    describeDraws(g_race, draws, sizeof(draws));
    char slow[160] = "";
    size_t used = 0;
    for (int i = 0; i < PARTS && used < sizeof(slow); i++)
        if (g_slow_by_part[ORDER[i]])
            used += snprintf(slow + used, sizeof(slow) - used, "%s%s %u", used ? ", " : "", NAMES[ORDER[i]],
                             (unsigned)g_slow_by_part[ORDER[i]]);
    char gpu[96];
    describeGpu(g_gpu_race, gpu, sizeof(gpu));
    printf("STK: race parts: %s ms a frame; push buffer %.0f KB a frame; %s; frames over 33 ms by largest part: %s%s\n",
           parts, g_race.words * 4 / 1024.0 / g_race.frames, draws, g_slow_frames ? slow : "none", gpu);
    g_gpu_race.clear();
}   // printRace

}   // namespace XboxProfile
