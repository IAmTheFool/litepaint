#pragma once
#include <algorithm>
#include <cmath>
#include <vector>
#include "core/raster/lines.hpp"
#include "core/raster/polygon.hpp"
#include "core/tools/shape_geometry.hpp"
#include "core/tools/staged_edit.hpp"
#include "core/tools/tool.hpp"

// The Polygon tool: corners placed one click at a time.
//
//   press and drag   the first side (later sides: the corner goes where the pointer
//                    is released)
//   click            the next corner; a rubber band from the last corner follows the
//                    pointer in between (Tool::hover)
//   Shift            snaps the side being placed to 45 degrees
//   double click, Enter, a click back on the first corner (three corners or more)
//                    close the polygon: filled with the other color if Fill is on,
//                    outlined if Outline is on, and committed as one undo step
//   Backspace        takes the last corner back
//   Escape           drops the whole polygon
//   another tool     closes and commits it (an open polyline when it has only two
//                    corners)
//
// The polygon is painted on the picture the whole time (see StagedEdit): as an open
// line through the corners while it is being placed, and closed and filled at the
// end. The colors and the brush are those of the first press.
class PolygonTool final : public Tool
{
public:
    void pointerDown(ToolContext& ctx, Point docPos, const PointerInfo& info) override
    {
        dropIfStale();
        if (!active_)
        {
            edit_.begin(ctx);
            verts_.assign(1, docPos);
            active_ = true;
        }
        else if (pressed_)
            placeCorner(ctx); // a press whose release never came
        pressed_ = true;
        follow(docPos, info.mods);
        render(false);
    }

    void pointerMove(ToolContext&, Point docPos, const PointerInfo& info) override
    {
        dropIfStale();
        if (!active_ || !pressed_)
            return;
        follow(docPos, info.mods);
        render(false);
    }

    void pointerUp(ToolContext& ctx, Point docPos, const PointerInfo& info) override
    {
        dropIfStale();
        if (!active_ || !pressed_)
            return;
        follow(docPos, info.mods);
        pressed_ = false;
        if (verts_.size() >= 3 && nearFirst(ctx, cursor_))
        {
            close();
            return;
        }
        placeCorner(ctx);
        render(false);
    }

    void hover(ToolContext&, Point docPos, const PointerInfo& info) override
    {
        dropIfStale();
        if (!active_ || pressed_)
            return;
        follow(docPos, info.mods);
        render(false);
    }

    // The gesture is abandoned: the corner being placed is not, the rest stays.
    void cancel(ToolContext&) override
    {
        dropIfStale();
        if (!active_)
            return;
        pressed_ = false;
        if (verts_.size() < 2)
            discard(); // not even a first side: nothing to keep
        else
            render(false);
    }

    void onDoubleClick(ToolContext&, Point, const PointerInfo&) override
    {
        dropIfStale();
        if (active_)
            close();
    }

    void deactivate(ToolContext&) override
    {
        dropIfStale();
        if (active_)
            close();
    }

    bool onKey(ToolContext&, const ToolKeyEvent& e) override
    {
        dropIfStale();
        if (!active_)
            return false;
        switch (e.key)
        {
        case ToolKey::Escape:
            discard();
            return true;
        case ToolKey::Enter:
            close();
            return true;
        case ToolKey::Backspace:
            if (verts_.size() <= 1)
                discard();
            else
            {
                verts_.pop_back();
                pressed_ = false;
                cursor_ = verts_.back();
                render(false);
            }
            return true;
        case ToolKey::Delete:
            break;
        }
        return false;
    }

    bool hasPending() const override { return active_ && edit_.alive(); }

    // A handle on the first corner, once clicking there would close the polygon.
    void overlay(const ToolContext&, ToolOverlay& out) const override
    {
        if (active_ && edit_.alive() && verts_.size() >= 3)
            out.handle(verts_.front());
    }

private:
    void dropIfStale()
    {
        if (active_ && !edit_.alive())
        {
            edit_.release();
            active_ = false;
            pressed_ = false;
            verts_.clear();
        }
    }

