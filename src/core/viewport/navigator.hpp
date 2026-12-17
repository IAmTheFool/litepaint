#pragma once
#include <algorithm>
#include <cmath>
#include "core/geometry/point.hpp"

// The thumbnail ("navigator") of the View tab: a small copy of the whole picture in a
// corner of the canvas, with a frame around the part the canvas shows. Clicking or
// dragging in it moves the view. This is its arithmetic: where the panel sits, how the
// picture is scaled into it and which document point a click means. Pure, no liteui,
// unit-tested without a window. The Viewport asks for it (viewport.hpp) so the view
// drag runs in one place, and the canvas draws it (ui/panels/canvas_navigator.hpp).

inline constexpr float kNavigatorMaxW = 160.0f; // the picture's box inside the panel
inline constexpr float kNavigatorMaxH = 120.0f;
inline constexpr float kNavigatorPad = 4.0f;  // panel border around the picture
inline constexpr float kNavigatorGap = 10.0f; // from the edge of the visible canvas

// A box of document units: the part of the picture the canvas shows.
struct DocBox
{
    float x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    bool empty() const { return !(x1 > x0) || !(y1 > y0); }
};

struct NavigatorLayout
{
    bool shown = false; // false when the canvas is too small to hold the panel
    float x = 0, y = 0, w = 0, h = 0;     // the panel, in canvas units
    float px = 0, py = 0, pw = 0, ph = 0; // the picture inside it
    float scale = 0;                      // canvas units per document unit
    float docW = 0, docH = 0;

    bool contains(float cx, float cy) const { return shown && cx >= x && cx < x + w && cy >= y && cy < y + h; }

    // The document point under a canvas position, held inside the picture so a drag that
    // leaves the panel still means "the nearest edge".
    Point toDoc(float cx, float cy) const
    {
        if (!(scale > 0.0f))
            return {};
        return {std::clamp((cx - px) / scale, 0.0f, docW), std::clamp((cy - py) / scale, 0.0f, docH)};
    }

    // A box of document units as a box on the canvas (x0, y0, x1, y1), for the frame.
    DocBox toCanvas(const DocBox& b) const
    {
        return {px + b.x0 * scale, py + b.y0 * scale, px + b.x1 * scale, py + b.y1 * scale};
    }
};

// The panel for a docW x docH picture in the bottom right corner of a visible canvas of
// availW x availH (the canvas without its scrollbars). The picture is shrunk to fit its
// box and never enlarged.
inline NavigatorLayout navigatorLayout(float docW, float docH, float availW, float availH)
{
    NavigatorLayout n;
    if (!(docW > 0.0f) || !(docH > 0.0f))
        return n;
    n.docW = docW;
    n.docH = docH;
    n.scale = std::min({kNavigatorMaxW / docW, kNavigatorMaxH / docH, 1.0f});
    n.pw = docW * n.scale;
    n.ph = docH * n.scale;
    n.w = n.pw + 2.0f * kNavigatorPad;
    n.h = n.ph + 2.0f * kNavigatorPad;
    if (n.w + 2.0f * kNavigatorGap > availW || n.h + 2.0f * kNavigatorGap > availH)
        return n; // not shown
    n.x = availW - kNavigatorGap - n.w;
    n.y = availH - kNavigatorGap - n.h;
    n.px = n.x + kNavigatorPad;
    n.py = n.y + kNavigatorPad;
    n.shown = true;
    return n;
}
