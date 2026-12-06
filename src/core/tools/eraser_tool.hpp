#pragma once
#include "core/tools/pen_tool.hpp"

// Erases by drawing strokes of mode StrokeMode::Erase, with the brush's width.
// The document records "this removes what is under it"; how that looks is the
// renderer's business (today it paints the page colour, see
// docs/known-issues.md). It is a pen whose mode is fixed, so it inherits
// everything else (spacing, closing, cancel) from PenTool.
class EraserTool final : public PenTool
{
public:
    void pointerDown(ToolContext& ctx, Point docPos, const PointerInfo&) override
    {
        ctx.drawing.beginStroke(docPos, kPageColor, ctx.brush.width, StrokeMode::Erase);
    }

    bool usesColor() const override { return false; }
};
