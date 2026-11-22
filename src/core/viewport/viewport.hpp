#pragma once
#include <algorithm>
#include <cmath>
#include "core/geometry/point.hpp"

// Zoom, scrolling and scrollbar math for a page shown in a canvas. Pure
// arithmetic: no liteui, so it is unit-tested without a window.
//
// Units
//   zoom      device pixels per document unit (1.0 = pixel-exact on any display)
//   dpr       device pixels per logical unit, reported by the canvas on paint
//   pxScale() logical units per document unit = zoom / dpr
//   scroll*   top-left of the visible part, in zoomed-content logical units
// The scrollable content is the page plus kViewMargin on every side. An axis on
// which the content fits is centered and its scroll stays 0.

inline constexpr float kViewMargin = 24.0f;
inline constexpr float kMinZoom = 0.05f;
inline constexpr float kMaxZoom = 32.0f;
inline constexpr float kWheelZoomStep = 1.1f;   // per wheel notch
inline constexpr float kButtonZoomStep = 1.25f; // per -/+ button or shortcut
inline constexpr float kScrollbarSize = 12.0f;  // keep equal to liteui's kScrollbarThickness
inline constexpr float kMinThumbLen = 24.0f;

// Sizes derived from the viewport: where the page sits and how far it scrolls.
struct ViewGeometry
{
    float cw = 0, ch = 0; // zoomed content size (page + margins)
    bool vbar = false, hbar = false;
    float availW = 0, availH = 0; // view minus the scrollbars showing
    float offX = 0, offY = 0;     // centering offset on an axis that fits
    float maxX = 0, maxY = 0;     // largest scroll offset
};

struct Thumb
{
    float pos = 0, len = 0;
};

enum class ViewDrag
{
    None,
    Pan,
    VThumb,
    HThumb
};

class Viewport
{
public:
    Viewport(float docW, float docH) : docW_(docW), docH_(docH) {}

    float docW() const { return docW_; }
    float docH() const { return docH_; }
    float zoom() const { return zoom_; }
    float dpr() const { return dpr_; }
    float scrollX() const { return scrollX_; }
    float scrollY() const { return scrollY_; }
    float viewW() const { return viewW_; }
    float viewH() const { return viewH_; }
    ViewDrag drag() const { return drag_; }
    // Bumped on every change, so a canvas can repaint by comparing revisions.
    unsigned revision() const { return revision_; }

    float pxScale() const { return zoom_ / dpr_; }

    ViewGeometry geometry() const
    {
        ViewGeometry g;
        g.cw = docW_ * pxScale() + 2.0f * kViewMargin;
        g.ch = docH_ * pxScale() + 2.0f * kViewMargin;
        g.availW = viewW_;
        g.availH = viewH_;
        // A bar eats space on the other axis, which can make that bar necessary
        // too, so settle it in two passes. 0.5 px of slack avoids a bar
        // appearing from float rounding when the page exactly fits.
        for (int pass = 0; pass < 2; ++pass)
        {
            g.availW = std::max(0.0f, viewW_ - (g.vbar ? kScrollbarSize : 0.0f));
            g.availH = std::max(0.0f, viewH_ - (g.hbar ? kScrollbarSize : 0.0f));
            g.hbar = g.cw > g.availW + 0.5f;
            g.vbar = g.ch > g.availH + 0.5f;
        }
        g.availW = std::max(0.0f, viewW_ - (g.vbar ? kScrollbarSize : 0.0f));
        g.availH = std::max(0.0f, viewH_ - (g.hbar ? kScrollbarSize : 0.0f));
        g.maxX = std::max(0.0f, g.cw - g.availW);
        g.maxY = std::max(0.0f, g.ch - g.availH);
        g.offX = std::max(0.0f, (g.availW - g.cw) / 2.0f);
        g.offY = std::max(0.0f, (g.availH - g.ch) / 2.0f);
        return g;
    }

    // Canvas-local position -> document units. Mirrors where the canvas puts
    // the page (ignoring the sub-pixel device rounding it applies).
    Point toDoc(float x, float y) const
    {
        const ViewGeometry g = geometry();
        const float k = pxScale();
        return {(x + scrollX_ - g.offX - kViewMargin) / k,
                (y + scrollY_ - g.offY - kViewMargin) / k};
    }

    // ---- Zoom ---------------------------------------------------------------

    // Changes the zoom so that the document point under the canvas-local
    // position (ax, ay) stays under it.
    void zoomAbout(float newZoom, float ax, float ay)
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

    // Zooms about the middle of the visible area (buttons and shortcuts).
    void zoomAboutCenter(float newZoom)
    {
        const ViewGeometry g = geometry();
        zoomAbout(newZoom, g.availW / 2.0f, g.availH / 2.0f);
    }

    // A notched wheel steps by kWheelZoomStep per event; a trackpad (precise)
    // zooms continuously in proportion to the pixel delta. +dy = wheel down =
    // zoom out. (x, y) is the canvas-local pointer position.
    void zoomWithWheel(float dy, bool precise, float x, float y)
    {
        if (dy == 0.0f)
            return;
        const float factor = precise ? std::pow(kWheelZoomStep, -dy / 40.0f)
                                     : (dy < 0 ? kWheelZoomStep : 1.0f / kWheelZoomStep);
        zoomAbout(zoom_ * factor, x, y);
    }

