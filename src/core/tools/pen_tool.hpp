#pragma once
#include "core/geometry/smoothing.hpp"
#include "core/raster/lines.hpp"
#include "core/tools/freehand_tool.hpp"

// Freehand drawing in the brush's color, with its opacity, width and a round tip.
// Always smooth: the points the pointer gave are joined by the midpoint curves of
// core/geometry/smoothing.hpp, and each piece is drawn as short anti-aliased
// lines with round ends (raster::CapsulePath), so the stroke has no seams and a
// translucent stroke is as dark where it crosses itself as anywhere else.
class PenTool : public FreehandTool
{
protected:
    Rgba8 paintColor(const ToolContext& ctx) const override { return ctx.brush.strokeColor(ctx.color); }
    bool smoothEdges(const ToolContext&) const override { return true; }

    void begin(Painter& painter, Point p) override
    {
        smoother_.reset();
        run(painter, [&](auto& path) { path.dot(p); smoother_.add(p, path); });
    }

    void extend(Painter& painter, Point, Point to) override
    {
        run(painter, [&](auto& path) { smoother_.add(to, path); });
    }

    void end(Painter& painter) override
    {
        run(painter, [&](auto& path) { smoother_.finish(path); });
    }

private:
    template <class Fn>
    void run(Painter& painter, Fn&& fn)
    {
        painter.draw(
            [&](Painter& sink)
            {
                raster::CapsulePath<Painter> path(sink, width(), sink.clip(), cur_);
                fn(path);
                cur_ = path.cur();
            });
    }

    PathSmoother smoother_;
    raster::Fixed cur_;
};
