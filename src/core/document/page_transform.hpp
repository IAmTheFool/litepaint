#pragma once
#include "core/document/artwork.hpp"
#include "core/selection/transform.hpp"

// The Image menu's exact transforms (rotate, flip, invert colors) on the WHOLE
// picture, as one undo step. Nothing is resampled (core/selection/transform.hpp).
//
// A turn by 90 degrees changes the picture's size, so it is a ReplaceBitmapsCommand:
// the old and the new bitmaps, both counted against the history budget (D2). Every
// other transform keeps the size, so (for a picture of one layer) it is an ordinary edit: only the
// 128 x 128 squares whose pixels really change are stored, and a picture that the transform
// leaves as it was (a blank page flipped) records no step and keeps its revision. Every layer is
// transformed; with several layers a same-size transform is one ReplaceBitmapsCommand too.
//
// Returns true when the picture changed. An edit that is open is committed first.
inline bool transformPage(Artwork& art, Transform t)
{
    art.commitEdit();
    const unsigned before = art.revision();
    if (swapsSides(t) || art.layerCount() > 1)
    {
        art.mapLayers([t](const Bitmap& b, std::size_t) { return transformed(b, t); });
        return art.revision() != before;
    }
    const Bitmap out = transformed(art.bitmap(), t);
    if (out == art.bitmap())
        return false;
    const IRect all = art.bitmap().bounds();
    art.beginEdit();
    art.touch(all);
    art.pixels().blit(out, 0, 0);
    art.changed(all);
    art.commitEdit();
    return art.revision() != before;
}
