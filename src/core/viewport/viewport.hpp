#pragma once
#include <algorithm>
#include <cmath>
#include "core/geometry/point.hpp"
#include "core/viewport/navigator.hpp"
#include "core/viewport/view_geometry.hpp"

// Zoom, scrolling and scrollbar math for a page shown in a canvas. Pure
// arithmetic: no liteui, so it is unit-tested without a window.
//
// Units
//   zoom      device pixels per document unit (1.0 = pixel-exact on any display)
//   dpr       device pixels per logical unit, reported by the canvas on paint
//   pxScale() logical units per document unit = zoom / dpr
//   scroll*   top-left of the visible part, in zoomed-content logical units
// The scrollable content is the page plus kViewMargin on every side. An axis on
// which the content fits is centered and its scroll stays 0. The arithmetic that
// needs no state (where the bars are, how long a thumb is) is in view_geometry.hpp.
//
// The class is declared here with its small inline accessors; the rest is split
// by responsibility into two .cpp files:
//   viewport.cpp        zoom, fit, the canvas's reports (view size, dpr)
//   viewport_drag.cpp   scrollbars, thumb drags, panning and the thumbnail (navigator) drag

inline constexpr float kMinZoom = 0.05f;
inline constexpr float kMaxZoom = 32.0f;
inline constexpr float kWheelZoomStep = 1.1f;   // per wheel notch
inline constexpr float kButtonZoomStep = 1.25f; // per -/+ button or shortcut

enum class ViewDrag
{
    None,
    Pan,
    VThumb,
    HThumb,
    Navigator // a drag in the thumbnail panel (the View tab's thumbnail)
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

    ViewGeometry geometry() const { return computeViewGeometry(docW_, docH_, pxScale(), viewW_, viewH_); }

    // Canvas-local position -> document units. Mirrors where the canvas puts
    // the page (ignoring the sub-pixel device rounding it applies).
    Point toDoc(float x, float y) const
    {
        const ViewGeometry g = geometry();
        const float k = pxScale();
        return {(x + scrollX_ - g.offX - kViewMargin) / k,
                (y + scrollY_ - g.offY - kViewMargin) / k};
    }

    // The part of the page the canvas shows, in document units and held inside the
    // page; empty when the view has no size yet.
    DocBox visibleDocBox() const
    {
        const ViewGeometry g = geometry();
        const Point a = toDoc(0.0f, 0.0f), b = toDoc(g.availW, g.availH);
        return {std::clamp(a.x, 0.0f, docW_), std::clamp(a.y, 0.0f, docH_), std::clamp(b.x, 0.0f, docW_),
                std::clamp(b.y, 0.0f, docH_)};
    }

    // Where the thumbnail panel sits in the canvas right now (navigator.hpp).
    NavigatorLayout navigator() const
    {
        const ViewGeometry g = geometry();
        return navigatorLayout(docW_, docH_, g.availW, g.availH);
    }

    // Document units -> canvas-local position: the inverse of toDoc.
    Point toLocal(Point doc) const
    {
        const ViewGeometry g = geometry();
        const float k = pxScale();
        return {doc.x * k + kViewMargin + g.offX - scrollX_, doc.y * k + kViewMargin + g.offY - scrollY_};
    }

    // ---- Zoom (viewport.cpp) ---------------------------------------------------

    // Changes the zoom so that the document point under the canvas-local
    // position (ax, ay) stays under it.
    void zoomAbout(float newZoom, float ax, float ay);

    // Zooms about the middle of the visible area (buttons and shortcuts).
    void zoomAboutCenter(float newZoom);

    // A notched wheel steps by kWheelZoomStep per event; a trackpad (precise)
    // zooms continuously in proportion to the pixel delta. +dy = wheel down =
    // zoom out. (x, y) is the canvas-local pointer position.
    void zoomWithWheel(float dy, bool precise, float x, float y);

    // Shrinks the page to fit the view (never enlarges past 100%). If the view
    // size is not known yet the fit stays pending and runs on setViewSize().
    void requestFit();

    // The page changed size (New, Open): the view fits the new page, like Fit.
    // Does nothing when the size is the same, so the user's zoom is kept.
    void setDocSize(float w, float h);

    // ---- Canvas reports (viewport.cpp) -------------------------------------------

    // Call from the canvas's layout callback with its final size.
    void setViewSize(float w, float h);

    // Call from the canvas's paint callback. The display scale is only known
    // there, so on the first paint, or after the window moves to a monitor with
    // another scale, adapt: keep the same document point scrolled into view and
    // run a pending fit now that the view's size in device pixels is known.
    void setDpr(float dpr);

    // ---- Scrollbars and panning (viewport_drag.cpp) ------------------------------

    Thumb verticalThumb(const ViewGeometry& g) const
    {
        return scrollbarThumb(g.availH, g.ch, scrollY_, g.maxY);
    }
    Thumb horizontalThumb(const ViewGeometry& g) const
    {
        return scrollbarThumb(g.availW, g.cw, scrollX_, g.maxX);
    }

    // A press on a scrollbar starts a thumb drag, or pages on the track.
    // Returns true if the press landed on a scrollbar and was consumed.
    bool pressScrollbar(float x, float y);

    // A press inside the thumbnail panel centers the view on the point it means and
    // starts a drag that keeps doing so (ViewDrag::Navigator). False when the press is
    // not on the panel (or the panel is not shown); the caller decides whether the
    // thumbnail is switched on.
    bool pressNavigator(float x, float y);

    // Scrolls so that the document point `doc` is in the middle of the visible area,
    // as far as the scroll range allows (a page that fits stays centered).
    void centerOn(Point doc);

    // Scrolls by (dx, dy) logical units (the wheel, Paint's way); +dy shows lower
    // parts of the page. Clamped like every scroll.
    void scrollBy(float dx, float dy);

    void beginPan(float x, float y);
    void dragTo(float x, float y);
    void endDrag() { drag_ = ViewDrag::None; }

private:
    void touch() { ++revision_; }
    void clampScroll();
    void fit();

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
