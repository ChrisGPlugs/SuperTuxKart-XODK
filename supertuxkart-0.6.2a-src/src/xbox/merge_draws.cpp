// SuperTuxKart for XODK: fewer, larger draws (merge_draws.hpp).

#include "xbox/merge_draws.hpp"
#include "xbox/xbox_platform.hpp"

#include <plib/ssg.h>
#include <SDL3/SDL_timer.h>

#include <algorithm>
#include <cmath>
#include <array>
#include <cstdio>
#include <map>
#include <string>
#include <new>
#include <tuple>
#include <vector>

namespace XboxMergeDraws
{

namespace
{
    const int MAX_VERTICES = 30000;   // ssgIndexArray holds shorts

    /** What must be equal for leaves to draw the same as one: state, draw callbacks, face culling. */
    typedef std::tuple<ssgState*, ssgCallback, ssgCallback, int> Key;

    struct Counts
    {
        int leaves_seen   = 0;
        int leaves_kept   = 0;   // seen but not merged
        int leaves_merged = 0;
        int merged_into   = 0;
        int triangles     = 0;
        int skipped       = 0;   // groups left as they were: not enough memory
    };

    const double MARGIN_BYTES = 2.0 * 1048576;   // left free for whatever loads next

    /** Whether there is memory for LEAVES merged: arrays and indices (about 50 bytes a vertex) and the display list's
     *  copy in GPU memory, with a margin. The originals are freed only afterwards. */
    bool roomFor(const std::vector<ssgVtxTable*> &leaves)
    {
        double bytes = 0;
        for (ssgVtxTable *leaf : leaves)
            bytes += leaf->getNumVertices() * (12.0 + 12.0 + 8.0 + 16.0) + leaf->getNumTriangles() * 6.0;
        return XboxPlatform::freeMegabytes() * 1048576.0 > 2.0 * bytes + MARGIN_BYTES;
    }

    bool isTrianglePrimitive(GLenum type)
    {
        return type == GL_TRIANGLES || type == GL_TRIANGLE_STRIP || type == GL_TRIANGLE_FAN || type == GL_POLYGON ||
               type == GL_QUADS || type == GL_QUAD_STRIP;
    }

    // Why leaves were kept (the merge's log line).
    int g_kept_translucent, g_kept_other;

    /** Whether E is a leaf merge can join: triangles with normals and texture coordinates, a state, no traversal
     *  callbacks, and opaque (or translucent, when TRANSLUCENT). */
    bool isMergeableLeaf(ssgEntity *e, bool translucent = false)
    {
        if (e->getType() != ssgTypeVtxTable() && e->getType() != ssgTypeVtxArray()) return false;
        if (!(e->getTraversalMask() & SSGTRAV_CULL) || e->getTravCallback(SSG_CALLBACK_PRETRAV) ||
            e->getTravCallback(SSG_CALLBACK_POSTTRAV))
            return false;
        ssgVtxTable *leaf = (ssgVtxTable*)e;
        return leaf->hasState() && leaf->isTranslucent() == translucent && isTrianglePrimitive(leaf->getPrimitiveType()) &&
               leaf->getNumVertices() > 0 && leaf->getNumNormals() > 0 && leaf->getNumTexCoords() > 0 &&
               leaf->getNumTriangles() > 0 && leaf->getNumVertices() <= MAX_VERTICES;
    }

    /** LEAF's colour at vertex V as it draws: white without colours, its one colour for every vertex. (PLIB's
     *  getColour reads before the array when there are none.) */
    float *colourOf(ssgVtxTable *leaf, int v)
    {
        static sgVec4 white = {1.0f, 1.0f, 1.0f, 1.0f};
        return leaf->getNumColours() == 0 ? white : leaf->getColour(v);
    }

    /** The vertices LEAF's triangles use, numbered from 0 in first use (REMAP[v]: v's number, or -1 for unused).
     *  PLIB's AC loader gives every leaf of an object the object's whole vertex array, with its own indices. */
    int usedVertices(ssgVtxTable *leaf, std::vector<int> &remap)
    {
        remap.assign(leaf->getNumVertices(), -1);
        int used = 0;
        for (int t = 0; t < leaf->getNumTriangles(); t++)
        {
            short v[3];
            leaf->getTriangle(t, &v[0], &v[1], &v[2]);
            for (int j = 0; j < 3; j++)
                if (remap[v[j]] < 0) remap[v[j]] = used++;
        }
        return used;
    }

    int usedVertices(ssgVtxTable *leaf)
    {
        std::vector<int> remap;
        return usedVertices(leaf, remap);
    }

