#pragma once
#include "core/tools/tool.hpp"

// Paint's Magnifier: a left click zooms in one step about the point, a right click
// zooms out (the steps are core/viewport/zoom_steps.hpp). The zoom is the view's,
// not the document's, so the tool only asks (ToolRequests::zoom) and the app
// zooms. It changes no pixels and does not count as drawing with a color.
class MagnifierTool final : public Tool
{
public:
    void pointerDown(ToolContext& ctx, Point p, const PointerInfo& info) override
    {
        if (!ctx.requests || (info.button != PointerButton::Left && info.button != PointerButton::Right))
            return;
        ctx.requests->zoom = ZoomRequest{p, info.button == PointerButton::Left};
    }

    void pointerMove(ToolContext&, Point, const PointerInfo&) override {}
    void pointerUp(ToolContext&, Point, const PointerInfo&) override {}
    void cancel(ToolContext&) override {}

    bool usesColor() const override { return false; }
};
