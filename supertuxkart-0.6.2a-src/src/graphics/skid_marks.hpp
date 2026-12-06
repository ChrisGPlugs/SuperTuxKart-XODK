//  $Id: skid_marks.hpp 2840 2009-01-06 00:20:23Z hikerstk $
//
//  SuperTuxKart - a fun racing game with go-kart
//  Copyright (C) 2004 Ingo Ruhnke <grumbel@gmx.de>
//
//  This program is free software; you can redistribute it and/or
//  modify it under the terms of the GNU General Public License
//  as published by the Free Software Foundation; either version 3
//  of the License, or (at your option) any later version.
//
//  This program is distributed in the hope that it will be useful,
//  but WITHOUT ANY WARRANTY; without even the implied warranty of
//  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
//  GNU General Public License for more details.
//
//  You should have received a copy of the GNU General Public License
//  along with this program; if not, write to the Free Software
//  Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA  02111-1307, USA.

#ifndef HEADER_SKID_MARK_HPP
#define HEADER_SKID_MARK_HPP

#include <vector>
#define _WINSOCKAPI_
#include <plib/ssg.h>

#include "utils/vec3.hpp"

class Coord;
class Kart;
#ifdef XODK
class SkidMarksLeaf;
#endif

/** This class is responsible for drawing skid marks for a kart. */
class SkidMarks
{
private:
                 /** Reference to the kart to which these skidmarks belong. */
    const Kart  &m_kart;
                 /** True if the kart was skidding in the previous frame. */
    bool         m_skid_marking;
                 /** Reduce effect of Z-fighting. */
    float        m_width;
                 /** Index of current (last added) skid mark quad. */
    int          m_current;

                /** Initial alpha value. */
    static const float m_start_alpha;

    class SkidMarkQuads : public ssgVtxTable
    {
        /** Used to move skid marks at the same location slightly on
         *  top of each other to avoid a 'wobbling' effect when sometines
         *  the first and sometimes the 2nd one is drawn on top
         */
        float m_z_offset;
        /** Fade out = alpha value. */
        float m_fade_out;
        /** For culling, we need the overall radius of the skid marks. We
         *  approximate this by maintaining an axis-aligned boundary box. */
        Vec3        m_aabb_min, m_aabb_max;
    public:
            SkidMarkQuads (const Vec3 &left, const Vec3 &right, 
                           ssgSimpleState *state, float z_offset);
        void recalcBSphere();
        void add          (const Vec3 &left,
                           const Vec3 &right);
#ifdef XODK
        /** As fade; true when the alpha changed (the drawn copy must be rebuilt). */
        bool fade         (float f);
#else
        void fade         (float f);
#endif
    };  // SkidMarkQuads

    /** Two skidmark objects for the left and right wheel. */
    std::vector <SkidMarkQuads *> m_left, m_right;
    /** The state for colour etc. */
    ssgSimpleState               *m_skid_state;
    static float m_avoid_z_fighting;
#ifdef XODK
    // The Xbox: each skid mark was a leaf of its own in the scene, one draw each, up to 2 x max-skidmarks a kart (800
    // draws with 4 karts late in a race). They are drawn as two leaves a kart instead (PORT_NOTES.md, Phase 4: skid
    // marks): the finished marks in one, kept in a vertex buffer, and the marks being laid in the other. The
    // SkidMarkQuads keep the marks' vertices and alphas and fade as upstream's, but are no longer in the scene.
    friend class SkidMarksLeaf;
    SkidMarksLeaf *m_finished_leaf;   // in a vertex buffer
    SkidMarksLeaf *m_active_leaf;     // drawn from its array
    bool           m_finished_dirty;  // a finished mark changed (faded, added or replaced)
    float          m_rebuild_wait;    // time before a fade may rebuild the finished marks again
    void         rebuildFinished();
    void         rebuildActive();
#endif
public:
         SkidMarks(const Kart& kart, float width=0.2f);
        ~SkidMarks();
    void update  (float dt); 
    void reset();
};   // SkidMarks

#endif

/* EOF */