    /** One indexed leaf of LEAVES[first, last), in their branch's space. One colour or normal stands for every vertex,
     *  and no colours draw white, as ssgVtxTable draws them. */
    ssgVtxArray *buildLeaf(const std::vector<ssgVtxTable*> &leaves, size_t first, size_t last, const Key &key)
    {
        int vertices = 0;
        bool colours = false;
        for (size_t i = first; i < last; i++)
        {
            vertices += leaves[i]->getNumVertices();
            if (leaves[i]->getNumColours() > 0) colours = true;
        }
        ssgVertexArray   *vl = new ssgVertexArray(vertices);
        ssgNormalArray   *nl = new ssgNormalArray(vertices);
        ssgTexCoordArray *tl = new ssgTexCoordArray(vertices);
        ssgColourArray   *cl = colours ? new ssgColourArray(vertices) : NULL;
        ssgIndexArray    *il = new ssgIndexArray();
        for (size_t i = first; i < last; i++)
        {
            ssgVtxTable *leaf = leaves[i];
            const short base = (short)vl->getNum();
            for (int v = 0; v < leaf->getNumVertices(); v++)
            {
                vl->add(leaf->getVertex(v));
                nl->add(leaf->getNormal(v));
                tl->add(leaf->getTexCoord(v));
                if (cl) cl->add(colourOf(leaf, v));
            }
            // getTriangle keeps each strip's and fan's winding, so face culling is unchanged.
            for (int t = 0; t < leaf->getNumTriangles(); t++)
            {
                short a, b, c;
                leaf->getTriangle(t, &a, &b, &c);
                il->add(base + a);
                il->add(base + b);
                il->add(base + c);
            }
        }
        ssgVtxArray *merged = new ssgVtxArray(GL_TRIANGLES, vl, nl, tl, cl, il);
        merged->setState(std::get<0>(key));
        if (std::get<1>(key)) merged->setCallback(SSG_CALLBACK_PREDRAW, std::get<1>(key));
        if (std::get<2>(key)) merged->setCallback(SSG_CALLBACK_POSTDRAW, std::get<2>(key));
        merged->setCullFace(std::get<3>(key));
        return merged;
    }

    /** Joins RUN (consecutive translucent siblings in BRANCH with one key), in its order: each piece of up to
     *  MAX_VERTICES replaces its first leaf, and the rest of its leaves go. */
    void mergeRun(ssgBranch *branch, const std::vector<ssgVtxTable*> &run, Counts &counts)
    {
        if (run.size() < 2)
        {
            counts.leaves_kept += (int)run.size();
            g_kept_translucent += (int)run.size();
            return;
        }
        if (!roomFor(run))
        {
            counts.leaves_kept += (int)run.size();
            g_kept_translucent += (int)run.size();
            counts.skipped++;
            return;
        }
        const Key key(run[0]->getState(), run[0]->getCallback(SSG_CALLBACK_PREDRAW),
                      run[0]->getCallback(SSG_CALLBACK_POSTDRAW), run[0]->getCullFace());
        std::vector<std::pair<size_t, ssgVtxArray*>> built;   // first leaf of each piece, and the piece
        try
        {
            for (size_t first = 0; first < run.size(); )
            {
                size_t last = first;
                int vertices = 0;
                while (last < run.size() && vertices + run[last]->getNumVertices() <= MAX_VERTICES)
                    vertices += run[last++]->getNumVertices();
                built.push_back(std::make_pair(first, buildLeaf(run, first, last, key)));
                first = last;
            }
        }
        catch (const std::bad_alloc &)
        {
            for (auto &piece : built) delete piece.second;
            counts.leaves_kept += (int)run.size();
            g_kept_translucent += (int)run.size();
            counts.skipped++;
            return;
        }
        std::vector<bool> replaced(run.size(), false);
        for (auto &piece : built)
        {
            branch->replaceKid(run[piece.first], piece.second);
            replaced[piece.first] = true;
            counts.merged_into++;
            counts.triangles += piece.second->getNumTriangles();
        }
        for (size_t i = 0; i < run.size(); i++)
            if (!replaced[i]) branch->removeKid(run[i]);
        counts.leaves_merged += (int)run.size();
    }   // mergeRun

