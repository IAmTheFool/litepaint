#pragma once
#include <algorithm>
#include <cmath>
#include <vector>
#include "core/raster/lines.hpp"
#include "core/tools/shape_geometry.hpp"
#include "core/tools/staged_edit.hpp"
#include "core/tools/tool.hpp"

namespace shape
{
// The cubic Bezier curve from p0 to p3 with control points c1 and c2, as a polyline
// of 8 to 400 points (about one per 3 pixels of the control polygon). The first point
// is p0 and the last is exactly p3.
inline std::vector<Point> flattenCubic(Point p0, Point c1, Point c2, Point p3)
{
    auto dist = [](Point a, Point b) { return std::hypot(b.x - a.x, b.y - a.y); };
    const float len = dist(p0, c1) + dist(c1, c2) + dist(c2, p3);
    const int n = std::isfinite(len) ? std::clamp(static_cast<int>(std::ceil(len / 3.0f)), 8, 400) : 8;
    std::vector<Point> pts;
    pts.reserve(static_cast<std::size_t>(n) + 1);
    pts.push_back(p0);
    for (int k = 1; k < n; ++k)
    {
        const float t = static_cast<float>(k) / static_cast<float>(n), u = 1.0f - t;
        const float a = u * u * u, b = 3 * u * u * t, c = 3 * u * t * t, d = t * t * t;
        pts.push_back(Point{a * p0.x + b * c1.x + c * c2.x + d * p3.x, a * p0.y + b * c1.y + c * c2.y + d * p3.y});
    }
    pts.push_back(p3);
    return pts;
}

// The control point of the cubic curve p0 -> p1 that is the same curve as the
// quadratic one with control point q (a third of the way to q from each end).
inline Point quadToCubic(Point from, Point q) { return Point{from.x + 2.0f * (q.x - from.x) / 3.0f, from.y + 2.0f * (q.y - from.y) / 3.0f}; }
} // namespace shape

// The Curve tool: a line, bent by up to two drags.
//
//   1. drag out the line (Shift snaps it to 45 degrees, Alt draws from the middle)
//   2. drag anywhere: the line bends toward the pointer, as a quadratic curve
//   3. drag again: the second control point goes to the pointer (a cubic curve),
//      and the curve is done
//
// Every press after the line is a bend, so there is no "click elsewhere". The curve
// is committed by its second bend, by Enter, or when another tool is chosen; Escape
// drops it. It is an outline only, in the color of the button that drew the line;
// the shape options' Outline and Fill do not apply. The curve is painted on the
// picture the whole time (see StagedEdit), one undo step when it ends.
class CurveTool final : public Tool
{
public:
    void pointerDown(ToolContext& ctx, Point docPos, const PointerInfo&) override
    {
        dropIfStale();
        if (stage_ == Stage::Line || stage_ == Stage::Bending)
            endGesture(ctx); // a press whose release never came
        if (stage_ == Stage::Idle)
        {
            edit_.begin(ctx);
            start_ = end_ = docPos;
            p0_ = p3_ = docPos;
            bends_ = 0;
            stage_ = Stage::Line;
        }
        else // Waiting: this press bends the curve
        {
            keep1_ = c1_;
            keep2_ = c2_;
            stage_ = Stage::Bending;
            bendTo(docPos);
        }
    }

    void pointerMove(ToolContext& ctx, Point docPos, const PointerInfo& info) override
    {
        dropIfStale();
        if (stage_ == Stage::Line)
            lineTo(ctx, docPos, info.mods);
        else if (stage_ == Stage::Bending)
            bendTo(docPos);
    }

    void pointerUp(ToolContext& ctx, Point docPos, const PointerInfo& info) override
    {
        dropIfStale();
        if (stage_ == Stage::Line)
        {
            lineTo(ctx, docPos, info.mods);
            endGesture(ctx);
        }
        else if (stage_ == Stage::Bending)
        {
            bendTo(docPos);
            endGesture(ctx);
        }
    }

