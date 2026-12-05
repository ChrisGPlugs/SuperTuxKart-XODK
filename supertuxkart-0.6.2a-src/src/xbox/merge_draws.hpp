// SuperTuxKart for XODK: fewer, larger draws (PORT_NOTES.md, Phase 4: merging draws).
//
// On the console each draw costs about 13 microseconds of CPU. A kart model goes through ssgStripify at load, which
// makes hundreds of strips of a few triangles, each its own draw: 4 karts in view were about 2,100 of lighthouse's
// 2,250 draws a frame. The merge joins sibling leaves that share a state, callbacks and face culling into one indexed
// leaf. (A track's model is few leaves already: lighthouse 24, startrack 19.)
//
// Siblings share their parent's transform (a wheel's turns with it), texture matrix and visibility, so they draw the
// same merged. Left as they are: the kids of selectors (they pick by number), translucent leaves (drawn last, in tree
// order), leaves without normals or texture coordinates, lines and points, and leaves with traversal callbacks.

#ifndef HEADER_XBOX_MERGE_DRAWS_HPP
#define HEADER_XBOX_MERGE_DRAWS_HPP

class ssgEntity;

namespace XboxMergeDraws
{
    /** A model (a kart's, after ssgStripify): the mergeable leaves of each branch are joined with their siblings only,
     *  in the branch's own space, so transforms that move (the wheels) are kept. A group is left as it is when memory
     *  is short. NAME: for the log line. */
    void mergeSiblings(ssgEntity *model, const char *name);
}

#endif
