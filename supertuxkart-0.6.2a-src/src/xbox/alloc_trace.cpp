// SuperTuxKart for XODK: which allocations outlive a race (alloc_trace.hpp).

#include "xbox/alloc_trace.hpp"
#include "stk_args.h"

#if defined(XODK_STK_ARGS)

#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>

namespace
{
    // The live allocations made through operator new: pointer, size, the address new returns to, and the race whose
    // loading came last before it (0: before the first race). Open addressing with linear probing; a full table stops
    // recording (counted).
    struct Entry
    {
        void     *pointer;
        uint32_t  size;
        uint32_t  caller;
        uint32_t  race;
    };
    const uint32_t CAPACITY = 1u << 17;   // 131072 live allocations, 2 MB
    // Made by start() only: a static table took 2 MB from every test build, traced or not, so their memory figures
    // were 2.1 MB short of a release build's (PORT_NOTES.md, "Test builds were 2.1 MB short").
    Entry           *g_entries   = nullptr;
    uint32_t         g_live      = 0;
    uint32_t         g_dropped   = 0;
    uint32_t         g_race      = 0;
    bool             g_on        = false;
    std::atomic_flag g_lock      = ATOMIC_FLAG_INIT;

    struct Lock
    {
        Lock()  { while (g_lock.test_and_set(std::memory_order_acquire)) {} }
        ~Lock() { g_lock.clear(std::memory_order_release); }
    };

    uint32_t slotOf(void *p) { return (uint32_t)(((uintptr_t)p >> 3) * 2654435761u) & (CAPACITY - 1); }

    void add(void *p, size_t size, void *caller)
    {
        Lock lock;
        if (g_live >= CAPACITY * 3 / 4)
        {
            g_dropped++;
            return;
        }
        uint32_t i = slotOf(p);
        while (g_entries[i].pointer) i = (i + 1) & (CAPACITY - 1);
        g_entries[i] = Entry{p, (uint32_t)size, (uint32_t)(uintptr_t)caller, g_race};
        g_live++;
    }

    void remove(void *p)
    {
        Lock lock;
        uint32_t i = slotOf(p);
        while (g_entries[i].pointer && g_entries[i].pointer != p) i = (i + 1) & (CAPACITY - 1);
        if (!g_entries[i].pointer) return;   // made before recording started, or dropped
        // Backward-shift deletion: move later entries of the run into the hole when their home slot allows it.
        uint32_t hole = i;
        for (uint32_t j = (hole + 1) & (CAPACITY - 1); g_entries[j].pointer; j = (j + 1) & (CAPACITY - 1))
        {
            const uint32_t home = slotOf(g_entries[j].pointer);
            const bool between = (hole <= j) ? (hole < home && home <= j) : (hole < home || home <= j);
            if (!between)
            {
                g_entries[hole] = g_entries[j];
                hole = j;
            }
        }
        g_entries[hole].pointer = nullptr;
        g_live--;
    }

    void *allocate(size_t size, void *caller)
    {
        void *p = malloc(size ? size : 1);
        if (p && g_on) add(p, size, caller);
        return p;
    }

    void release(void *p)
    {
        if (!p) return;
        if (g_on) remove(p);
        free(p);
    }
}

void *operator new(size_t size)
{
    void *p = allocate(size, __builtin_return_address(0));
    if (!p) throw std::bad_alloc();
    return p;
}
void *operator new[](size_t size)
{
    void *p = allocate(size, __builtin_return_address(0));
    if (!p) throw std::bad_alloc();
    return p;
}
void *operator new(size_t size, const std::nothrow_t &) noexcept { return allocate(size, __builtin_return_address(0)); }
void *operator new[](size_t size, const std::nothrow_t &) noexcept { return allocate(size, __builtin_return_address(0)); }
void operator delete(void *p) noexcept { release(p); }
void operator delete[](void *p) noexcept { release(p); }
void operator delete(void *p, size_t) noexcept { release(p); }
void operator delete[](void *p, size_t) noexcept { release(p); }
void operator delete(void *p, const std::nothrow_t &) noexcept { release(p); }
void operator delete[](void *p, const std::nothrow_t &) noexcept { release(p); }

namespace XboxAllocTrace
{

void start()
{
    g_entries = static_cast<Entry *>(calloc(CAPACITY, sizeof(Entry)));   // malloc: not through the traced new
    if (!g_entries)
    {
        printf("STK: allocation trace: no memory for its table\n");
        return;
    }
    g_on = true;
    printf("STK: allocation trace on (test build): live allocations by caller are listed as each race loads\n");
}   // start

void raceLoading()
{
    if (!g_on) return;
    struct Caller
    {
        uint32_t address;
        uint32_t count;
        uint64_t bytes;
    };
    const uint32_t CALLERS = 4096;
    static Caller callers[CALLERS];
    memset(callers, 0, sizeof(callers));
    uint64_t total = 0, total_count = 0;
    {
        Lock lock;
        for (uint32_t i = 0; i < CAPACITY; i++)
        {
            const Entry &e = g_entries[i];
            // Made since the last race began loading, and still alive as the next one loads.
            if (!e.pointer || g_race == 0 || e.race != g_race) continue;
            uint32_t c = (e.caller * 2654435761u) & (CALLERS - 1);
            while (callers[c].count && callers[c].address != e.caller) c = (c + 1) & (CALLERS - 1);
            callers[c].address = e.caller;
            callers[c].count++;
            callers[c].bytes += e.size;
            total += e.size;
            total_count++;
        }
        g_race++;
    }
    if (g_race == 1) return;   // the first race: nothing before it to report
    printf("STK: allocation trace: %.2f MB in %u allocations made during race %u are still alive (%u live in all, %u "
           "not recorded)\n", total / 1048576.0, (unsigned)total_count, (unsigned)(g_race - 1), (unsigned)g_live,
           (unsigned)g_dropped);
    for (int n = 0; n < 40; n++)
    {
        uint32_t best = CALLERS;
        for (uint32_t c = 0; c < CALLERS; c++)
            if (callers[c].count && (best == CALLERS || callers[c].bytes > callers[best].bytes)) best = c;
        if (best == CALLERS) break;
        printf("STK: allocation trace: caller 0x%08x: %u allocations, %.1f KB\n", (unsigned)callers[best].address,
               (unsigned)callers[best].count, callers[best].bytes / 1024.0);
        callers[best].count = 0;
    }
}   // raceLoading

}   // namespace XboxAllocTrace

#else

namespace XboxAllocTrace
{
void start() {}
void raceLoading() {}
}

#endif
