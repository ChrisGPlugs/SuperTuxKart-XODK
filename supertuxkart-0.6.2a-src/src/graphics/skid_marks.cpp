//  $Id: skid_marks.cpp 3052 2009-01-27 02:36:37Z hikerstk $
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

#include "graphics/skid_marks.hpp"
#include <algorithm>
#include <cstddef>

#include "scene.hpp"
#include "karts/kart.hpp"
#include "physics/btKart.hpp"
#include "utils/coord.hpp"

#ifdef XODK
//-----------------------------------------------------------------------------
/** The skid marks of one kart as one leaf: triangles with a colour each vertex (each mark's own, its alpha fading),
 *  the normal straight up, no texture: what the marks' own ssgVtxTables drew (ssgVtxTable::draw_geometry, one colour
 *  and one normal each). The finished marks' leaf keeps them only in a vertex buffer, which XODK reads in place (a
 *  display list of them took about 65 ms to make in xemu, each time a mark faded a step): they are built in a scratch
 *  array all karts share, then copied in. The active leaf, changing every frame, draws from its own array.
 *
 *  Memory (PORT_NOTES.md, "Skid marks ran a long race out of memory"): a vertex is 16 bytes (the colour in bytes), and
 *  the buffer keeps its size, doubled when the marks outgrow it, so XODK reuses its memory or replaces it with a block
 *  of the same size. The first version kept a 28-byte copy of every vertex as well and gave the buffer a new size at
 *  each rebuild: 2.5 MB by the end of a 3-lap race on tuxtollway, which ran a 64 MB console out of memory. */
// Bytes the skid marks hold (buffers, the active marks' arrays and the shared scratch), for the memory log line
// (xbox_platform.cpp).
size_t g_skid_mark_bytes = 0;

namespace
{
    struct SkidVertex
    {
        float   x, y, z;
        GLubyte r, g, b, a;
    };
    std::vector<SkidVertex> g_skid_scratch;          // the finished marks being built, one kart at a time
    size_t                  g_skid_scratch_counted = 0;
}

class SkidMarksLeaf : public ssgVtxTable
{
public:
    std::vector<SkidVertex>  m_own;                   // the active marks' vertices
    std::vector<SkidVertex> &m_data;                  // where append writes: the scratch (finished) or m_own (active)
    bool                     m_buffered;
    GLuint                   m_buffer   = 0;
    size_t                   m_capacity = 0;          // the buffer's size in bytes
    int                      m_count    = 0;          // vertices given to the GL
    size_t                   m_counted  = 0;          // bytes counted in g_skid_mark_bytes
    sgVec3                   m_min, m_max;            // their bounds, for culling