    // The gesture is abandoned: a line being dragged goes away, a bend goes back.
    void cancel(ToolContext&) override
    {
        dropIfStale();
        if (stage_ == Stage::Line)
            discard();
        else if (stage_ == Stage::Bending)
        {
            c1_ = keep1_;
            c2_ = keep2_;
            stage_ = Stage::Waiting;
            render();
        }
    }

    void deactivate(ToolContext& ctx) override
    {
        dropIfStale();
        if (stage_ == Stage::Line || stage_ == Stage::Bending)
            endGesture(ctx);
        if (stage_ != Stage::Idle)
            finish();
    }

    bool onKey(ToolContext& ctx, const ToolKeyEvent& e) override
    {
        dropIfStale();
        if (stage_ == Stage::Idle)
            return false;
        if (e.key == ToolKey::Escape)
        {
            discard();
            return true;
        }
        if (e.key == ToolKey::Enter)
        {
            if (stage_ == Stage::Line || stage_ == Stage::Bending)
                endGesture(ctx);
            if (stage_ != Stage::Idle)
                finish();
            return true;
        }
        return false;
    }

    bool hasPending() const override { return stage_ != Stage::Idle && edit_.alive(); }

private:
    enum class Stage
    {
        Idle,
        Line,    // the pointer is down, dragging out the line
        Waiting, // the line (or the first bend) is there; the next press bends it
        Bending, // the pointer is down, bending
    };

    void dropIfStale()
    {
        if (stage_ != Stage::Idle && !edit_.alive())
        {
            edit_.release();
            stage_ = Stage::Idle;
        }
    }

    void lineTo(const ToolContext& ctx, Point pos, const PointerMods& mods)
    {
        end_ = mods.shift ? shape::constrainLine(start_, pos) : pos;
        p0_ = mods.alt ? Point{2 * start_.x - end_.x, 2 * start_.y - end_.y} : start_;
        p3_ = end_;
        c1_ = p0_;
        c2_ = p3_;
        const float dx = p3_.x - p0_.x, dy = p3_.y - p0_.y;
        long_ = std::sqrt(dx * dx + dy * dy) >= kShapeMinDrag / ctx.pxScale;
        render();
    }

    // The pointer is at `pos` while bending: the first bend is a quadratic curve with
    // its control point there, the second moves the second control point there.
    void bendTo(Point pos)
    {
        if (bends_ == 0)
        {
            c1_ = shape::quadToCubic(p0_, pos);
            c2_ = shape::quadToCubic(p3_, pos);
        }
        else
        {
            c1_ = keep1_;
            c2_ = pos;
        }
        render();
    }

    // The pointer is up: the line is settled (or dropped when it is too short), or
    // the bend is, and the second bend ends the curve.
    void endGesture(ToolContext&)
    {
        if (stage_ == Stage::Line)
        {
            if (!long_ || !edit_.alive())
            {
                discard();
                return;
            }
            stage_ = Stage::Waiting;
        }
        else if (stage_ == Stage::Bending)
        {
            ++bends_;
            if (bends_ >= 2)
            {
                finish();
                return;
            }
            stage_ = Stage::Waiting;
        }
    }

    void finish()
    {
        edit_.commit();
        stage_ = Stage::Idle;
    }

    void discard()
    {
        edit_.abort();
        stage_ = Stage::Idle;
    }

    void render()
    {
        edit_.takeOff();
        if (!edit_.alive() || (stage_ == Stage::Line && !long_))
            return;
        const ShapeStyle& style = edit_.style();
        const bool straight = bends_ == 0 && stage_ != Stage::Bending;
        const std::vector<Point> pts = straight ? std::vector<Point>{p0_, p3_} : shape::flattenCubic(p0_, c1_, c2_, p3_);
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

    Stage stage_ = Stage::Idle;
    StagedEdit edit_;
    Point start_, end_;    // the press of the line, and its pointer (after Shift)
    Point p0_, p3_;        // the ends of the curve
    Point c1_, c2_;        // its control points as shown now
    Point keep1_, keep2_;  // the control points before the bend that is being dragged
    int bends_ = 0;        // bends that are finished
    bool long_ = false;    // the line is long enough to be one
};
