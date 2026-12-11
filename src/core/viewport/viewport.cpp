#include "core/viewport/viewport.hpp"

// Zoom, fit and what the canvas reports (its size, its display scale). The
// scrollbars and panning are in viewport_drag.cpp; the declaration, with the
// units, is in viewport.hpp.

void Viewport::zoomAbout(float newZoom, float ax, float ay)
{
    const ViewGeometry a = geometry();
    // Keep the anchor inside the visible area, so a pointer over a
    // scrollbar or the edge still behaves sensibly.
    ax = std::clamp(ax, 0.0f, a.availW);
    ay = std::clamp(ay, 0.0f, a.availH);
    // Document point under the anchor. offX is 0 on an overflowing axis and
    // scroll is 0 on a fitting one, so one formula covers both. It may lie
    // outside the page when the pointer is over the margin.
    const float dx = (scrollX_ + ax - a.offX - kViewMargin) / pxScale();
    const float dy = (scrollY_ + ay - a.offY - kViewMargin) / pxScale();

    zoom_ = std::clamp(newZoom, kMinZoom, kMaxZoom);

    const ViewGeometry b = geometry();
    scrollX_ = dx * pxScale() + kViewMargin - (ax - b.offX);
    scrollY_ = dy * pxScale() + kViewMargin - (ay - b.offY);
    clampScroll();
    touch();
}

void Viewport::zoomAboutCenter(float newZoom)
{
    const ViewGeometry g = geometry();
    zoomAbout(newZoom, g.availW / 2.0f, g.availH / 2.0f);
}

void Viewport::zoomWithWheel(float dy, bool precise, float x, float y)
{
    if (dy == 0.0f)
        return;
    const float factor = precise ? std::pow(kWheelZoomStep, -dy / 40.0f)
                                 : (dy < 0 ? kWheelZoomStep : 1.0f / kWheelZoomStep);
    zoomAbout(zoom_ * factor, x, y);
}

void Viewport::requestFit()
{
    needFit_ = true;
    fit();
}

void Viewport::setDocSize(float w, float h)
{
    if (w == docW_ && h == docH_)
        return;
    docW_ = w;
    docH_ = h;
    requestFit();
}

void Viewport::setViewSize(float w, float h)
{
    const bool resized = w != viewW_ || h != viewH_;
    viewW_ = w;
    viewH_ = h;
    if (needFit_)
        fit();
    else if (resized)
    {
        clampScroll();
        touch();
    }
}

void Viewport::setDpr(float dpr)
{
    if (dpr <= 0.0f || (dprKnown_ && dpr == dpr_))
        return;
    const float r = dpr_ / dpr; // logical size of the page scales by this
    scrollX_ *= r;
    scrollY_ *= r;
    dpr_ = dpr;
    dprKnown_ = true;
    if (needFit_)
        fit();
    clampScroll();
    touch();
}

void Viewport::clampScroll()
{
    const ViewGeometry g = geometry();
    scrollX_ = std::clamp(scrollX_, 0.0f, g.maxX);
    scrollY_ = std::clamp(scrollY_, 0.0f, g.maxY);
}

void Viewport::fit()
{
    if (viewW_ <= 0 || viewH_ <= 0)
        return;
    // The view is viewW x viewH logical units = viewW*dpr x viewH*dpr device
    // pixels, and zoom is in device pixels.
    const float f = std::min({1.0f,
                              (viewW_ - 2.0f * kViewMargin) * dpr_ / docW_,
                              (viewH_ - 2.0f * kViewMargin) * dpr_ / docH_});
    zoom_ = std::max(kMinZoom, f);
    scrollX_ = scrollY_ = 0;
    needFit_ = false;
    touch();
}
