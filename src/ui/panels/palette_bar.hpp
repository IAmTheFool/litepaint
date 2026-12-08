#pragma once
#include <functional>
#include <string>
#include "liteui.hpp"
#include "ui/damage_poller.hpp"
#include "state/app_state.hpp"
#include "state/status_text.hpp"
#include "ui/widgets/bar.hpp"
#include "ui/widgets/color_button.hpp"
#include "ui/widgets/size_button.hpp"
#include "ui/widgets/swatch.hpp"

// First toolbar: the color button (popup), palette, brush sizes, and the notice / zoom readout.
class PaletteBar
{
public:
    PaletteBar(AppState& state, DamagePoller& damage) : bar_(makeBar(48))
    {
        bar_.style.gap = 6;
        bar_.addChild(makeColorButton(state, damage)); // opens the color picker popup
        for (const Rgba8& c : kPalette)
            bar_.addChild(makeSwatch(c, state.brush));

        View gap;
        gap.style.width = Size::pixel(10);
        gap.style.flexShrink = 0;
        bar_.addChild(std::move(gap));

        for (const BrushSize& s : kBrushSizes)
            bar_.addChild(makeSizeButton(s.diameter, s.width, state.brush));

        View spacer;
        spacer.style.flexGrow = 1;
        bar_.addChild(std::move(spacer));

        // The readout doubles as the notice line (open/save results).
        Text status;
        status.label = std::function<std::string()>(
            [&state]
            {
                std::string n = state.notice.current();
                if (!n.empty())
                    return n;
                return zoomText(state.viewport);
            });
        status.fontSize = 14;
        status.color = Color{200, 200, 200};
        bar_.addChild(status);
    }
    PaletteBar(const PaletteBar&) = delete;
    PaletteBar& operator=(const PaletteBar&) = delete;

    View& view() { return bar_; }

private:
    View bar_;
};