    /** Merges the leaves of BRANCH and of every branch under it. */
    void mergeIn(ssgBranch *branch, Counts &counts)
    {
        // Selectors pick kids by number: merging them would change what they show.
        const bool keeps_order = branch->isAKindOf(ssgTypeSelector());
        std::map<Key, std::vector<ssgVtxTable*>> groups;
        // Translucent leaves are drawn after the rest, in the scene's order (PLIB does not sort them): only runs of
        // consecutive translucent siblings that share a key are joined, each where its first leaf was, so the order
        // stays the same. Opaque leaves between them are drawn in the other pass and do not break a run.
        std::vector<std::vector<ssgVtxTable*>> runs(1);
        Key run_key;
        for (int i = 0; i < branch->getNumKids(); i++)
        {
            ssgEntity *kid = branch->getKid(i);
            if (kid->isAKindOf(ssgTypeBranch()))
            {
                mergeIn((ssgBranch*)kid, counts);
                continue;
            }
            if (!kid->isAKindOf(ssgTypeLeaf()))
            {
                if (!runs.back().empty()) runs.emplace_back();
                continue;
            }
            counts.leaves_seen++;
            if (!keeps_order && isMergeableLeaf(kid, true))
            {
                ssgVtxTable *leaf = (ssgVtxTable*)kid;
                const Key key(leaf->getState(), leaf->getCallback(SSG_CALLBACK_PREDRAW),
                              leaf->getCallback(SSG_CALLBACK_POSTDRAW), leaf->getCullFace());
                if (!runs.back().empty() && key != run_key) runs.emplace_back();
                run_key = key;
                runs.back().push_back(leaf);
                continue;
            }
            if (((ssgLeaf*)kid)->isTranslucent() && !runs.back().empty()) runs.emplace_back();
            if (keeps_order || !isMergeableLeaf(kid))
            {
                counts.leaves_kept++;
                if (((ssgLeaf*)kid)->isTranslucent()) g_kept_translucent++;
                else g_kept_other++;
                continue;
            }
            ssgVtxTable *leaf = (ssgVtxTable*)kid;
            groups[Key(leaf->getState(), leaf->getCallback(SSG_CALLBACK_PREDRAW), leaf->getCallback(SSG_CALLBACK_POSTDRAW),
                       leaf->getCullFace())].push_back(leaf);
        }
        for (auto &group : groups)
        {
            const std::vector<ssgVtxTable*> &leaves = group.second;
            if (leaves.size() < 2)
            {
                counts.leaves_kept++;   // nothing to join
                continue;
            }
            if (!roomFor(leaves))
            {
                counts.leaves_kept += (int)leaves.size();
                counts.skipped++;
                continue;
            }
            std::vector<ssgVtxArray*> built;
            try
            {
                for (size_t first = 0; first < leaves.size(); )
                {
                    size_t last = first;
                    int vertices = 0;
                    while (last < leaves.size() && vertices + leaves[last]->getNumVertices() <= MAX_VERTICES)
                        vertices += leaves[last++]->getNumVertices();
                    built.push_back(buildLeaf(leaves, first, last, group.first));
                    first = last;
                }
            }
            catch (const std::bad_alloc &)
            {
                for (ssgVtxArray *leaf : built) delete leaf;
                counts.leaves_kept += (int)leaves.size();
                counts.skipped++;
                continue;
            }
            for (ssgVtxArray *leaf : built)
            {
                branch->addKid(leaf);
                counts.merged_into++;
                counts.triangles += leaf->getNumTriangles();
            }
            counts.leaves_merged += (int)leaves.size();
            for (ssgVtxTable *leaf : leaves)
                branch->removeKid(leaf);
        }
        for (const std::vector<ssgVtxTable*> &run : runs)
            mergeRun(branch, run, counts);
    }
}

void mergeSiblings(ssgEntity *model, const char *name)
{
    if (!model || !model->isAKindOf(ssgTypeBranch())) return;
    Counts counts;
    g_kept_translucent = g_kept_other = 0;
    mergeIn((ssgBranch*)model, counts);
    printf("STK: draws merged in %s: %d leaves into %d (%d triangles); %d of %d leaves kept as they were; %d groups "
           "skipped for memory (kept: %d translucent, %d other)\n", name, counts.leaves_merged, counts.merged_into,
           counts.triangles, counts.leaves_kept, counts.leaves_seen, counts.skipped, g_kept_translucent, g_kept_other);
}   // mergeSiblings

// ---------------------------------------------------------------------------------------------------------------------
// The track's static leaves (mergeTrack).
namespace
{
    const int   TARGET_TRIANGLES = 1000;    // a merged leaf's size: big enough to save draws, small enough to cull
    const float CELL_SIZE        = 100.0f;  // leaves join only within a cell of this size (by their centre)
    const float OVERLAP_MARGIN   = 0.05f;   // boxes this close count as overlapping

    /** Leaves join when this is equal: state, draw callbacks, face culling, whether they have texture coordinates
     *  (untextured leaves are drawn without them), and their one colour if they have one (ssgVtxArray sets it once
     *  for the draw, so the merged leaf keeps one colour, not one per vertex). */
    typedef std::tuple<ssgState*, ssgCallback, ssgCallback, int, bool, std::array<float, 4>> TrackKey;

    std::array<float, 4> oneColourOf(ssgVtxTable *leaf)
    {
        if (leaf->getNumColours() != 1) return {{-1.0f, -1.0f, -1.0f, -1.0f}};   // none, or one per vertex
        const float *c = leaf->getColour(0);
        return {{c[0], c[1], c[2], c[3]}};
    }

    struct Box
    {
        sgVec3 low  = {1e30f, 1e30f, 1e30f};
        sgVec3 high = {-1e30f, -1e30f, -1e30f};
        void extend(const float *p)
        {
            for (int j = 0; j < 3; j++) { low[j] = std::min(low[j], p[j]); high[j] = std::max(high[j], p[j]); }
        }
        void extend(const Box &b) { extend(b.low); extend(b.high); }
        bool overlaps(const Box &b) const
        {
            for (int j = 0; j < 3; j++)
                if (low[j] > b.high[j] + OVERLAP_MARGIN || b.low[j] > high[j] + OVERLAP_MARGIN) return false;
            return true;
        }
    };

