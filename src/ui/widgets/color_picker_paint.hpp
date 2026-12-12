#pragma once
#include "liteui.hpp"
#include "core/color/hsv.hpp"
#include "ui/color_convert.hpp"

// How the color picker's two canvases look, for a given color. Drawing only: no
// state and no events (those are in ui/panels/edit_colors_dialog.hpp and ui/widgets/spectrum_views.hpp).

// The saturation/value square: the pure hue, fading to white to the left and to
// black at the bottom, with a ring marking the color. `hsv` is the picked color.
inline void paintColorSquare(CanvasContext& ctx, const Hsv& hsv)
{
    const float w = ctx.width(), h = ctx.height();
    ctx.setFillColor(toColor(toRgba(Hsv{hsv.h, 1, 1})));
    ctx.fillRect(0, 0, w, h);
    CanvasGradient toWhite = CanvasGradient::linear(0, 0, w, 0); // saturation
    toWhite.addColorStop(0, Color{255, 255, 255, 255});
    toWhite.addColorStop(1, Color{255, 255, 255, 0});
    ctx.setFillGradient(toWhite);
    ctx.fillRect(0, 0, w, h);
    CanvasGradient toBlack = CanvasGradient::linear(0, 0, 0, h); // value
    toBlack.addColorStop(0, Color{0, 0, 0, 0});
    toBlack.addColorStop(1, Color{0, 0, 0, 255});
    ctx.setFillGradient(toBlack);
    ctx.fillRect(0, 0, w, h);

    ctx.beginPath(); // the marker: a ring that shows on any color
    ctx.arc(hsv.s * w, (1.0f - hsv.v) * h, 6, 0, 6.2831853f);
    ctx.setStrokeColor(Color{0, 0, 0, 255});
    ctx.setLineWidth(3);
    ctx.stroke();
    ctx.setStrokeColor(Color{255, 255, 255, 255});
    ctx.setLineWidth(1.5f);
    ctx.stroke();
}

// The hue bar: every hue left to right, with a marker at `hsv.h`.
inline void paintHueBar(CanvasContext& ctx, const Hsv& hsv)
{
    const float w = ctx.width(), h = ctx.height();
    CanvasGradient g = CanvasGradient::linear(0, 0, w, 0);
    for (int i = 0; i <= 6; ++i)
        g.addColorStop(static_cast<float>(i) / 6.0f, toColor(toRgba(Hsv{static_cast<float>(i) * 60.0f, 1, 1})));
    ctx.setFillGradient(g);
    ctx.fillRect(0, 0, w, h);

    const float x = hsv.h / 360.0f * w; // the marker: a bar with an outline
    ctx.setFillColor(Color{0, 0, 0, 255});
    ctx.fillRect(x - 2.5f, 0, 5, h);
    ctx.setFillColor(Color{255, 255, 255, 255});
    ctx.fillRect(x - 1.0f, 0, 2, h);
}
