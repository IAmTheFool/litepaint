#pragma once
#include <algorithm>
#include <climits>
#include <cmath>
#include <memory>
#include <string>
#include "liteui.hpp"
#include "core/viewport/ruler_ticks.hpp"
#include "state/app_state.hpp"
#include "ui/damage_poller.hpp"
#include "ui/panels/page_geometry.hpp"

// The View tab's rulers: a strip over the canvas and a strip left of it, in document
// pixels, like Paint's. Each is its own small canvas, so the page area simply gets
// smaller while they show (the viewport learns the new size from the canvas's layout
// callback, as for any resize). They hold no state: every frame they are drawn from
// the viewport, and they repaint when it changed, when the page size did, or when
// the pointer moved to another pixel (the marker line). Where the ticks go is
// core/viewport/ruler_ticks.hpp.
//
//   top_     a row: a corner square, then the horizontal ruler
//   left()   the vertical ruler, first in the row that holds the canvas
//
// Both are hidden through Style::display while Rulers is off, so a switch rebuilds
// nothing. Pinned in memory like the other panels (their lambdas capture `state`).
inline constexpr float kRulerThickness = 20.0f;

namespace rulers_detail
{
struct Painted
{
    unsigned viewRev = ~0u;
    int docW = -1, docH = -1;
    long marker = LONG_MIN;
};

// Where the pointer is on this ruler's axis, in whole logical units; nothing while it is elsewhere.
inline long markerOf(const AppState& state, bool horizontal)
{
    if (!state.hoverValid())
        return -1;
    return std::lround(horizontal ? state.hoverX() : state.hoverY());
}

inline void draw(CanvasContext& ctx, const AppState& state, bool horizontal)
{
    const Color bg{37, 37, 40}, tick{150, 150, 155}, text{205, 205, 205}, edge{70, 70, 75}, marker{70, 150, 240};
    const float w = ctx.width(), h = ctx.height(), d = ctx.devicePixelRatio();
    ctx.setFillColor(bg);
    ctx.fillRect(0, 0, w, h);
    ctx.setFillColor(edge); // the line toward the picture
    if (horizontal)
        ctx.fillRect(0, h - 1.0f / d, w, 1.0f / d);
    else
        ctx.fillRect(w - 1.0f / d, 0, 1.0f / d, h);

    const PageGeometry pg = pageGeometry(state.viewport, state.artwork);
    const float length = std::min(horizontal ? w : h, horizontal ? pg.view.availW : pg.view.availH); // not under a scrollbar
    const auto ticks = rulerTicks(horizontal ? pg.ox : pg.oy, pg.k, length);
    auto snap = [d](float v) { return std::floor(v * d + 0.5f) / d; };

    ctx.setFont("", 10);
    ctx.setTextAlign(TextAlign::Start);
    ctx.setTextBaseline(TextBaseline::Top);
    for (const RulerTick& t : ticks)
    {
        const float len = t.level == RulerTickLevel::Major ? kRulerThickness - 2.0f : t.level == RulerTickLevel::Mid ? 9.0f : 5.0f;
        const float p = snap(t.pos);
        ctx.setFillColor(tick);
        if (horizontal)
            ctx.fillRect(p, (h - 1.0f) - len, 1.0f / d, len);
        else
            ctx.fillRect((w - 1.0f) - len, p, len, 1.0f / d);
        if (t.level != RulerTickLevel::Major)
            continue;
        ctx.setFillColor(text);
        const std::string label = std::to_string(t.value);
        if (horizontal)
            ctx.fillText(label, p + 3.0f, 1.0f);
        else
        {
            ctx.save(); // read from the bottom up, as in Paint
            ctx.translate(1.0f, p - 3.0f);
            ctx.rotate(-1.5707963f);
            ctx.fillText(label, 0.0f, 0.0f);
            ctx.restore();
        }
    }

    // Where the pointer is: one line across the ruler.
    const long m = markerOf(state, horizontal);
    if (m >= 0 && static_cast<float>(m) < length)
    {
        ctx.setFillColor(marker);
        const float p = snap(static_cast<float>(m));
        if (horizontal)
            ctx.fillRect(p, 0, 1.0f / d, h);
        else
            ctx.fillRect(0, p, w, 1.0f / d);
    }
}

inline View make(AppState& state, DamagePoller& damage, bool horizontal)
{
    auto painted = std::make_shared<Painted>();
    View v;
    v.isCanvas = true;
    v.style.flexShrink = 0;
    if (horizontal)
    {
        v.style.height = Size::pixel(kRulerThickness);
        v.style.flexGrow = 1; // the width the canvas has
    }
    else
        v.style.width = Size::pixel(kRulerThickness); // the height is the canvas's: the row stretches it
    v.onPaint = [&state, horizontal, painted](CanvasContext& ctx)
    {
        painted->viewRev = state.viewport.revision();
        painted->docW = state.artwork.width();
        painted->docH = state.artwork.height();
        painted->marker = markerOf(state, horizontal);
        draw(ctx, state, horizontal);
    };
    v.canvasDamage = damage.watch(
        [&state, horizontal, painted]
        {
            if (!state.viewOptions.rulers())
                return false; // hidden: never painted, so it would look stale every frame
            return painted->viewRev != state.viewport.revision() || painted->docW != state.artwork.width() ||
                   painted->docH != state.artwork.height() || painted->marker != markerOf(state, horizontal);
        });
    return v;
}
} // namespace rulers_detail

class Rulers
{
public:
    Rulers(AppState& state, DamagePoller& damage)
    {
        auto shown = [&state] { return state.viewOptions.rulers() ? Display::Flex : Display::None; };

        top_.style.direction = FlexDirection::Row;
        top_.style.width = Size::full();
        top_.style.height = Size::pixel(kRulerThickness);
        top_.style.flexShrink = 0;
        top_.style.display = shown;
        View corner; // above the vertical ruler
        corner.style.width = Size::pixel(kRulerThickness);
        corner.style.flexShrink = 0;
        corner.style.backgroundColor = Color{37, 37, 40};
        top_.addChild(std::move(corner));
        top_.addChild(rulers_detail::make(state, damage, true));

        left_ = rulers_detail::make(state, damage, false);
        left_.style.display = shown;
    }
    Rulers(const Rulers&) = delete;
    Rulers& operator=(const Rulers&) = delete;

    View& top() { return top_; }   // goes above the row that holds the canvas
    View& left() { return left_; } // goes first in that row

private:
    View top_;
    View left_;
};
