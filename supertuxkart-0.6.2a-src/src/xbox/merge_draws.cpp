// SuperTuxKart for XODK: fewer, larger draws (merge_draws.hpp).

#include "xbox/merge_draws.hpp"
#include "xbox/xbox_platform.hpp"

#include <plib/ssg.h>

#include <SDL3/SDL_timer.h>

#include <algorithm>
#include <cstdio>
#include <map>
#include <tuple>
#include <vector>

namespace XboxMergeDraws
{

namespace
{
    const int TARGET_TRIANGLES = 1000;    // a chunk's size: the culling granularity XODK's PERFORMANCE.md suggests
    const int MAX_VERTICES     = 30000;   // ssgIndexArray holds shorts

    /** A leaf to merge: where it hangs and its transform into the track's space. */
    struct Piece
    {
        ssgVtxTable *leaf;
        ssgBranch   *parent;
        sgMat4       matrix;
        sgVec3       centre;
        int          triangles;
    };

    /** What must be equal for leaves to draw the same as one: state, callbacks, face culling. */
    typedef std::tuple<ssgState*, ssgCallback, ssgCallback, int> Key;

    struct Counts
    {
        int leaves_seen  = 0;
        int leaves_kept  = 0;   // seen but not mergeable
        int chunks       = 0;
        int states       = 0;
        int triangles    = 0;
    };

    bool isPlainTransform(ssgEntity *e)
    {
        return e->getType() == ssgTypeTransform() && e->getUserData() == NULL;
    }

    /** A range selector that shows its one kid everywhere inside the far plane. */
    bool isAlwaysOnRange(ssgEntity *e, float far_plane)
    {
        if (e->getType() != ssgTypeRangeSelector()) return false;
        ssgRangeSelector *r = (ssgRangeSelector*)e;
        return r->getNumKids() == 1 && r->getRange(0) <= 0.0f && r->getRange(1) >= far_plane;
    }

    bool isTrianglePrimitive(GLenum type)
    {
        return type == GL_TRIANGLES || type == GL_TRIANGLE_STRIP || type == GL_TRIANGLE_FAN || type == GL_POLYGON ||
               type == GL_QUADS || type == GL_QUAD_STRIP;
    }

    bool isMergeableLeaf(ssgEntity *e)
    {
        if (e->getType() != ssgTypeVtxTable() && e->getType() != ssgTypeVtxArray()) return false;
        ssgVtxTable *leaf = (ssgVtxTable*)e;
        return leaf->hasState() && !leaf->isTranslucent() && isTrianglePrimitive(leaf->getPrimitiveType()) &&
               leaf->getNumVertices() > 0 && leaf->getNumNormals() > 0 && leaf->getNumTexCoords() > 0 &&
               leaf->getNumTriangles() > 0 && leaf->getNumVertices() <= MAX_VERTICES;
    }

    /** Collects the mergeable leaves under BRANCH (MATRIX: its transform into the track's space). Every node on the
     *  way has one parent, is drawn (cull traversal on) and has no traversal callbacks. */
    void collect(ssgBranch *branch, const sgMat4 matrix, float far_plane, std::map<Key, std::vector<Piece>> &groups,
                 Counts &counts)
    {
        for (int i = 0; i < branch->getNumKids(); i++)
        {
            ssgEntity *kid = branch->getKid(i);
            const bool plain = kid->getNumParents() == 1 && (kid->getTraversalMask() & SSGTRAV_CULL) &&
                               kid->getTravCallback(SSG_CALLBACK_PRETRAV) == NULL &&
                               kid->getTravCallback(SSG_CALLBACK_POSTTRAV) == NULL;
            if (kid->isAKindOf(ssgTypeLeaf()))
            {
                counts.leaves_seen++;
                if (!plain || !isMergeableLeaf(kid))
                {
                    counts.leaves_kept++;
                    continue;
                }
                ssgVtxTable *leaf = (ssgVtxTable*)kid;
                Piece piece;
                piece.leaf   = leaf;
                piece.parent = branch;
                sgCopyMat4(piece.matrix, (float(*)[4])matrix);
                sgXformPnt3(piece.centre, leaf->getBSphere()->getCenter(), piece.matrix);
                piece.triangles = leaf->getNumTriangles();
                Key key(leaf->getState(), leaf->getCallback(SSG_CALLBACK_PREDRAW),
                        leaf->getCallback(SSG_CALLBACK_POSTDRAW), leaf->getCullFace());
                groups[key].push_back(piece);
            }
            else if (plain && isPlainTransform(kid))
            {
                sgMat4 local, combined;
                ((ssgTransform*)kid)->getTransform(local);
                sgCopyMat4(combined, (float(*)[4])matrix);
                sgPreMultMat4(combined, local);
                collect((ssgBranch*)kid, combined, far_plane, groups, counts);
            }
            else if (plain && (kid->getType() == ssgTypeBranch() || isAlwaysOnRange(kid, far_plane)))
            {
                collect((ssgBranch*)kid, matrix, far_plane, groups, counts);
            }
            // Anything else (selectors, animations, billboards, moving textures, physics objects) stays as it is.
        }
    }

