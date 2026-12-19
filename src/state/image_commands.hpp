#pragma once
#include "core/document/page_transform.hpp"
#include "core/document/properties.hpp"
#include "core/document/resize_skew.hpp"
#include "state/app_state.hpp"
#include "state/selection_commands.hpp"

// The Image menu and the ribbon's Image group. Free functions of the state, like
// the Edit menu's (state/selection_commands.hpp): app_state.hpp is at its size limit.
//
// As in Paint, Rotate, Flip and Invert Colors act on the SELECTION when there is
// one and on the whole picture when there is not.

// What a whole-picture change leaves in new area: Color 2 (or transparent) on the bottom layer, transparent
// on every layer above it.
inline Rgba8 layerBlank(const AppState& s, std::size_t layer)
{
    return layer > 0 ? Rgba8{0, 0, 0, 0} : s.colors.blank();
}

// False only for Rotate and Flip while the selection is inverted ("everything but
// this box" has no frame to turn). Invert Colors works on any selection.
inline bool canTransformImage(AppState& s, Transform t)
{
    return !hasSelection(s) || t == Transform::InvertColors || canCrop(s);
}

// Rotate, flip or invert: the selection when there is one, else the whole picture
// (one undo step). A shape or curve still being edited is committed first, so
// Undo brings back the picture with the shape and then without the transform.
inline void transformImage(AppState& s, Transform t)
{
    if (!canTransformImage(s, t))
        return;
    if (hasSelection(s))
        return transformSelection(s, t);
    s.finishToolWork();
    if (transformPage(s.artwork, t))
        s.syncViewportToArtwork();
}

// Resize, then skew horizontally, then vertically, as one undo step. Only the whole
// picture: it does nothing while there is a selection. New corners take Color 2 (or are transparent).
inline void resizeSkewImage(AppState& s, int width, int height, int skewX, int skewY)
{
    if (hasSelection(s))
        return;
    s.finishToolWork();
    if (width < 1 || height < 1 || width > kMaxPageSize || height > kMaxPageSize)
        return s.notice.set("That size is too large");
    // Every layer is resized and skewed alike; the corners are Color 2 (or transparent) on the bottom layer
    // and transparent on the others.
    bool failed = false;
    s.artwork.mapLayers(
        [&](const Bitmap& b, std::size_t i)
        {
            const Rgba8 blank = layerBlank(s, i);
            Bitmap out = skewed(resized(b, width, height), skewX, true, blank);
            if (!out.empty())
                out = skewed(out, skewY, false, blank);
            failed = failed || out.empty();
            return out;
        });
    if (failed)
        return s.notice.set("That size is too large");
    s.syncViewportToArtwork();
}

// ---- The canvas-size handles -------------------------------------------------

// Takes a left press at picture position `p` when it is on a handle. There are no
// handles while there is a selection.
inline bool beginCanvasResize(AppState& s, Point p)
{
    if (hasSelection(s))
        return false;
    const int w = s.artwork.width(), h = s.artwork.height();
    const auto grip = CanvasResize::hit(p, w, h, s.viewport.pxScale());
    if (grip == CanvasResize::Grip::None)
        return false;
    s.finishToolWork();
    s.canvasResize.begin(grip, p, w, h);
    return true;
}

// The release: nothing is scaled. The picture stays at the top-left; a smaller size
// cuts it off and new area takes Color 2 (or is transparent). One undo step.
inline void commitCanvasResize(AppState& s)
{
    if (!s.canvasResize.active())
        return;
    s.canvasResize.end();
    const int w = s.canvasResize.width, h = s.canvasResize.height;
    s.artwork.mapLayers([&](const Bitmap& b, std::size_t i) { return resizedCanvas(b, w, h, layerBlank(s, i)); });
    s.syncViewportToArtwork();
}

// The handles, and the outline of the new size while dragging.
inline void addCanvasResizeOverlay(AppState& s, ToolOverlay& o)
{
    if (hasSelection(s))
        return;
    const int w = s.artwork.width(), h = s.artwork.height();
    for (const auto g : {CanvasResize::Grip::Right, CanvasResize::Grip::Bottom, CanvasResize::Grip::Corner})
        o.handle(CanvasResize::center(g, w, h, s.viewport.pxScale()));
    if (s.canvasResize.active())
        o.dashedRect({0, 0}, {static_cast<float>(s.canvasResize.width), static_cast<float>(s.canvasResize.height)});
}

// Image > Properties: the canvas size (nothing is scaled, new area takes Color 2 or is transparent),
// then black and white if asked, as one undo step. Not with a selection.
inline void applyProperties(AppState& s, int width, int height, bool mono)
{
    if (hasSelection(s) || width < 1 || height < 1 || width > kMaxPageSize || height > kMaxPageSize)
        return;
    s.finishToolWork();
    s.artwork.mapLayers(
        [&](const Bitmap& b, std::size_t i)
        {
            Bitmap out = resizedCanvas(b, width, height, layerBlank(s, i));
            return mono ? blackAndWhite(std::move(out)) : out;
        });
    s.syncViewportToArtwork();
}