    /** Something drawn in the track's opaque pass, in drawing order: a leaf that can join others, or one that stays
     *  where it is (a leaf that cannot join, or a branch the walk does not enter: a moving object, a selector...). */
    struct Item
    {
        ssgEntity   *entity;
        ssgBranch   *parent;
        sgMat4       matrix;     // the parent's transform into the track's space
        Box          box;        // in the track's space
        bool         joinable;
        TrackKey     key;
        int          cell[3];
        int          triangles;
        int          chunk;      // joinable: the chunk it went to
    };

    /** Leaves joined into one, drawn where the first of them was (the others are drawn earlier than they were). */
    struct Chunk
    {
        TrackKey         key;
        std::vector<int> items;      // in drawing order
        int              position;   // the first item's: where the chunk is drawn
        int              triangles = 0, vertices = 0;
        Box              box;
    };

    struct TrackCounts
    {
        int leaves_seen = 0, leaves_kept = 0, leaves_merged = 0, merged_into = 0, triangles = 0, skipped = 0;
        int held_back = 0;   // joins refused because something drawn in between overlaps
    };

    /** An opaque leaf that draws the same joined: triangles, normals, a state, texture coordinates for every vertex
     *  or none (one alone is not drawn as an array, so it is not one for every vertex). */
    bool isMergeableTrackLeaf(ssgEntity *e)
    {
        if (e->getType() != ssgTypeVtxTable() && e->getType() != ssgTypeVtxArray()) return false;
        ssgVtxTable *leaf = (ssgVtxTable*)e;
        const int texcoords = leaf->getNumTexCoords();
        return leaf->hasState() && !leaf->isTranslucent() && isTrianglePrimitive(leaf->getPrimitiveType()) &&
               leaf->getNumVertices() > 0 && leaf->getNumNormals() > 0 && leaf->getNumTriangles() > 0 &&
               leaf->getNumVertices() <= MAX_VERTICES && (texcoords == 0 || texcoords >= leaf->getNumVertices());
    }

    bool isPlainNode(ssgEntity *e)
    {
        return e->getNumParents() == 1 && (e->getTraversalMask() & SSGTRAV_CULL) &&
               !e->getTravCallback(SSG_CALLBACK_PRETRAV) && !e->getTravCallback(SSG_CALLBACK_POSTTRAV);
    }

    /** E's bounding sphere as a box in the track's space (MATRIX: E's parent's transform). */
    Box sphereBox(ssgEntity *e, const sgMat4 matrix)
    {
        Box box;
        sgSphere *sphere = e->getBSphere();
        if (sphere->isEmpty()) return box;
        sgVec3 centre;
        sgXformPnt3(centre, sphere->getCenter(), (float(*)[4])matrix);
        float scale = 0;
        for (int j = 0; j < 3; j++) scale = std::max(scale, sgLengthVec3(matrix[j]));
        const float r = sphere->getRadius() * scale;
        for (int j = 0; j < 3; j++) { box.low[j] = centre[j] - r; box.high[j] = centre[j] + r; }
        return box;
    }

    /** Lists, in drawing order, what the track's opaque pass draws under BRANCH (MATRIX: its transform into the
     *  track's space). The walk goes through plain branches, plain transforms (no user data: moving textures and
     *  physics objects have some) and range selectors that show their one kid everywhere inside the far plane. */
    void collect(ssgBranch *branch, const sgMat4 matrix, float far_plane, std::vector<Item> &items,
                 TrackCounts &counts)
    {
        for (int i = 0; i < branch->getNumKids(); i++)
        {
            ssgEntity *kid = branch->getKid(i);
            const bool plain = isPlainNode(kid);
            Item item;
            item.entity   = kid;
            item.parent   = branch;
            sgCopyMat4(item.matrix, (float(*)[4])matrix);
            item.joinable = false;
            item.chunk    = -1;
            item.triangles = 0;
            if (kid->isAKindOf(ssgTypeLeaf()))
            {
                counts.leaves_seen++;
                ssgLeaf *leaf = (ssgLeaf*)kid;
                if (leaf->isTranslucent()) { counts.leaves_kept++; continue; }   // drawn after the opaque pass
                if (plain && isMergeableTrackLeaf(kid))
                {
                    ssgVtxTable *t = (ssgVtxTable*)kid;
                    item.joinable  = true;
                    item.key       = TrackKey(t->getState(), t->getCallback(SSG_CALLBACK_PREDRAW),
                                              t->getCallback(SSG_CALLBACK_POSTDRAW), t->getCullFace(),
                                              t->getNumTexCoords() > 0, oneColourOf(t));
                    item.triangles = t->getNumTriangles();
                    std::vector<int> remap;
                    usedVertices(t, remap);
                    for (int v = 0; v < t->getNumVertices(); v++)
                        if (remap[v] >= 0)
                        {
                            sgVec3 xyz;
                            sgXformPnt3(xyz, t->getVertex(v), item.matrix);
                            item.box.extend(xyz);
                        }
                    for (int j = 0; j < 3; j++)
                        item.cell[j] = (int)std::floor((item.box.low[j] + item.box.high[j]) * 0.5f / CELL_SIZE);
                }
                else
                    item.box = sphereBox(kid, item.matrix);
                items.push_back(item);
            }
            else if (plain && kid->getType() == ssgTypeTransform() && !kid->getUserData())
            {
                sgMat4 local, combined;
                ((ssgTransform*)kid)->getTransform(local);
                sgCopyMat4(combined, (float(*)[4])matrix);
                sgPreMultMat4(combined, local);
                collect((ssgBranch*)kid, combined, far_plane, items, counts);
            }
            else if (plain && kid->getType() == ssgTypeRangeSelector() && ((ssgBranch*)kid)->getNumKids() == 1 &&
                     ((ssgRangeSelector*)kid)->getRange(0) <= 0.0f &&
                     ((ssgRangeSelector*)kid)->getRange(1) >= far_plane)
                collect((ssgBranch*)kid, matrix, far_plane, items, counts);
            else if (plain && kid->getType() == ssgTypeBranch())
                collect((ssgBranch*)kid, matrix, far_plane, items, counts);
            else
            {
                // Selectors, animations, billboards, moving textures, physics objects: drawn where they are.
                item.box = sphereBox(kid, item.matrix);
                items.push_back(item);
            }
        }
    }

