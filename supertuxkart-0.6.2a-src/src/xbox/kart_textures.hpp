// SuperTuxKart for XODK: only the racing karts' textures stay in memory during a race.
//
// STK loads every kart at start (the kart-selection screen turns each one in 3D). On the Xbox the textures of the
// karts that are not in a race are freed when the race loads (World::init, before the track) and loaded again when
// the kart-selection screen opens. Only textures from the karts' own folders are freed; models, physics sizes and
// icons stay as they are. PORT_NOTES.md, memory budget.

#ifndef HEADER_XODK_KART_TEXTURES_HPP
#define HEADER_XODK_KART_TEXTURES_HPP

#ifdef XODK

#include <string>
#include <vector>

namespace XboxKartTextures
{
    /** Frees the textures that only karts not named in racing_karts (kart idents) use. */
    void keepOnly(const std::vector<std::string> &racing_karts);
    /** Loads every freed kart texture again. */
    void restoreAll();
    /** Test builds (--xodk-kart-texture-test): a few seconds into a race, reload the freed textures and free them
     *  again, as the kart-selection screen and the next race would. Called once a frame. */
    void testCycle(float dt);
}

#endif
#endif
