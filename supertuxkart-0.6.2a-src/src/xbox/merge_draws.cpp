// SuperTuxKart for XODK: fewer, larger draws (merge_draws.hpp).

#include "xbox/merge_draws.hpp"
#include "xbox/xbox_platform.hpp"

#include <plib/ssg.h>

#include <cstdio>
#include <map>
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
                if (cl) cl->add(leaf->getColour(v));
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

}   // namespace XboxMergeDraws
