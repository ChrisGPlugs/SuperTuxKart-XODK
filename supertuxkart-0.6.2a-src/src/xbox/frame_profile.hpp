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

    /** The logic part's pieces (World::update and what it calls), timed exclusively: a nested piece pauses the one
     *  around it, so the pieces add up; "rest" in the output is the logic time outside all of them. */
    enum Piece
    {
        PHYSICS,  // Physics::update: Bullet's steps (the vehicles' wheel raycasts with them) and collision handling
        AI,       // DefaultRobot::update without the kart's own update: the AI's decisions
        KARTS,    // Kart::update (all karts) without the pieces below
        TERRAIN,  // Track::getTerrainInfo: the ray down to the ground under a kart, with its material
        SECTORS,  // Track::findRoadSector's search of every driveline sector (a kart left its sector)
        ITEMS,    // the projectile and item managers
        // Inside a Bullet step (btDiscreteDynamicsWorld::internalSingleStepSimulation); "physics" keeps the rest:
        COLLIDE,  // collision detection (broadphase and the shapes' contacts) and the simulation islands
        SOLVE,    // the constraint solver (contacts), with STK's collision list (Physics::solveGroup)
        VEHICLES, // the vehicles' update: each wheel's raycast and suspension
        // Inside btCollisionWorld::rayTest (wheels and ground rays), by the shape a ray is tested against:
        RAY_MESH, // a triangle mesh (the track)
        RAY_SHAPE,// any other shape (the karts' chassis)
        PIECES
    };
    /** Times its piece from construction to destruction. */
    class Scope
    {
    public:
        explicit Scope(Piece piece);
        ~Scope();
    private:
        int m_parent;
    };
    /** A ray walked NODES nodes of a mesh's tree and tested TRIANGLES triangles (btOptimizedBvh). */
    void noteBvhWalk(int nodes, int triangles);
    /** A ray was tested against a triangle mesh (MESH) or another shape. */
    void noteRayTest(bool mesh);
    /** Bullet took STEPS internal steps this frame. */
    void notePhysicsSteps(int steps);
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
    /** The GPU's time (GL timer queries, read a few frames later; a console only: xemu's are 0). gpuFrameEnd before the
     *  frame's flush and swap, gpuFrameBegin after them. */
    void gpuFrameEnd();
    void gpuFrameBegin();
    /** The per-second line, from the frames since the last one. */
    void printSecond();
    /** The race's line, with its summary. */
    void printRace();
}

#define XODK_PROFILE_LAP(part) XboxProfile::lap(XboxProfile::part)
#define XODK_PROFILE_PIECE(piece) XboxProfile::Scope xodk_profile_scope(XboxProfile::piece)

#else

#define XODK_PROFILE_LAP(part)
#define XODK_PROFILE_PIECE(piece)

#endif

#endif
