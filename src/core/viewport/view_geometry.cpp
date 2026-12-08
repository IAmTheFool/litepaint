#include "core/viewport/view_geometry.hpp"
#include <algorithm>

ViewGeometry computeViewGeometry(float docW, float docH, float pxScale, float viewW, float viewH)
{
    ViewGeometry g;
    g.cw = docW * pxScale + 2.0f * kViewMargin;
    g.ch = docH * pxScale + 2.0f * kViewMargin;
    g.availW = viewW;
    g.availH = viewH;
    // A bar eats space on the other axis, which can make that bar necessary
    // too, so settle it in two passes. 0.5 px of slack avoids a bar
    // appearing from float rounding when the page exactly fits.
    for (int pass = 0; pass < 2; ++pass)
    {
        g.availW = std::max(0.0f, viewW - (g.vbar ? kScrollbarSize : 0.0f));
        g.availH = std::max(0.0f, viewH - (g.hbar ? kScrollbarSize : 0.0f));
        g.hbar = g.cw > g.availW + 0.5f;
        g.vbar = g.ch > g.availH + 0.5f;
    }
    g.availW = std::max(0.0f, viewW - (g.vbar ? kScrollbarSize : 0.0f));
    g.availH = std::max(0.0f, viewH - (g.hbar ? kScrollbarSize : 0.0f));
    g.maxX = std::max(0.0f, g.cw - g.availW);
    g.maxY = std::max(0.0f, g.ch - g.availH);
    g.offX = std::max(0.0f, (g.availW - g.cw) / 2.0f);
    g.offY = std::max(0.0f, (g.availH - g.ch) / 2.0f);
    return g;
}

Thumb scrollbarThumb(float track, float content, float scroll, float maxScroll)
{
    // A track shorter than the minimum gives the whole track to the thumb.
    // std::clamp needs lo <= hi, so the floor can never be above the track.
    const float minLen = std::min(kMinThumbLen, track);
    const float len = std::clamp(track * track / std::max(1.0f, content), minLen, track);
    const float pos = maxScroll > 0 ? scroll / maxScroll * (track - len) : 0.0f;
    return {pos, len};
}