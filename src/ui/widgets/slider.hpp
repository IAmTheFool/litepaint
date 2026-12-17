#pragma once
#include <algorithm>
#include <functional>
#include <memory>
#include <utility>
#include "liteui.hpp"
#include "ui/damage_poller.hpp"

// A horizontal slider drawn on a canvas. The value is a position t in 0..1;
// what t means (a size, a percentage) is up to the caller, through `get` and
// `set`. `get` is polled every frame, so the thumb follows changes made
// elsewhere (a shortcut, a preset button) without a rebuild.
// `active`, when given, says whether the slider can be seen (it is in a hidden ribbon tab,
// say); while it cannot, the slider reports no damage, because it is never painted and
// would otherwise look stale every frame.
inline View makeSlider(DamagePoller& damage, float width, std::function<float()> get, std::function<void(float)> set,
                       std::function<bool()> active = {})
{
    struct State
    {
        float lastPainted = -1.0f; // forces the first paint
        bool dragging = false;
    };
    auto st = std::make_shared<State>();
    static constexpr float kHeight = 22, kThumb = 8, kTrackH = 4;

    View v;
    v.isCanvas = true;
    v.style.width = Size::pixel(width);
    v.style.height = Size::pixel(kHeight);
    v.style.flexShrink = 0;
    v.style.cursor = Cursor::Pointer;

    v.onPaint = [get, st](CanvasContext& ctx)
    {
        const float w = ctx.width(), h = ctx.height();
        const float t = std::clamp(get(), 0.0f, 1.0f);
        const float x = kThumb + t * (w - 2 * kThumb); // thumb center
        const float ty = (h - kTrackH) / 2;
        ctx.beginPath();
        ctx.roundRect(kThumb, ty, w - 2 * kThumb, kTrackH, kTrackH / 2);
        ctx.setFillColor(Color{95, 95, 100, 255});
        ctx.fill();
        ctx.beginPath();
        ctx.roundRect(kThumb, ty, x - kThumb, kTrackH, kTrackH / 2);
        ctx.setFillColor(Color{70, 150, 240, 255});
        ctx.fill();
        ctx.beginPath();
        ctx.arc(x, h / 2, kThumb - 1, 0, 6.2831853f);
        ctx.setFillColor(Color{235, 235, 235, 255});
        ctx.fill();
        st->lastPainted = t;
    };
    v.canvasDamage = damage.watch(
        [get, st, active]
        {
            if (active && !active())
                return false;
            return std::clamp(get(), 0.0f, 1.0f) != st->lastPainted;
        });

    auto pick = [set, width](const PointerEvent& e)
    {
        const float usable = width - 2 * kThumb;
        set(usable > 0 ? std::clamp((e.x - kThumb) / usable, 0.0f, 1.0f) : 0.0f);
    };
    v.onPointerDown = [st, pick](PointerEvent& e)
    {
        st->dragging = true;
        pick(e);
        e.stopPropagation();
    };
    v.onPointerMove = [st, pick](PointerEvent& e)
    {
        if (st->dragging && e.held(MouseButton::Left))
            pick(e);
    };
    v.onPointerUp = [st](PointerEvent&) { st->dragging = false; };
    v.onPointerCancel = [st](PointerEvent&) { st->dragging = false; };
    return v;
}