    // Where the corner being placed would go: the pointer, snapped by Shift.
    void follow(Point pos, const PointerMods& mods)
    {
        cursor_ = (mods.shift && !verts_.empty()) ? shape::constrainLine(verts_.back(), pos) : pos;
    }

    // Whether `p` is on the first corner, within a few screen units.
    bool nearFirst(const ToolContext& ctx, Point p) const
    {
        const float reach = kCloseReach / std::max(ctx.pxScale, 1.0e-6f);
        return std::hypot(p.x - verts_.front().x, p.y - verts_.front().y) <= reach;
    }

    // The corner at the pointer, unless it is on the same pixel as the last one (the
    // second click of a double click, a click that did not move).
    void placeCorner(const ToolContext&)
    {
        if (verts_.size() == 1 && !pressedMoved())
            return; // a click: the first corner is all there is so far
        if (raster::pixelOf(cursor_.x) != raster::pixelOf(verts_.back().x) ||
            raster::pixelOf(cursor_.y) != raster::pixelOf(verts_.back().y))
            verts_.push_back(cursor_);
    }

    // The first side only counts when the drag was longer than a click.
    bool pressedMoved() const
    {
        return std::hypot(cursor_.x - verts_.front().x, cursor_.y - verts_.front().y) >= kMinSide;
    }

    void close()
    {
        if (verts_.size() >= 3)
            render(true);
        else
            render(false, /*withCursor=*/false);
        edit_.commit();
        active_ = false;
        pressed_ = false;
        verts_.clear();
    }

    void discard()
    {
        edit_.abort();
        active_ = false;
        pressed_ = false;
        verts_.clear();
    }

    // Paints the polygon. Closed: filled and outlined as the options say. Open: a line
    // through the corners, and on to the pointer while it moves.
    void render(bool closed, bool withCursor = true)
    {
        edit_.takeOff();
        if (!edit_.alive() || verts_.empty())
            return;
        const ShapeStyle& style = edit_.style();
        std::vector<Point> pts = verts_;
        if (!closed && withCursor)
            pts.push_back(cursor_);
        if (closed)
        {
            std::vector<raster::Vertex> corners;
            corners.reserve(pts.size());
            for (const Point p : pts)
                corners.push_back(raster::Vertex{raster::pixelOf(p.x), raster::pixelOf(p.y)});
            if (style.options.fill)
                edit_.fill().draw(
                    [&](Painter& sink)
                    {
                        raster::fillPolygon(sink, corners, sink.clip());
                        if (!style.options.outline) // the edge of a fill-only shape, as for the box shapes
                            raster::strokePolygon(sink, raster::Stamp::round(1), corners, sink.clip());
                    });
            if (!style.options.outline)
                return;
            pts.push_back(pts.front());
        }
        edit_.outline().draw(
            [&](Painter& sink)
            {
                for (std::size_t i = 0; i + 1 < pts.size(); ++i)
                {
                    if (style.smooth)
                        raster::capsule(sink, raster::toFixed(pts[i].x, pts[i].y), raster::toFixed(pts[i + 1].x, pts[i + 1].y),
                                        raster::capsuleRadius(style.width), sink.clip());
                    else
                        raster::stampLine(sink, style.stamp, raster::pixelOf(pts[i].x), raster::pixelOf(pts[i].y),
                                          raster::pixelOf(pts[i + 1].x), raster::pixelOf(pts[i + 1].y), sink.clip());
                }
            });
    }

    static constexpr float kCloseReach = 6.0f; // screen units: a click this near the first corner closes
    static constexpr float kMinSide = 0.5f;    // document units

    bool active_ = false;  // corners have been placed and the polygon is not closed
    bool pressed_ = false; // the pointer is down
    StagedEdit edit_;
    std::vector<Point> verts_; // the corners placed so far
    Point cursor_;             // where the next corner would go
};
