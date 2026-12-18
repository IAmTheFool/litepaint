#pragma once
#include <optional>
#include "core/document/painter.hpp"
#include "core/tools/tool.hpp"

// Points closer than this to the previous point of a stroke are dropped. In
// logical (screen) units, so the stroke density looks the same at any zoom.
inline constexpr float kPenMinSpacing = 1.5f;

// What the pen and the eraser share: a gesture is ONE edit of the Artwork and ONE
// stroke painted by ONE Painter, from the press to the release. The brush (color,
// width, opacity) and the smoothing flag are read at the press. A derived tool says
// what color it paints and how a point is joined to the last one.
//
// A cancelled gesture keeps what was drawn so far: it ends like a release.
class FreehandTool : public Tool
{
public:
    void pointerDown(ToolContext& ctx, Point docPos, const PointerInfo&) override
    {
        finish(); // an edit left open by a gesture that never ended
        artwork_ = &ctx.art;
        ctx.art.beginEdit();
        painter_.emplace(ctx.art, paintColor(ctx), paintMode(ctx));
        width_ = ctx.brush.width;
        smooth_ = smoothEdges(ctx);
        last_ = docPos;
        begin(*painter_, docPos);
    }

    void pointerMove(ToolContext& ctx, Point docPos, const PointerInfo&) override
    {
        // Does nothing when the edit was closed behind our back (Clear).
        if (!painter_ || !painter_->alive())
            return;
        const float minDist = kPenMinSpacing / ctx.pxScale;
        const float dx = docPos.x - last_.x, dy = docPos.y - last_.y;
        if (dx * dx + dy * dy < minDist * minDist)
            return;
        extend(*painter_, last_, docPos);
        last_ = docPos;
    }

    void pointerUp(ToolContext&, Point, const PointerInfo&) override { finish(); }
    void cancel(ToolContext&) override { finish(); }

protected:
    // The color this tool paints with (its alpha is the opacity).
    virtual Rgba8 paintColor(const ToolContext& ctx) const = 0;
    // Whether the paint is laid over the picture (the default) or takes it away (the eraser, when
    // it erases to transparent).
    virtual PaintMode paintMode(const ToolContext&) const { return PaintMode::Over; }
    // Whether this gesture uses smooth (anti-aliased) lines.
    virtual bool smoothEdges(const ToolContext& ctx) const = 0;
    // The first point (a click leaves a dot of the brush's size).
    virtual void begin(Painter& painter, Point p) = 0;
    // A new point, at least the spacing away from `from`, the one before it.
    virtual void extend(Painter& painter, Point from, Point to) = 0;
    // The pointer is up: finish the path.
    virtual void end(Painter&) {}

    float width() const { return width_; }
    bool smooth() const { return smooth_; }

private:
    void finish()
    {
        if (!painter_)
            return;
        if (painter_->alive())
        {
            end(*painter_);
            art().commitEdit();
        }
        painter_.reset();
    }
    // The Artwork this gesture started on; the context is gone by the release.
    Artwork& art() { return *artwork_; }

    std::optional<Painter> painter_;
    Artwork* artwork_ = nullptr;
    Point last_;
    float width_ = 1.0f;
    bool smooth_ = true;
};
