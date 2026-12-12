#pragma once
#include <memory>
#include "liteui.hpp"
#include "ui/damage_poller.hpp"
#include "state/app_state.hpp"
#include "core/color/color_editor.hpp"
#include "ui/widgets/color_picker_paint.hpp"

// The two canvases of the Edit Colors dialog that pick a color by dragging: the
// saturation/value square and the hue bar. They repaint when the working color
// changes or the dialog is opened again (compared through their own counters).
namespace spectrum_detail
{
struct Seen
{
    unsigned rev = ~0u, opening = ~0u;
    bool dragging = false;
};

inline std::shared_ptr<CanvasDamage> watchChanges(AppState& state, DamagePoller& damage, ColorEditor& editor,
                                                  const std::shared_ptr<Seen>& seen)
{
    return damage.watch(
        [&state, &editor, seen]
        {
            const unsigned o = state.overlays().openings(Overlay::EditColors);
            const bool dirty = seen->rev != editor.revision() || seen->opening != o;
            seen->rev = editor.revision();
            seen->opening = o;
            return dirty;
        });
}
} // namespace spectrum_detail

inline View makeSpectrumSquare(AppState& state, DamagePoller& damage, ColorEditor& editor, float w, float h)
{
    auto seen = std::make_shared<spectrum_detail::Seen>();
    View v;
    v.isCanvas = true;
    v.style.width = Size::pixel(w);
    v.style.height = Size::pixel(h);
    v.style.flexShrink = 0;
    v.style.cursor = Cursor::Crosshair;
    v.onPaint = [&editor](CanvasContext& ctx) { paintColorSquare(ctx, editor.picker().hsv()); };
    v.canvasDamage = spectrum_detail::watchChanges(state, damage, editor, seen);
    v.onPointerDown = [&editor, seen, w, h](PointerEvent& e)
    {
        seen->dragging = true;
        editor.picker().pickSquare(e.x, e.y, w, h);
        e.stopPropagation();
    };
    v.onPointerMove = [&editor, seen, w, h](PointerEvent& e)
    {
        if (seen->dragging && e.held(MouseButton::Left))
            editor.picker().pickSquare(e.x, e.y, w, h);
    };
    v.onPointerUp = [seen](PointerEvent&) { seen->dragging = false; };
    v.onPointerCancel = [seen](PointerEvent&) { seen->dragging = false; };
    return v;
}

inline View makeHueBarView(AppState& state, DamagePoller& damage, ColorEditor& editor, float w, float h)
{
    auto seen = std::make_shared<spectrum_detail::Seen>();
    View v;
    v.isCanvas = true;
    v.style.width = Size::pixel(w);
    v.style.height = Size::pixel(h);
    v.style.flexShrink = 0;
    v.style.cursor = Cursor::Crosshair;
    v.onPaint = [&editor](CanvasContext& ctx) { paintHueBar(ctx, editor.picker().hsv()); };
    v.canvasDamage = spectrum_detail::watchChanges(state, damage, editor, seen);
    v.onPointerDown = [&editor, seen, w](PointerEvent& e)
    {
        seen->dragging = true;
        editor.picker().pickHue(e.x, w);
        e.stopPropagation();
    };
    v.onPointerMove = [&editor, seen, w](PointerEvent& e)
    {
        if (seen->dragging && e.held(MouseButton::Left))
            editor.picker().pickHue(e.x, w);
    };
    v.onPointerUp = [seen](PointerEvent&) { seen->dragging = false; };
    v.onPointerCancel = [seen](PointerEvent&) { seen->dragging = false; };
    return v;
}