    /** One indexed leaf of PIECES[first, last), in the track's space. */
    ssgVtxArray *buildChunk(const std::vector<Piece> &pieces, size_t first, size_t last, const Key &key)
    {
        int vertices = 0;
        bool colours = false;
        for (size_t i = first; i < last; i++)
        {
            vertices += pieces[i].leaf->getNumVertices();
            if (pieces[i].leaf->getNumColours() > 0) colours = true;
        }
        ssgVertexArray   *vl = new ssgVertexArray(vertices);
        ssgNormalArray   *nl = new ssgNormalArray(vertices);
        ssgTexCoordArray *tl = new ssgTexCoordArray(vertices);
        ssgColourArray   *cl = colours ? new ssgColourArray(vertices) : NULL;
        ssgIndexArray    *il = new ssgIndexArray();

        for (size_t i = first; i < last; i++)
        {
            const Piece &p    = pieces[i];
            ssgVtxTable *leaf = p.leaf;
            // Normals go through the inverse transpose, as GL does (row vectors: n' = n * inverse(M)^T), and are not
            // normalised, so lighting is what it was under the transform.
            sgMat4 inverse;
            sgInvertMat4(inverse, (float(*)[4])p.matrix);
            const short base = (short)vl->getNum();
            for (int v = 0; v < leaf->getNumVertices(); v++)
            {
                sgVec3 xyz, normal;
                sgXformPnt3(xyz, leaf->getVertex(v), (float(*)[4])p.matrix);
                const float *n = leaf->getNormal(v);   // one normal: the same for every vertex
                for (int j = 0; j < 3; j++)
                    normal[j] = n[0] * inverse[j][0] + n[1] * inverse[j][1] + n[2] * inverse[j][2];
                vl->add(xyz);
                nl->add(normal);
                tl->add(leaf->getTexCoord(v));
                if (cl) cl->add(leaf->getColour(v));   // none: white, as ssgVtxTable draws it
            }
            for (int t = 0; t < leaf->getNumTriangles(); t++)
            {
                short a, b, c;
                leaf->getTriangle(t, &a, &b, &c);
                il->add(base + a);
                il->add(base + b);
                il->add(base + c);
            }
        }
        ssgVtxArray *chunk = new ssgVtxArray(GL_TRIANGLES, vl, nl, tl, cl, il);
        chunk->setState(std::get<0>(key));
        if (std::get<1>(key)) chunk->setCallback(SSG_CALLBACK_PREDRAW, std::get<1>(key));
        if (std::get<2>(key)) chunk->setCallback(SSG_CALLBACK_POSTDRAW, std::get<2>(key));
        chunk->setCullFace(std::get<3>(key));
        chunk->makeDList();
        return chunk;
    }