    SkidMarksLeaf(ssgSimpleState *state, bool buffered)
        : ssgVtxTable(GL_TRIANGLES, new ssgVertexArray, new ssgNormalArray, new ssgTexCoordArray, new ssgColourArray),
          m_data(buffered ? g_skid_scratch : m_own), m_buffered(buffered)
    {
        setState(state);
        clear();
    }
    virtual ~SkidMarksLeaf()
    {
        g_skid_mark_bytes -= m_counted;
        if (m_buffer) glDeleteBuffers(1, &m_buffer);
    }
    void clear()
    {
        m_data.clear();
        sgSetVec3(m_min, 1e30f, 1e30f, 1e30f);
        sgSetVec3(m_max, -1e30f, -1e30f, -1e30f);
    }
    /** Adds QUADS (a quad strip of one colour) as triangles of the same winding. */
    void append(SkidMarks::SkidMarkQuads *quads)
    {
        const float *colour = quads->getColour(0);
        SkidVertex vertex;
        vertex.r = (GLubyte)(colour[0] * 255.0f + 0.5f);
        vertex.g = (GLubyte)(colour[1] * 255.0f + 0.5f);
        vertex.b = (GLubyte)(colour[2] * 255.0f + 0.5f);
        vertex.a = (GLubyte)(colour[3] * 255.0f + 0.5f);
        for (int v = 0; v + 3 < quads->getNumVertices(); v += 2)
        {
            // The quad strip's quad v0 v1 v3 v2, as two triangles.
            const int order[6] = {v, v + 1, v + 3, v, v + 3, v + 2};
            for (int k : order)
            {
                const float *p = quads->getVertex(k);
                vertex.x = p[0]; vertex.y = p[1]; vertex.z = p[2];
                m_data.push_back(vertex);
                for (int i = 0; i < 3; i++)
                {
                    if (p[i] < m_min[i]) m_min[i] = p[i];
                    if (p[i] > m_max[i]) m_max[i] = p[i];
                }
            }
        }
    }
    /** The vertices appended since clear are what the leaf draws from now on. */
    void commit()
    {
        m_count = (int)m_data.size();
        if (m_buffered && m_count > 0)
        {
            const size_t bytes = m_data.size() * sizeof(SkidVertex);
            if (bytes > m_capacity)
                m_capacity = std::max(bytes, std::max(2 * m_capacity, (size_t)16384));
            if (!m_buffer) glGenBuffers(1, &m_buffer);
            glBindBuffer(GL_ARRAY_BUFFER, m_buffer);
            // The same size each time: XODK reuses the memory when the GPU is done with it, else gives a block of the
            // same size; the data goes into it without a wait.
            glBufferData(GL_ARRAY_BUFFER, m_capacity, NULL, GL_DYNAMIC_DRAW);
            glBufferSubData(GL_ARRAY_BUFFER, 0, bytes, m_data.data());
            glBindBuffer(GL_ARRAY_BUFFER, 0);
        }
        g_skid_mark_bytes -= m_counted;
        m_counted = m_buffered ? m_capacity : m_own.capacity() * sizeof(SkidVertex);
        g_skid_mark_bytes += m_counted;
        if (m_buffered)
        {
            g_skid_mark_bytes -= g_skid_scratch_counted;
            g_skid_scratch_counted = g_skid_scratch.capacity() * sizeof(SkidVertex);
            g_skid_mark_bytes += g_skid_scratch_counted;
        }
        dirtyBSphere();
    }
    /** As ssgVtxTable::recalcBSphere, from the vertices' bounds. */
    virtual void recalcBSphere()
    {
        emptyBSphere();
        bbox.empty();
        if (m_count > 0)
        {
            bbox.extend(m_min);
            bbox.extend(m_max);
        }
        extendBSphere(&bbox);
        dirtyBSphere();   // the parents redo theirs
        bsphere_is_invalid = FALSE;
    }
    virtual void draw_geometry()
    {
        if (m_count == 0) return;
        glNormal3f(0.0f, 0.0f, 1.0f);
        glPushClientAttrib(GL_CLIENT_VERTEX_ARRAY_BIT);
        glEnableClientState(GL_COLOR_ARRAY);
        glEnableClientState(GL_VERTEX_ARRAY);
        const char *base = NULL;
        if (m_buffered) glBindBuffer(GL_ARRAY_BUFFER, m_buffer);
        else base = (const char*)m_own.data();
        glVertexPointer(3, GL_FLOAT, sizeof(SkidVertex), base);
        glColorPointer(4, GL_UNSIGNED_BYTE, sizeof(SkidVertex), base + offsetof(SkidVertex, r));
        glDrawArrays(GL_TRIANGLES, 0, m_count);
        if (m_buffered) glBindBuffer(GL_ARRAY_BUFFER, 0);
        glPopClientAttrib();
    }
};

#endif

float SkidMarks::m_avoid_z_fighting  = 0.0f;
const float SkidMarks::m_start_alpha = 0.5f;