    // Shrinks the page to fit the view (never enlarges past 100%). If the view
    // size is not known yet the fit stays pending and runs on setViewSize().
    void requestFit()
    {
        needFit_ = true;
        fit();
    }

    // The page changed size (New, Open): the view fits the new page, like Fit.
    // Does nothing when the size is the same, so the user's zoom is kept.
    void setDocSize(float w, float h)
    {
        if (w == docW_ && h == docH_)
            return;
        docW_ = w;
        docH_ = h;
        requestFit();
    }

    // ---- Canvas reports -------------------------------------------------------

    // Call from the canvas's layout callback with its final size.
    void setViewSize(float w, float h)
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

    // Call from the canvas's paint callback. The display scale is only known
    // there, so on the first paint, or after the window moves to a monitor with
    // another scale, adapt: keep the same document point scrolled into view and
    // run a pending fit now that the view's size in device pixels is known.
    void setDpr(float dpr)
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

    // ---- Scrollbars and panning ---------------------------------------------

    Thumb verticalThumb(const ViewGeometry& g) const
    {
        return thumbFor(g.availH, g.ch, scrollY_, g.maxY);
    }
    Thumb horizontalThumb(const ViewGeometry& g) const
    {
        return thumbFor(g.availW, g.cw, scrollX_, g.maxX);
    }

    // A press on a scrollbar starts a thumb drag, or pages on the track.
    // Returns true if the press landed on a scrollbar and was consumed.
    bool pressScrollbar(float x, float y)
    {
        const ViewGeometry g = geometry();
        if (g.vbar && x >= viewW_ - kScrollbarSize && y < g.availH)
        {
            const Thumb t = verticalThumb(g);
            if (y >= t.pos && y <= t.pos + t.len)
            {
                drag_ = ViewDrag::VThumb;
                dragY_ = y;
                dragScrollY_ = scrollY_;
            }
            else // click on the track: one page up/down
            {
                scrollY_ += (y < t.pos ? -g.availH : g.availH);
                clampScroll();
                touch();
            }
            return true;
        }
        if (g.hbar && y >= viewH_ - kScrollbarSize && x < g.availW)
        {
            const Thumb t = horizontalThumb(g);
            if (x >= t.pos && x <= t.pos + t.len)
            {
                drag_ = ViewDrag::HThumb;
                dragX_ = x;
                dragScrollX_ = scrollX_;
            }
            else
            {
                scrollX_ += (x < t.pos ? -g.availW : g.availW);
                clampScroll();
                touch();
            }
            return true;
        }
        return false;
    }

    void beginPan(float x, float y)
    {
        drag_ = ViewDrag::Pan;
        dragX_ = x;
        dragY_ = y;
        dragScrollX_ = scrollX_;
        dragScrollY_ = scrollY_;
    }

    void dragTo(float x, float y)
    {
        if (drag_ == ViewDrag::None)
            return;
        const ViewGeometry g = geometry();
        switch (drag_)
        {
        case ViewDrag::Pan:
            scrollX_ = dragScrollX_ - (x - dragX_);
            scrollY_ = dragScrollY_ - (y - dragY_);
            break;
        case ViewDrag::VThumb:
        {
            const Thumb t = verticalThumb(g);
            const float range = g.availH - t.len;
            if (range > 0)
                scrollY_ = dragScrollY_ + (y - dragY_) / range * g.maxY;
            break;
        }
        case ViewDrag::HThumb:
        {
            const Thumb t = horizontalThumb(g);
            const float range = g.availW - t.len;
            if (range > 0)
                scrollX_ = dragScrollX_ + (x - dragX_) / range * g.maxX;
            break;
        }
        default:
            break;
        }
        clampScroll();
        touch();
    }

    void endDrag() { drag_ = ViewDrag::None; }

private:
    void touch() { ++revision_; }

    void clampScroll()
    {
        const ViewGeometry g = geometry();
        scrollX_ = std::clamp(scrollX_, 0.0f, g.maxX);
        scrollY_ = std::clamp(scrollY_, 0.0f, g.maxY);
    }

    void fit()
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

    // Scrollbar thumb along a track of length `track` for content of length
    // `content` scrolled by `scroll` (0..maxScroll).
    static Thumb thumbFor(float track, float content, float scroll, float maxScroll)
    {
        const float len = std::clamp(track * track / std::max(1.0f, content), kMinThumbLen, track);
        const float pos = maxScroll > 0 ? scroll / maxScroll * (track - len) : 0.0f;
        return {pos, len};
    }

    float docW_, docH_;
    float zoom_ = 1.0f;
    float dpr_ = 1.0f;
    bool dprKnown_ = false;
    float scrollX_ = 0, scrollY_ = 0;
    float viewW_ = 0, viewH_ = 0;
    bool needFit_ = true;
    ViewDrag drag_ = ViewDrag::None;
    float dragX_ = 0, dragY_ = 0;
    float dragScrollX_ = 0, dragScrollY_ = 0;
    unsigned revision_ = 0;
};