    /** Splits PIECES[first, last) by place (the median along the longest side of their centres) until each part is
     *  about TARGET_TRIANGLES, then builds each part into OUT. */
    void split(std::vector<Piece> &pieces, size_t first, size_t last, const Key &key, ssgBranch *out, Counts &counts)
    {
        int triangles = 0, vertices = 0;
        for (size_t i = first; i < last; i++)
        {
            triangles += pieces[i].triangles;
            vertices  += pieces[i].leaf->getNumVertices();
        }
        if (last - first == 1 || (triangles <= TARGET_TRIANGLES && vertices <= MAX_VERTICES))
        {
            out->addKid(buildChunk(pieces, first, last, key));
            counts.chunks++;
            counts.triangles += triangles;
            return;
        }
        sgVec3 low, high;
        sgCopyVec3(low, pieces[first].centre);
        sgCopyVec3(high, pieces[first].centre);
        for (size_t i = first; i < last; i++)
            for (int j = 0; j < 3; j++)
            {
                low[j]  = std::min(low[j], pieces[i].centre[j]);
                high[j] = std::max(high[j], pieces[i].centre[j]);
            }
        int axis = 0;
        for (int j = 1; j < 3; j++)
            if (high[j] - low[j] > high[axis] - low[axis]) axis = j;
        const size_t middle = first + (last - first) / 2;
        std::nth_element(pieces.begin() + first, pieces.begin() + middle, pieces.begin() + last,
                         [axis](const Piece &a, const Piece &b) { return a.centre[axis] < b.centre[axis]; });
        split(pieces, first, middle, key, out, counts);
        split(pieces, middle, last, key, out, counts);
    }
}

namespace
{
    /** mergeSiblings for BRANCH and everything under it. */
    void mergeSiblingsIn(ssgBranch *branch, Counts &counts, int *merged_leaves)
    {
        // Selectors pick kids by number: merging them would change what they show.
        const bool keeps_order = branch->isAKindOf(ssgTypeSelector());
        std::map<Key, std::vector<Piece>> groups;
        for (int i = 0; i < branch->getNumKids(); i++)
        {
            ssgEntity *kid = branch->getKid(i);
            if (kid->isAKindOf(ssgTypeBranch()))
            {
                mergeSiblingsIn((ssgBranch*)kid, counts, merged_leaves);
                continue;
            }
            if (!kid->isAKindOf(ssgTypeLeaf())) continue;
            counts.leaves_seen++;
            if (keeps_order || !(kid->getTraversalMask() & SSGTRAV_CULL) ||
                kid->getTravCallback(SSG_CALLBACK_PRETRAV) || kid->getTravCallback(SSG_CALLBACK_POSTTRAV) ||
                !isMergeableLeaf(kid))
            {
                counts.leaves_kept++;
                continue;
            }
            ssgVtxTable *leaf = (ssgVtxTable*)kid;
            Piece piece;
            piece.leaf   = leaf;
            piece.parent = branch;
            sgMakeIdentMat4(piece.matrix);
            sgCopyVec3(piece.centre, leaf->getBSphere()->getCenter());
            piece.triangles = leaf->getNumTriangles();
            groups[Key(leaf->getState(), leaf->getCallback(SSG_CALLBACK_PREDRAW),
                       leaf->getCallback(SSG_CALLBACK_POSTDRAW), leaf->getCullFace())].push_back(piece);
        }
        for (auto &group : groups)
        {
            std::vector<Piece> &pieces = group.second;
            if (pieces.size() < 2)
            {
                counts.leaves_kept++;   // nothing to join
                continue;
            }
            counts.states++;
            *merged_leaves += (int)pieces.size();
            for (size_t first = 0; first < pieces.size(); )
            {
                // A model is small: one leaf per state, unless the indices would not fit.
                size_t last = first;
                int vertices = 0;
                while (last < pieces.size() && vertices + pieces[last].leaf->getNumVertices() <= MAX_VERTICES)
                    vertices += pieces[last++].leaf->getNumVertices();
                branch->addKid(buildChunk(pieces, first, last, group.first));
                counts.chunks++;
                for (size_t i = first; i < last; i++) counts.triangles += pieces[i].triangles;
                first = last;
            }
            for (const Piece &p : pieces)
                branch->removeKid(p.leaf);
        }
    }
}

void mergeSiblings(ssgEntity *model, const char *name)
{
    if (!model || !model->isAKindOf(ssgTypeBranch())) return;
    Counts counts;
    int merged_leaves = 0;
    mergeSiblingsIn((ssgBranch*)model, counts, &merged_leaves);
    printf("STK: draws merged in %s: %d leaves into %d (%d triangles); %d of %d leaves kept as they were\n", name,
           merged_leaves, counts.chunks, counts.triangles, counts.leaves_kept, counts.leaves_seen);
}   // mergeSiblings

void mergeTrack(ssgBranch *model, float far_plane)
{
    const Uint64 start = SDL_GetTicks();
    const float free_before = XboxPlatform::freeMegabytes();
    std::map<Key, std::vector<Piece>> groups;
    Counts counts;
    sgMat4 identity;
    sgMakeIdentMat4(identity);
    collect(model, identity, far_plane, groups, counts);

    ssgBranch *merged = new ssgBranch();
    int merged_leaves = 0;
    for (auto &group : groups)
    {
        std::vector<Piece> &pieces = group.second;
        counts.states++;
        merged_leaves += (int)pieces.size();
        split(pieces, 0, pieces.size(), group.first, merged, counts);
        // The originals go now, group by group, so at most one group is held twice.
        for (const Piece &p : pieces)
            p.parent->removeKid(p.leaf);
    }
    model->addKid(merged);

    printf("STK: track draws merged: %d leaves into %d (%d triangles, %d states); %d of %d leaves kept as they were; "
           "%.0f ms, free %.1f MB before, %.1f MB after\n", merged_leaves, counts.chunks, counts.triangles,
           counts.states, counts.leaves_kept, counts.leaves_seen, (double)(SDL_GetTicks() - start), free_before,
           XboxPlatform::freeMegabytes());
}   // mergeTrack

}   // namespace XboxMergeDraws