/** Initialises empty skid marks. */
SkidMarks::SkidMarks(const Kart& kart, float width) : m_kart(kart)
{
    m_width        = width;
    m_skid_state   = new ssgSimpleState();
    m_skid_state->ref();
    m_skid_state->enable(GL_BLEND);
    m_skid_state->setMaterial(GL_SPECULAR, 0.0f, 0.0f, 0.0f, 1.0f);
    m_skid_state->setShininess(0.0f);
    m_skid_marking = false;
    m_current      = -1;
#ifdef XODK
    m_finished_leaf = new SkidMarksLeaf(m_skid_state, true);
    m_active_leaf   = new SkidMarksLeaf(m_skid_state, false);
    // Our own reference as well as the scene's: the race's end empties the scene (RaceManager::exit_race,
    // Scene::clear) before it deletes the karts, and ~SkidMarks still uses the leaves (PORT_NOTES.md, "The skid
    // marks wrote to freed memory").
    m_finished_leaf->ref();
    m_active_leaf->ref();
    scene->add(m_finished_leaf);
    scene->add(m_active_leaf);
    m_finished_dirty = false;
    m_rebuild_wait   = 0.0f;
#endif
}   // SkidMark

//-----------------------------------------------------------------------------
/** Removes all skid marks from the scene graph and frees the state. */
SkidMarks::~SkidMarks()
{
    reset();  // remove all skid marks
#ifdef XODK
    scene->remove(m_finished_leaf);
    scene->remove(m_active_leaf);
    ssgDeRefDelete(m_finished_leaf);
    ssgDeRefDelete(m_active_leaf);
#endif
    ssgDeRefDelete(m_skid_state);
}   // ~SkidMarks

//-----------------------------------------------------------------------------
/** Removes all skid marks, called when a race is restarted.
 */
void SkidMarks::reset()
{
    for(unsigned int i=0; i<m_left.size(); i++)
    {
#ifdef XODK
        ssgDeRefDelete(m_left[i]);
        ssgDeRefDelete(m_right[i]);
#else
        scene->remove(m_left[i]);
        scene->remove(m_right[i]);
#endif
    }
    m_left.clear();
    m_right.clear();
    m_skid_marking = false;
    m_current      = -1;
#ifdef XODK
    m_finished_leaf->clear();
    m_finished_leaf->commit();
    m_active_leaf->clear();
    m_active_leaf->commit();
    m_finished_dirty = false;
#endif
}   // reset

//-----------------------------------------------------------------------------
/** Either adds to an existing skid mark quad, or (if the kart is skidding) 
 *  starts a new skid mark quad.
 *  \param dt Time step.
 */
