#include "core/viewport/viewport.hpp"

// Scrollbars, thumb drags and panning. Zoom and fit are in viewport.cpp; the
// declaration, with the units, is in viewport.hpp.

bool Viewport::pressScrollbar(float x, float y)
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

bool Viewport::pressNavigator(float x, float y)
{
    const NavigatorLayout n = navigator();
    if (!n.contains(x, y))
        return false;
    drag_ = ViewDrag::Navigator;
    centerOn(n.toDoc(x, y));
    return true;
}

void Viewport::centerOn(Point doc)
{
    const ViewGeometry g = geometry();
    const float k = pxScale();
    const float oldX = scrollX_, oldY = scrollY_;
    // The inverse of toLocal: put `doc` at the middle of the visible area.
    scrollX_ = doc.x * k + kViewMargin + g.offX - g.availW / 2.0f;
    scrollY_ = doc.y * k + kViewMargin + g.offY - g.availH / 2.0f;
    clampScroll();
    if (scrollX_ != oldX || scrollY_ != oldY)
        touch();
}

void Viewport::scrollBy(float dx, float dy)
{
    if (dx == 0.0f && dy == 0.0f)
        return;
    const float oldX = scrollX_, oldY = scrollY_;
    scrollX_ += dx;
    scrollY_ += dy;
    clampScroll();
    if (scrollX_ != oldX || scrollY_ != oldY) // at an end: nothing changed, nothing to repaint
        touch();
}

void Viewport::beginPan(float x, float y)
{
    drag_ = ViewDrag::Pan;
    dragX_ = x;
    dragY_ = y;
    dragScrollX_ = scrollX_;
    dragScrollY_ = scrollY_;
}

void Viewport::dragTo(float x, float y)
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
    case ViewDrag::Navigator:
    {
        const NavigatorLayout n = navigator();
        if (!n.shown) // the window shrank under the drag: nothing left to drag in
            drag_ = ViewDrag::None;
        else
            centerOn(n.toDoc(x, y));
        return; // centerOn clamps and touches
    }
    default:
        break;
    }
    clampScroll();
    touch();
}
