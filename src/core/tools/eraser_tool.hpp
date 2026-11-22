#pragma once
#include "core/tools/pen_tool.hpp"

// Erases by drawing strokes in the page colour, with the brush's width.
// Limitation : it paints white, it does not make pixels
// transparent (see docs/known-issues.md). It is a pen whose colour is fixed,
// so it inherits everything else (spacing, closing, cancel) from PenTool.
class EraserTool final : public PenTool
{
public:
    void pointerDown(ToolContext& ctx, Point docPos, const PointerInfo&) override
    {
        ctx.drawing.beginStroke(docPos, kPageColor, ctx.brush.width);
    }

    bool usesColor() const override { return false; }
};