void SkidMarks::update(float dt)
{
    float f = dt/stk_config->m_skid_fadeout_time;
    for(int i=0; i<m_current; i++)
    {
#ifdef XODK
        // Both, then note a change (|| would skip the right one's fade).
        const bool left = m_left[i]->fade(f), right = m_right[i]->fade(f);
        if (left || right) m_finished_dirty = true;
#else
        m_left[i]->fade(f);
        m_right[i]->fade(f);
#endif
    }
#ifdef XODK
    // A fade rebuilds the finished marks at most twice a second (each mark's alpha steps by 0.1 every 6 s), so a
    // step shows up to 0.5 s late.
    m_rebuild_wait -= dt;
    if (m_finished_dirty && m_rebuild_wait <= 0.0f) rebuildFinished();
#endif

    if(m_skid_marking)
    {
        // Get raycast information
        // -----------------------
        const btWheelInfo::RaycastInfo &raycast_right = 
            m_kart.getVehicle()->getWheelInfo(2).m_raycastInfo;
        const btWheelInfo::RaycastInfo raycast_left = 
            m_kart.getVehicle()->getWheelInfo(3).m_raycastInfo;
        Vec3 delta = raycast_right.m_contactPointWS - raycast_left.m_contactPointWS;

        // We were skid marking, but not anymore (either because the 
        // wheels don't touch the ground, or the kart has stopped 
        // skidding). One special case: the physics force both wheels
        // on one axis to touch the ground. If only one wheel touches 
        // the ground, the 2nd one gets the same raycast result -->
        // delta is 0, and the behaviour is undefined. In this case 
        // just stop doing skid marks as well. 
        // ---------------------------------------------------------
        if(!raycast_right.m_isInContact || !m_kart.getControls().m_drift ||
            fabsf(m_kart.getControls().m_steer) < 0.001f                 ||
            delta.length2()<0.0001)
        {
            m_skid_marking = false;
#ifdef XODK
            // The mark is finished: it moves to the finished marks at once.
            rebuildFinished();
            rebuildActive();
#else
            m_left[m_current]->makeDList();
            m_right[m_current]->makeDList();
#endif
            return;
        }

        // We are still skid marking, so add the latest quad
        // -------------------------------------------------        

        delta.normalize();
        delta *= m_width;
        
        m_left [m_current]->add(raycast_left.m_contactPointWS,
                                raycast_left.m_contactPointWS + delta);
        m_right[m_current]->add(raycast_right.m_contactPointWS-delta,
                                raycast_right.m_contactPointWS);
#ifdef XODK
        rebuildActive();
#endif

        return;
    }
    // Currently no skid marking
    // -------------------------
    if((!m_kart.getControls().m_drift) || (fabsf(m_kart.getControls().m_steer) < 0.001f)) return;   // no skidmarking
        
    // not turning enough, don't draw skidmarks if kart is going straight ahead
    // this is even stricter for Ai karts, since they tend to use LOTS of skidding
    const float min_skid_angle = m_kart.isPlayerKart() ? 0.55f : 0.95f;
    if( fabsf(m_kart.getSteerPercent()) < min_skid_angle) return;
    
    // Start new skid marks
    // --------------------
    const btWheelInfo::RaycastInfo &raycast_right = 
        m_kart.getVehicle()->getWheelInfo(2).m_raycastInfo;  
    // No skidmarking if wheels don't have contact
    if(!raycast_right.m_isInContact) return;

    const btWheelInfo::RaycastInfo raycast_left = 
        m_kart.getVehicle()->getWheelInfo(3).m_raycastInfo;

    Vec3 delta = raycast_right.m_contactPointWS - raycast_left.m_contactPointWS;
    // Special case: only one wheel on one axis touches the ground --> physics 
    // set both wheels to touch the same spot --> delta = 0. In this case,
    // don't start skidmarks.
    if(delta.length2()<0.0001) return;
    delta.normalize();
    delta *= m_width;

    m_avoid_z_fighting += 0.001f;
    if(m_avoid_z_fighting>0.01f) m_avoid_z_fighting = 0.0f;

    SkidMarkQuads *smq_left = new SkidMarkQuads(raycast_left.m_contactPointWS,
                                         raycast_left.m_contactPointWS + delta,
                                         m_skid_state, m_avoid_z_fighting);
#ifdef XODK
    smq_left->ref();
#else
    scene->add(smq_left);
#endif

    m_avoid_z_fighting += 0.001f;
    if(m_avoid_z_fighting>0.01f) m_avoid_z_fighting = 0.0f;
    SkidMarkQuads *smq_right = new SkidMarkQuads(raycast_right.m_contactPointWS
                                                  - delta,
                                                  raycast_right.m_contactPointWS,
                                                  m_skid_state,
                                                  m_avoid_z_fighting);
#ifdef XODK
    smq_right->ref();
#else
    scene->add(smq_right);
#endif
    m_current++;
    if(m_current>=stk_config->m_max_skidmarks)
        m_current = 0;
    if(m_current>=(int)m_left.size())
    {
        m_left. push_back(smq_left );
        m_right.push_back(smq_right);
    }
    else
    {
#ifdef XODK
        ssgDeRefDelete(m_left [m_current]);
        ssgDeRefDelete(m_right[m_current]);
        m_finished_dirty = true;   // the oldest mark is gone
#else
        scene->remove(m_left [m_current]);
        scene->remove(m_right[m_current]);
#endif
        m_left [m_current] = smq_left;
        m_right[m_current] = smq_right;
    }


    m_skid_marking = true;
#ifdef XODK
    rebuildActive();
#endif

}   // update