    /** Puts each joinable item in a chunk, in drawing order. An item joins the latest chunk of its key and cell with
     *  room, if nothing drawn between that chunk's place and the item's own overlaps the item: joined, the item is
     *  drawn at the chunk's place, so the order of anything that overlaps is unchanged (coplanar surfaces, such as a
     *  start line on the road, show the one drawn first, as GL_LESS does). */
    void makeChunks(std::vector<Item> &items, std::vector<Chunk> &chunks, TrackCounts &counts)
    {
        for (int i = 0; i < (int)items.size(); i++)
        {
            Item &item = items[i];
            if (!item.joinable) continue;
            const int vertices = item.triangles * 3;   // at most
            int chosen = -1;
            bool held_back = false;
            for (int c = (int)chunks.size() - 1; c >= 0; c--)
            {
                Chunk &chunk = chunks[c];
                if (chunk.key != item.key) continue;
                const Item &first = items[chunk.items[0]];
                if (first.cell[0] != item.cell[0] || first.cell[1] != item.cell[1] || first.cell[2] != item.cell[2])
                    continue;
                if (chunk.triangles + item.triangles > TARGET_TRIANGLES) continue;
                if (chunk.vertices + vertices > MAX_VERTICES) continue;
                // Everything drawn between the chunk's place and the item's: the other items there, and the chunks
                // placed there.
                bool clear = true;
                for (int j = chunk.position + 1; j < i && clear; j++)
                    if (items[j].chunk != c && items[j].box.overlaps(item.box))
                    {
                        // An item already joined to a chunk is drawn at that chunk's place, which is before CHUNK's
                        // when that chunk started earlier.
                        if (items[j].chunk >= 0 && chunks[items[j].chunk].position < chunk.position) continue;
                        clear = false;
                    }
                if (!clear) { held_back = true; continue; }
                chosen = c;
                break;
            }
            if (chosen < 0)
            {
                if (held_back) counts.held_back++;
                Chunk chunk;
                chunk.key      = item.key;
                chunk.position = i;
                chunks.push_back(chunk);
                chosen = (int)chunks.size() - 1;
            }
            Chunk &chunk = chunks[chosen];
            chunk.items.push_back(i);
            chunk.triangles += item.triangles;
            chunk.vertices  += vertices;
            chunk.box.extend(item.box);
            item.chunk = chosen;
        }
    }

    /** A merged track leaf: a display list (GPU memory) made from the merged vertices, which are not kept. (Drawn
     *  from a buffer object instead, some merged leaves did not show in xemu: PORT_NOTES.md.) */
    class MergedLeaf : public ssgVtxTable
    {
    public:
        GLuint   m_list = 0;
        int      m_triangles = 0;
        bool     m_one_colour = false;
        sgVec4   m_colour;
        Box      m_box;

        MergedLeaf() : ssgVtxTable(GL_TRIANGLES, NULL, NULL, NULL, NULL) {}
        virtual ~MergedLeaf() { if (m_list) glDeleteLists(m_list, 1); }
        virtual const char *getTypeName() { return "MergedLeaf"; }
        virtual int getNumTriangles() { return m_triangles; }
        virtual void recalcBSphere()
        {
            emptyBSphere();
            bbox.empty();
            if (m_triangles > 0) { bbox.extend(m_box.low); bbox.extend(m_box.high); }
            extendBSphere(&bbox);
            dirtyBSphere();   // the parents redo theirs
            bsphere_is_invalid = FALSE;
        }
        virtual void draw_geometry()
        {
            // As ssgVtxArray: white without colours, the one colour for the draw.
            if (m_one_colour) glColor4fv(m_colour);
            else              glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
            glCallList(m_list);
        }
    };

