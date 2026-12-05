// SuperTuxKart for XODK: fewer, larger draws (PORT_NOTES.md, Phase 4: merging draws).
//
// On the console each draw costs about 13 microseconds of CPU. A kart model goes through ssgStripify at load, which
// makes hundreds of strips of a few triangles, each its own draw: 4 karts in view were about 2,100 of lighthouse's
// 2,250 draws a frame. The merge joins sibling leaves that share a state, callbacks and face culling into one indexed
// leaf. A track's model is fewer leaves (lighthouse 24, startrack 19, xr591 264, tuxtollway 527): mergeTrack joins its
// static ones across objects, keeping the drawing order of anything that overlaps.
//
// Siblings share their parent's transform (a wheel's turns with it), texture matrix and visibility, so they draw the
// same merged. Left as they are: the kids of selectors (they pick by number), leaves without normals (and, in karts,
// without texture coordinates), lines and points, and leaves with traversal callbacks. Translucent kart leaves join
// only in runs of consecutive siblings, in place.

#ifndef HEADER_XBOX_MERGE_DRAWS_HPP
#define HEADER_XBOX_MERGE_DRAWS_HPP

class ssgBranch;
class ssgEntity;

namespace XboxMergeDraws
{
    /** A model (a kart's, after ssgStripify): the mergeable leaves of each branch are joined with their siblings only,
     *  in the branch's own space, so transforms that move (the wheels) are kept. A group is left as it is when memory
     *  is short. NAME: for the log line. */
    void mergeSiblings(ssgEntity *model, const char *name);

    /** The track (after its physics mesh is built from these leaves, and before display lists are made): the static
     *  opaque leaves that share a state are joined, within cells of 100 m and pieces of about 1,000 triangles, into
     *  leaves drawn from display lists (the merged vertices are not kept in main memory). Each merged leaf takes its first leaf's place, in that leaf's parent's space,
     *  and a leaf joins only if nothing drawn in between overlaps it, so the drawing order of anything that overlaps
     *  (coplanar decals) is unchanged. FAR_PLANE: range selectors that show everything inside it are looked through.
     *  A piece the GPU has no memory for is left as it was. */
    void mergeTrack(ssgBranch *model, float far_plane);

    /** Test builds: logs what a merge of the track's static leaves could join (STK_ARGS=...,--xodk-track-census). */
    void describeTrack(ssgEntity *model, float far_plane);
}

#endif
