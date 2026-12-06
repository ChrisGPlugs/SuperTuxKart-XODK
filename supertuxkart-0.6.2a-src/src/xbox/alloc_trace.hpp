// SuperTuxKart for XODK: which allocations outlive a race (PORT_NOTES.md, Phase 4: memory a race leaves behind).
//
// Test builds only (make STK_ARGS=...): the file then replaces operator new and delete, recording each live
// allocation's size and the address new returns to. With --xodk-trace-allocations, as each race after the first loads,
// the allocations made since the previous race began loading that are still alive are listed by caller, largest first:
//   STK: allocation trace: caller 0x0012abcd: N allocations, K KB
// Symbolise the callers against the build's build/bin/main.exe (llvm-symbolizer). Normal builds leave operator new
// alone, and these do nothing.

#ifndef HEADER_XBOX_ALLOC_TRACE_HPP
#define HEADER_XBOX_ALLOC_TRACE_HPP

namespace XboxAllocTrace
{
    /** Starts recording (after the test flags are read). */
    void start();
    /** A race begins loading: lists what the previous race left, then starts counting this one. */
    void raceLoading();
}

#endif