    /** CHUNK's items as one MergedLeaf, in the space of the first item's parent. VERTICES and INDICES: scratch, kept
     *  between chunks so main memory does not grow. NULL when the GPU has no memory for it. */
    MergedLeaf *buildMerged(const std::vector<Item> &items, const Chunk &chunk, std::vector<float> &vertices,
                            std::vector<unsigned short> &indices)
    {
        const bool textured = std::get<4>(chunk.key);
        const std::array<float, 4> one_colour = std::get<5>(chunk.key);
        const Item &first = items[chunk.items[0]];
        sgMat4 to_place;   // the track's space into the first item's parent's
        sgInvertMat4(to_place, (float(*)[4])first.matrix);
        vertices.clear();
        indices.clear();
        int count = 0;
        Box box;
        for (int index : chunk.items)
        {
            const Item &item  = items[index];
            ssgVtxTable *leaf = (ssgVtxTable*)item.entity;
            // Normals go through the inverse transpose of each transform, as GL does, and are not normalised: lit
            // under the first item's parent's transform, they are what they were under their own.
            sgMat4 inverse;
            sgInvertMat4(inverse, (float(*)[4])item.matrix);
            std::vector<int> remap;
            const int used = usedVertices(leaf, remap);
            std::vector<int> order(used);
            for (int v = 0; v < leaf->getNumVertices(); v++)
                if (remap[v] >= 0) order[remap[v]] = v;
            for (int v : order)
            {
                sgVec3 world, xyz, normal, n2;
                sgXformPnt3(world, leaf->getVertex(v), (float(*)[4])item.matrix);
                sgXformPnt3(xyz, world, to_place);
                box.extend(xyz);
                const float *n = leaf->getNormal(v);   // one normal: the same for every vertex
                for (int j = 0; j < 3; j++)
                    normal[j] = n[0] * inverse[j][0] + n[1] * inverse[j][1] + n[2] * inverse[j][2];
                for (int j = 0; j < 3; j++)   // the inverse of TO_PLACE is FIRST.matrix
                    n2[j] = normal[0] * first.matrix[j][0] + normal[1] * first.matrix[j][1] +
                            normal[2] * first.matrix[j][2];
                vertices.insert(vertices.end(), xyz, xyz + 3);
                vertices.insert(vertices.end(), n2, n2 + 3);
                if (textured)
                {
                    const float *t = leaf->getTexCoord(v);
                    vertices.push_back(t[0]);
                    vertices.push_back(t[1]);
                }
            }
            for (int t = 0; t < leaf->getNumTriangles(); t++)
            {
                short a, b, c;
                leaf->getTriangle(t, &a, &b, &c);   // keeps each strip's and fan's winding
                indices.push_back((unsigned short)(count + remap[a]));
                indices.push_back((unsigned short)(count + remap[b]));
                indices.push_back((unsigned short)(count + remap[c]));
            }
            count += used;
        }
        while (glGetError() != GL_NO_ERROR) {}
        const GLuint list = glGenLists(1);
        const int stride = (textured ? 8 : 6) * sizeof(float);
        const char *base = (const char*)vertices.data();
        glNewList(list, GL_COMPILE);
        glPushClientAttrib(GL_CLIENT_VERTEX_ARRAY_BIT);
        glEnableClientState(GL_VERTEX_ARRAY);
        glVertexPointer(3, GL_FLOAT, stride, base);
        glEnableClientState(GL_NORMAL_ARRAY);
        glNormalPointer(GL_FLOAT, stride, base + 3 * sizeof(float));
        if (textured)
        {
            glEnableClientState(GL_TEXTURE_COORD_ARRAY);
            glTexCoordPointer(2, GL_FLOAT, stride, base + 6 * sizeof(float));
        }
        glDrawRangeElements(GL_TRIANGLES, 0, count - 1, (GLsizei)indices.size(), GL_UNSIGNED_SHORT, indices.data());
        glPopClientAttrib();
        glEndList();
        if (list == 0 || glGetError() != GL_NO_ERROR)
        {
            if (list) glDeleteLists(list, 1);
            return NULL;
        }
        MergedLeaf *merged     = new MergedLeaf();
        merged->m_list         = list;
        merged->m_triangles    = (int)indices.size() / 3;
        merged->m_one_colour   = one_colour[0] >= 0.0f;
        for (int j = 0; j < 4; j++) merged->m_colour[j] = one_colour[j];
        merged->m_box          = box;
        merged->setState(std::get<0>(chunk.key));
        if (std::get<1>(chunk.key)) merged->setCallback(SSG_CALLBACK_PREDRAW, std::get<1>(chunk.key));
        if (std::get<2>(chunk.key)) merged->setCallback(SSG_CALLBACK_POSTDRAW, std::get<2>(chunk.key));
        merged->setCullFace(std::get<3>(chunk.key));
        merged->recalcBSphere();
        return merged;
    }
}

void mergeTrack(ssgBranch *model, float far_plane)
{
    const Uint64 start = SDL_GetTicks();
    const float free_before = XboxPlatform::freeMegabytes();
    std::vector<Item> items;
    TrackCounts counts;
    sgMat4 identity;
    sgMakeIdentMat4(identity);
    collect(model, identity, far_plane, items, counts);
    std::vector<Chunk> chunks;
    makeChunks(items, chunks, counts);

    std::vector<float> vertices;
    std::vector<unsigned short> indices;
    for (const Chunk &chunk : chunks)
    {
        if (chunk.items.size() < 2)
        {
            counts.leaves_kept++;   // nothing to join: stays as it is
            continue;
        }
        MergedLeaf *merged = buildMerged(items, chunk, vertices, indices);
        if (!merged)
        {
            counts.leaves_kept += (int)chunk.items.size();
            counts.skipped++;
            continue;
        }
        const Item &first = items[chunk.items[0]];
        first.parent->replaceKid(first.entity, merged);
        for (size_t i = 1; i < chunk.items.size(); i++)
            items[chunk.items[i]].parent->removeKid(items[chunk.items[i]].entity);
        counts.leaves_merged += (int)chunk.items.size();
        counts.merged_into++;
        counts.triangles += merged->getNumTriangles();
    }
    for (const Item &item : items)
        if (!item.joinable && item.entity->isAKindOf(ssgTypeLeaf())) counts.leaves_kept++;
    printf("STK: track draws merged: %d leaves into %d (%d triangles, in display lists); %d of %d leaves kept as they "
           "were; %d joins held back for drawing order; %d groups skipped for GPU memory; %.0f ms, free %.1f MB "
           "before, %.1f MB after\n", counts.leaves_merged, counts.merged_into, counts.triangles, counts.leaves_kept,
           counts.leaves_seen, counts.held_back, counts.skipped, (double)(SDL_GetTicks() - start), free_before,
           XboxPlatform::freeMegabytes());
}   // mergeTrack

// ---------------------------------------------------------------------------------------------------------------------
// Test builds (STK_ARGS=...,--xodk-track-census): what a track merge could join, before writing one.
namespace
{
    struct TrackCensus
    {
        std::map<std::string, int> stops;           // nodes the walk did not enter, by kind
        std::map<std::string, int> leaves_kept;     // leaves on the way that cannot join, by reason
        std::map<Key, std::vector<ssgVtxTable*>> groups;
        int leaves = 0, plain_transforms = 0, ranges = 0;
        std::map<Key, std::vector<ssgVtxTable*>> untextured;
        int untextured_colours = 0, untextured_textured_state = 0, untextured_vertices = 0, untextured_one_normal = 0;
    };

