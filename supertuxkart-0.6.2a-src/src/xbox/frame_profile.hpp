// SuperTuxKart for XODK: where a race frame's time goes (PORT_NOTES.md, Phase 4).
//
// The main loop marks the end of each part of a frame with XODK_PROFILE_LAP; the time since the previous mark, read
// from the processor's cycle counter, goes to that part, and so does the part's wait for push buffer room (GPU time:
// the GPU is behind). Its lines, during races only:
//   STK: frame parts: ...       once a second: each part's average time a frame, and the push buffer a frame
//   STK: slow frame: ...        a frame over 50 ms (at most 3 a second): its parts, and sounds loaded during it
//   STK: race parts: ...        with the race summary: the race's averages, and the largest part of each frame over
//                               33 ms
// The scene's time is split as [tree T draws D rest R]: walking and culling PLIB's scene graph, the leaves' draws (their
// state, callbacks and the GL draw), and the rest of Scene::draw (cameras, clearing). With it: draws (leaves) a frame,
// how many were translucent (drawn last), the texture binds and the bounding spheres tested.
// Elsewhere XODK_PROFILE_LAP does nothing.

#ifndef HEADER_XBOX_FRAME_PROFILE_HPP
#define HEADER_XBOX_FRAME_PROFILE_HPP

#ifdef XODK

#include <cstdint>

namespace XboxProfile
{
    enum Part
    {
        INPUT,    // SDL events and the controllers
        LOGIC,    // World::update: physics, karts, AI, items
        SCENE,    // Scene::draw: the 3D scene (cameras, culling, drawing)
        HUD,      // MenuManager::update: the race HUD, or a menu
        SOUND,    // SoundManager::update
        SWAP,     // glFlush and the swap: the GPU finishing the frame, then the vertical blank
        OTHER,    // the rest: the frame limiter, network calls, history
        PARTS
    };

    /** The time since the previous lap (or the frame's start) goes to PART. */
    void lap(Part part);
    /** A sound was loaded from the disc (XboxAudio::loadSound), taking CYCLES; counted in the frame it happened in. */
    void noteSoundLoad(uint64_t cycles);
    /** The race starts counting at the next frame (XboxPlatform::frameShown). */
    void raceStart();
    /** A race frame was shown, FRAME_MS long. Prints a slow frame's report. */
    void raceFrame(float frame_ms);
    /** A frame outside a counted race: its laps are dropped. */
    void otherFrame();
    /** The per-second line, from the frames since the last one. */
    void printSecond();
    /** The race's line, with its summary. */
    void printRace();
}

#define XODK_PROFILE_LAP(part) XboxProfile::lap(XboxProfile::part)

#else

#define XODK_PROFILE_LAP(part)

#endif

#endif
