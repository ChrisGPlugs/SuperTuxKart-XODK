// SuperTuxKart for XODK: fewer, larger draws (PORT_NOTES.md, Phase 4: merging draws).
//
// On the console each draw costs about 13 microseconds of CPU. A kart model goes through ssgStripify at load, which
// makes hundreds of strips of a few triangles, each its own draw: 4 karts in view were about 2,100 of lighthouse's
// 2,250 draws a frame. The merges here join leaves that share a state, callbacks and face culling into indexed leaves.
//
// Only what draws the same merged is merged: opaque leaves (translucent ones are drawn last, in tree order) with normals
// and texture coordinates, drawn as triangles, under nodes drawn every frame without traversal callbacks. Moving and
// animated parts, billboards, switches, moving textures and lines are left as they are.

#ifndef HEADER_XBOX_MERGE_DRAWS_HPP
#define HEADER_XBOX_MERGE_DRAWS_HPP

class ssgBranch;
class ssgEntity;

namespace XboxMergeDraws
{
    /** A model (a kart's): the mergeable leaves of each branch are joined with their siblings only, in the branch's
     *  own space, so transforms that move (the wheels) are kept. NAME: for the log line. */
    void mergeSiblings(ssgEntity *model, const char *name);

    /** The track, after its physics mesh is built: its static leaves are moved into the track's space through plain
     *  transforms (no user data) and range selectors that never hide anything inside FAR_PLANE, joined, and cut by
     *  place into pieces of about 1,000 triangles so view culling still works. The originals are freed group by
     *  group, so at most one group is held twice. */
    void mergeTrack(ssgBranch *model, float far_plane);
}

#endif