#ifdef XODK
//-----------------------------------------------------------------------------
/** The finished marks, oldest first (the order upstream added them to the scene), into the vertex buffer. */
void SkidMarks::rebuildFinished()
{
    m_finished_leaf->clear();
    const int n = (int)m_left.size();
    for (int k = 1; k <= n; k++)
    {
        const int i = (m_current + k) % n;   // the oldest first; the newest (m_current) last
        if (i == m_current && m_skid_marking) continue;   // still being laid: the active leaf
        m_finished_leaf->append(m_left[i]);
        m_finished_leaf->append(m_right[i]);
    }
    m_finished_leaf->commit();
    m_finished_dirty = false;
    m_rebuild_wait   = 0.5f;
}   // rebuildFinished

//-----------------------------------------------------------------------------
/** The marks being laid (drawn from the array: they change every frame). */
void SkidMarks::rebuildActive()
{
    m_active_leaf->clear();
    if (m_skid_marking && m_current >= 0)
    {
        m_active_leaf->append(m_left[m_current]);
        m_active_leaf->append(m_right[m_current]);
    }
    m_active_leaf->commit();
}   // rebuildActive
#endif

//=============================================================================
SkidMarks::SkidMarkQuads::SkidMarkQuads(const Vec3 &left, const Vec3 &right,
                                        ssgSimpleState *state, float z_offset)
        : ssgVtxTable(GL_QUAD_STRIP,
                      new ssgVertexArray,
                      new ssgNormalArray,
                      new ssgTexCoordArray,
                      new ssgColourArray )
{
    m_z_offset = z_offset;
    m_fade_out = 0.0f;
    // If only one colours and/or normal is specified, it is used for
    // all fertices in the table.
    sgVec4 colour;
    sgSetVec4(colour, 0.00f, 0.00f, 0.00f, SkidMarks::m_start_alpha);
    colours->add(colour);
    sgVec3 normal;
    sgSetVec3(normal, 0, 0, 1);
    normals->add(normal);
    
    setState(state);
    m_aabb_min = Vec3(10000);
    m_aabb_max = Vec3(-10000);
    add(left, right);
}   // SkidMarkQuads


//-----------------------------------------------------------------------------
/** Fades the current skid marks. 
 *  \param f fade factor.
 */
#ifdef XODK
bool SkidMarks::SkidMarkQuads::fade(float f)
#else
void SkidMarks::SkidMarkQuads::fade(float f)
#endif
{
    m_fade_out += f;
    // Only actually change the alpha value every 0.1. Otherwise we can't use
    // display lists, which makes skid marks too slow
    if(m_fade_out>0.1f)
    {
        float *c=colours->get(0);
        c[3] -= m_fade_out;
        if(c[3]<0.0f) c[3]=0.0f;
#ifdef XODK
        m_fade_out = 0.0f;
        return true;   // SkidMarks redraws it (not in the scene, so no display list of its own)
#else
        makeDList();
        m_fade_out = 0.0f;
#endif
    }
#ifdef XODK
    return false;
#endif
}   // fade

//-----------------------------------------------------------------------------
void SkidMarks::SkidMarkQuads::recalcBSphere()
{
    Vec3 diff = m_aabb_max - m_aabb_min;
    bsphere.setRadius(diff.length()*0.5f);
    Vec3 center = (m_aabb_min + m_aabb_max)*0.5f;
    bsphere.setCenter(center.toFloat());
}   // recalcBSphere

//-----------------------------------------------------------------------------
void SkidMarks::SkidMarkQuads::add(const Vec3 &left, const Vec3 &right)
{
    // The skid marks must be raised slightly higher, otherwise it blends
    // too much with the track.
    sgVec3 l;
    sgCopyVec3(l, left.toFloat());
    l[2]+=0.01f+m_z_offset;
    sgVec3 r;
    sgCopyVec3(r, right.toFloat());
    r[2]+=0.01f;
    vertices->add(l);
    vertices->add(r);
    // Adjust the axis-aligned boundary boxes.
    m_aabb_min.min(left);m_aabb_min.min(right);
    m_aabb_max.max(left);m_aabb_max.max(right);

    dirtyBSphere();
}   // add
