#pragma once
#include "core/raster/lines.hpp"
#include "core/tools/tool.hpp"

// Paint's "Pick color": the pixel under the pointer becomes Color 1 (left button)
// or Color 2 (right button), live while the button is down, and when it is
// released the tool that was in use before comes back. It changes no pixels; it
// leaves its requests in the context (ToolRequests) and the app does the rest.
// Other buttons do nothing. Outside the picture nothing is picked.
class PickerTool final : public Tool
{
public:
    void pointerDown(ToolContext& ctx, Point p, const PointerInfo& info) override { pick(ctx, p, info); }
    void pointerMove(ToolContext& ctx, Point p, const PointerInfo& info) override { pick(ctx, p, info); }

    void pointerUp(ToolContext& ctx, Point p, const PointerInfo& info) override
    {
        if (!usable(info))
            return;
        pick(ctx, p, info);
        if (ctx.requests)
            ctx.requests->backToPreviousTool = true;
    }

    void cancel(ToolContext&) override {}

    bool usesColor() const override { return false; }

private:
    static bool usable(const PointerInfo& info)
    {
        return info.button == PointerButton::Left || info.button == PointerButton::Right;
    }

    static void pick(ToolContext& ctx, Point p, const PointerInfo& info)
    {
        const int x = raster::pixelOf(p.x), y = raster::pixelOf(p.y);
        if (!ctx.requests || !usable(info) || !ctx.art.bitmap().contains(x, y))
            return;
        Rgba8 c = ctx.art.flatAt(x, y); // what you see, whichever layer it is on
        if (c.a == 0)
        {
            ctx.requests->notice = "That pixel is transparent: it has no color to pick";
            return;
        }
        c.a = 255;
        ctx.requests->pickColor = ColorPick{slotFor(info.button), c};
    }
};
