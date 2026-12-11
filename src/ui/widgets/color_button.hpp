#pragma once
#include <memory>
#include "liteui.hpp"
#include "ui/damage_poller.hpp"
#include "state/app_state.hpp"
#include "ui/color_convert.hpp"

// The button that opens the color picker popup: a rainbow tile with the brush's
// current color in the middle, so it reads as "pick a color" and not as one more
// palette swatch. The color is read live (it follows swatches, the picker and
// the hex field), and the tile repaints when it changes.
inline View makeColorButton(AppState& state, DamagePoller& damage)
{
    auto lastPainted = std::make_shared<Rgba8>(Rgba8{0, 0, 0, 0});
    auto painted = std::make_shared<bool>(false);
    static constexpr float kSize = 30;

    View v;
    v.isCanvas = true;
    v.style.width = Size::pixel(kSize);
    v.style.height = Size::pixel(kSize);
    v.style.flexShrink = 0;
    v.style.cursor = Cursor::Pointer;
    v.tooltip = "Pick a color";
    v.onPaint = [&state, lastPainted, painted](CanvasContext& ctx)
    {
        const float w = ctx.width(), h = ctx.height();
        CanvasGradient rainbow = CanvasGradient::linear(0, 0, w, h);
        const Color stops[] = {Color{230, 60, 60}, Color{245, 190, 40}, Color{80, 190, 90},
                               Color{60, 160, 230}, Color{150, 80, 210}};
        for (int i = 0; i < 5; ++i)
            rainbow.addColorStop(static_cast<float>(i) / 4.0f, stops[i]);
        ctx.beginPath();
        ctx.roundRect(0, 0, w, h, 7);
        ctx.setFillGradient(rainbow);
        ctx.fill();

        ctx.beginPath(); // the current color, framed so it shows on any color
        ctx.roundRect(6, 6, w - 12, h - 12, 4);
        ctx.setFillColor(toColor(state.brush.color));
        ctx.fill();
        ctx.setStrokeColor(Color{255, 255, 255, 255});
        ctx.setLineWidth(2);
        ctx.stroke();

        *lastPainted = state.brush.color;
        *painted = true;
    };
    v.canvasDamage = damage.watch([&state, lastPainted, painted]
                                  { return !*painted || !(*lastPainted == state.brush.color); });
    v.onClick = [&state] { state.openOverlay(Overlay::ColorPicker); };
    // clang-analyzer-core.StackAddressEscape is a false positive here: MSVC's std::function
    // keeps a pointer to its own inline buffer, which the analyzer reads as the address of
    // the local `v` leaving the function. The View is moved out whole.
    // NOLINTNEXTLINE(clang-analyzer-core.StackAddressEscape)
    return v;
}