    std::string kindOf(ssgEntity *e)
    {
        std::string kind = e->getTypeName();
        if (e->getUserData()) kind += "+userdata";
        if (e->getTravCallback(SSG_CALLBACK_PRETRAV) || e->getTravCallback(SSG_CALLBACK_POSTTRAV)) kind += "+callback";
        if (!(e->getTraversalMask() & SSGTRAV_CULL)) kind += "+notdrawn";
        if (e->getNumParents() != 1) kind += "+shared";
        return kind;
    }

    void walkTrack(ssgBranch *branch, float far_plane, TrackCensus &c)
    {
        for (int i = 0; i < branch->getNumKids(); i++)
        {
            ssgEntity *kid = branch->getKid(i);
            const bool plain = kid->getNumParents() == 1 && (kid->getTraversalMask() & SSGTRAV_CULL) &&
                               !kid->getTravCallback(SSG_CALLBACK_PRETRAV) && !kid->getTravCallback(SSG_CALLBACK_POSTTRAV);
            if (kid->isAKindOf(ssgTypeLeaf()))
            {
                c.leaves++;
                if (!plain) { c.leaves_kept[kindOf(kid)]++; continue; }
                if (isMergeableLeaf(kid, true)) { c.leaves_kept["translucent"]++; continue; }
                if (!isMergeableLeaf(kid) && kid->isAKindOf(ssgTypeVtxTable()))
                {
                    ssgVtxTable *t = (ssgVtxTable*)kid;
                    if (t->hasState() && !t->isTranslucent() && isTrianglePrimitive(t->getPrimitiveType()) &&
                        t->getNumNormals() > 0 && t->getNumTexCoords() == 0 && t->getNumTriangles() > 0)
                    {
                        Key key(t->getState(), t->getCallback(SSG_CALLBACK_PREDRAW),
                                t->getCallback(SSG_CALLBACK_POSTDRAW), t->getCullFace());
                        c.untextured[key].push_back(t);
                        c.untextured_colours += t->getNumColours() > 0;
                        c.untextured_textured_state += ((ssgSimpleState*)t->getState())->getTexture() != NULL;
                        c.untextured_vertices += t->getNumVertices();
                        c.untextured_one_normal += t->getNumNormals() == 1;
                    }
                }
                if (!isMergeableLeaf(kid))
                {
                    ssgLeaf *leaf = (ssgLeaf*)kid;
                    std::string why = kid->getTypeName();
                    if (kid->isAKindOf(ssgTypeVtxTable()))
                    {
                        ssgVtxTable *t = (ssgVtxTable*)kid;
                        if (!isTrianglePrimitive(t->getPrimitiveType())) why += " lines/points";
                        if (t->getNumNormals() == 0) why += " no normals";
                        if (t->getNumTexCoords() == 0) why += " no texcoords";
                        if (!leaf->hasState()) why += " no state";
                    }
                    c.leaves_kept[why]++;
                    continue;
                }
                ssgVtxTable *leaf = (ssgVtxTable*)kid;
                c.groups[Key(leaf->getState(), leaf->getCallback(SSG_CALLBACK_PREDRAW),
                             leaf->getCallback(SSG_CALLBACK_POSTDRAW), leaf->getCullFace())].push_back(leaf);
                continue;
            }
            if (plain && kid->getType() == ssgTypeTransform() && !kid->getUserData())
            {
                c.plain_transforms++;
                walkTrack((ssgBranch*)kid, far_plane, c);
            }
            else if (plain && kid->getType() == ssgTypeRangeSelector() && ((ssgBranch*)kid)->getNumKids() == 1 &&
                     ((ssgRangeSelector*)kid)->getRange(0) <= 0 && ((ssgRangeSelector*)kid)->getRange(1) >= far_plane)
            {
                c.ranges++;
                walkTrack((ssgBranch*)kid, far_plane, c);
            }
            else if (plain && kid->getType() == ssgTypeBranch())
                walkTrack((ssgBranch*)kid, far_plane, c);
            else
                c.stops[kindOf(kid)]++;
        }
    }
}

void describeTrack(ssgEntity *model, float far_plane)
{
    if (!model || !model->isAKindOf(ssgTypeBranch())) return;
    TrackCensus c;
    walkTrack((ssgBranch*)model, far_plane, c);
    int leaves = 0, vertices = 0, triangles = 0;
    std::vector<std::pair<int, Key>> order;
    for (auto &g : c.groups)
    {
        leaves += (int)g.second.size();
        for (ssgVtxTable *l : g.second) { vertices += l->getNumVertices(); triangles += l->getNumTriangles(); }
        order.push_back(std::make_pair((int)g.second.size(), g.first));
    }
    printf("STK: track census: %d leaves; %d could join, in %d states (%d vertices, %d triangles); "
           "%d plain transforms, %d always-on ranges entered\n", c.leaves, leaves, (int)c.groups.size(), vertices,
           triangles, c.plain_transforms, c.ranges);
    int untextured = 0;
    for (auto &g : c.untextured) untextured += (int)g.second.size();
    printf("STK: track census: untextured joinable: %d leaves in %d states, %d vertices; %d with colours, %d with a "
           "textured state, %d with one normal\n", untextured, (int)c.untextured.size(), c.untextured_vertices,
           c.untextured_colours, c.untextured_textured_state, c.untextured_one_normal);
    for (auto &k : c.leaves_kept) printf("STK: track census: kept leaf: %d %s\n", k.second, k.first.c_str());
    for (auto &k : c.stops) printf("STK: track census: not entered: %d %s\n", k.second, k.first.c_str());
    std::sort(order.begin(), order.end(), [](const std::pair<int, Key> &a, const std::pair<int, Key> &b)
              { return a.first > b.first; });
    for (size_t i = 0; i < order.size() && i < 25; i++)
    {
        const std::vector<ssgVtxTable*> &g = c.groups[order[i].second];
        int v = 0, t = 0;
        float radius = 0;
        sgVec3 low = {1e9f, 1e9f, 1e9f}, high = {-1e9f, -1e9f, -1e9f};
        for (ssgVtxTable *l : g)
        {
            v += l->getNumVertices(); t += l->getNumTriangles();
            const float *centre = l->getBSphere()->getCenter();
            for (int j = 0; j < 3; j++) { low[j] = std::min(low[j], centre[j]); high[j] = std::max(high[j], centre[j]); }
            radius = std::max(radius, l->getBSphere()->getRadius());
        }
        ssgState *st = std::get<0>(order[i].second);
        const char *tex = (st && st->isAKindOf(ssgTypeSimpleState()) && ((ssgSimpleState*)st)->getTexture())
                          ? ((ssgSimpleState*)st)->getTexture()->getFilename() : "(no texture)";
        printf("STK: track census: state %3d leaves %5d vertices %5d triangles, spread %.0fx%.0fx%.0f, biggest r %.0f: "
               "%s\n", order[i].first, v, t, high[0]-low[0], high[1]-low[1], high[2]-low[2], radius,
               tex ? tex : "?");
    }
}   // describeTrack

}   // namespace XboxMergeDraws
