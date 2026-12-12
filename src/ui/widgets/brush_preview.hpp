#pragma once
#include <algorithm>
#include <memory>
#include "liteui.hpp"
#include "ui/damage_poller.hpp"
#include "state/app_state.hpp"
#include "ui/color_convert.hpp"

// A small white square with a dot the size of the brush as it looks on screen
// right now (so zooming changes it), in the stroke color with its opacity. It
// repaints when the width, color, opacity or zoom change.
inline View makeBrushPreview(AppState& state, DamagePoller& damage)
{
    struct State
    {
        float width = -1, opacity = -1, pxScale = -1;
        Rgba8 color{};
    };
    auto st = std::make_shared<State>();
    static constexpr float kBox = 40, kMaxDot = 34;

    View v;
    v.isCanvas = true;
    v.style.width = Size::pixel(kBox);
    v.style.height = Size::pixel(kBox);
    v.style.flexShrink = 0;
    v.tooltip = "Brush preview";
    v.onPaint = [&state, st](CanvasContext& ctx)
    {
        ctx.beginPath();
        ctx.roundRect(0, 0, ctx.width(), ctx.height(), 6);
        ctx.setFillColor(toColor(kPageColor));
        ctx.fill();
        const float d = std::clamp(state.brush.width * state.viewport.pxScale(), 1.0f, kMaxDot);
        ctx.beginPath();
        ctx.arc(ctx.width() / 2, ctx.height() / 2, d / 2, 0, 6.2831853f);
        ctx.setFillColor(toColor(state.brush.strokeColor(state.colors.color1)));
        ctx.fill();
        ctx.setStrokeColor(Color{120, 120, 125, 90}); // a faint ring: shows the size of a white brush
        ctx.setLineWidth(1);
        ctx.stroke();
        st->width = state.brush.width;
        st->opacity = state.brush.opacity;
        st->pxScale = state.viewport.pxScale();
        st->color = state.colors.color1;
    };
    v.canvasDamage = damage.watch(
        [&state, st]
        {
            return st->width != state.brush.width || st->opacity != state.brush.opacity ||
                   st->pxScale != state.viewport.pxScale() || !(st->color == state.colors.color1);
        });
    return v;
}
