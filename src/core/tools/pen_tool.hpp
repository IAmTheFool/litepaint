#pragma once
#include "core/tools/tool.hpp"

// Points closer than this to the previous point of a stroke are dropped. In
// logical (screen) units, so the stroke density looks the same at any zoom.
inline constexpr float kPenMinSpacing = 1.5f;

// Freehand drawing: one stroke per gesture, in the brush's color (with its
// opacity in the alpha) and width as they are at press time.
class PenTool : public Tool
{
public:
    void pointerDown(ToolContext& ctx, Point docPos, const PointerInfo&) override
    {
        ctx.drawing.beginStroke(docPos, ctx.brush.strokeColor(), ctx.brush.width);
    }

    void pointerMove(ToolContext& ctx, Point docPos, const PointerInfo&) override
    {
        // Does nothing when the stroke was closed behind our back (Clear).
        ctx.drawing.extendStroke(docPos, kPenMinSpacing / ctx.pxScale);
    }

    void pointerUp(ToolContext& ctx, Point, const PointerInfo&) override
    {
        ctx.drawing.endStroke();
    }

    // A cancelled gesture keeps what was drawn so far.
    void cancel(ToolContext& ctx) override { ctx.drawing.endStroke(); }
};
