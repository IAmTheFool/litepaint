#pragma once
#include <cmath>
#include <functional>
#include <string>
#include "liteui.hpp"
#include "ui/damage_poller.hpp"
#include "state/app_state.hpp"
#include "ui/widgets/bar.hpp"
#include "ui/widgets/brush_preview.hpp"
#include "ui/widgets/slider.hpp"

// Second toolbar: the brush's live preview, the size slider and the opacity
// slider, each with its value. The three size presets stay in the palette bar.
class BrushBar
{
public:
    BrushBar(AppState& state, DamagePoller& damage) : bar_(makeBar(44))
    {
        bar_.style.gap = 8;
        bar_.addChild(makeBrushPreview(state, damage));

        addLabel("Size", 34);
        bar_.addChild(makeSlider(damage, 150, [&state] { return widthToSlider(state.brush.width); },
                                 [&state](float t) { state.brush.setWidth(sliderToWidth(t)); }));
        addValue([&state] { return std::to_string(static_cast<int>(std::lround(state.brush.width))); }, 30);

        View gap;
        gap.style.width = Size::pixel(14);
        gap.style.flexShrink = 0;
        bar_.addChild(std::move(gap));

        addLabel("Opacity", 52);
        bar_.addChild(makeSlider(damage, 150, [&state] { return opacityToSlider(state.brush.opacity); },
                                 [&state](float t) { state.brush.setOpacity(sliderToOpacity(t)); }));
        addValue([&state]
                 { return std::to_string(static_cast<int>(std::lround(state.brush.opacity * 100.0f))) + "%"; },
                 40);
    }
    BrushBar(const BrushBar&) = delete;
    BrushBar& operator=(const BrushBar&) = delete;

    View& view() { return bar_; }

private:
    void addLabel(const std::string& text, float width)
    {
        View box;
        box.style.width = Size::pixel(width);
        box.style.flexShrink = 0;
        Text t;
        t.label = text;
        t.fontSize = 13;
        t.color = Color{170, 170, 175};
        box.addChild(t);
        bar_.addChild(std::move(box));
    }

    // A value that follows the brush, in a fixed-width box so the bar does not jitter.
    void addValue(std::function<std::string()> value, float width)
    {
        View box;
        box.style.width = Size::pixel(width);
        box.style.flexShrink = 0;
        Text t;
        t.label = std::move(value);
        t.fontSize = 13;
        t.color = Color{220, 220, 225};
        box.addChild(t);
        bar_.addChild(std::move(box));
    }

    View bar_;
};
