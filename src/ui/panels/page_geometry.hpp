#pragma once
#include <cmath>
#include "core/document/drawing.hpp"
#include "core/viewport/viewport.hpp"

// Where the page sits on the canvas, in logical units: its top-left corner, the
// document-to-canvas scale and its size. One definition for the code that
// paints the page and the code that says which part of it changed, so the two
// cannot disagree by a pixel.
struct PageGeometry
{
    ViewGeometry view;
    float ox = 0, oy = 0; // page origin on the canvas
    float k = 1;          // logical units per document unit
    float pw = 0, ph = 0; // page size on the canvas
};

inline PageGeometry pageGeometry(const Viewport& vp, const Drawing& drawing)
{
    PageGeometry p;
    p.view = vp.geometry();
    p.k = vp.pxScale();
    // Page origin. Rounded in DEVICE pixels (not logical units) so a 100% page
    // lands exactly on the pixel grid at any display scale, including
    // fractional ones like 125% / 150%.
    const float d = vp.dpr();
    p.ox = (std::floor(p.view.offX * d) - std::round(vp.scrollX() * d)) / d + kViewMargin;
    p.oy = (std::floor(p.view.offY * d) - std::round(vp.scrollY() * d)) / d + kViewMargin;
    p.pw = static_cast<float>(drawing.width()) * p.k;
    p.ph = static_cast<float>(drawing.height()) * p.k;
    return p;
}
