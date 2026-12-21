#pragma once
#include <functional>
#include <string>
#include "liteui.hpp"
#include "ui/damage_poller.hpp"
#include "state/app_state.hpp"
#include "state/status_text.hpp"
#include "core/viewport/zoom_slider.hpp"
#include "ui/widgets/bar.hpp"
#include "ui/widgets/slider.hpp"

// The status bar at the bottom, Paint's way: on the left the notice (open/save
// results) or else the title; then, in fixed-width fields so nothing jitters, the
// pointer position, the selection size (only while something is selected), the
// picture size, the memory the document holds, and the zoom: a percentage and a slider. All of it is read live
// from AppState. The View tab can hide the whole bar.
class InfoBar
{
public:
    InfoBar(AppState& state, DamagePoller& damage) : bar_(makeBar(28))
    {
        // The View tab's Status bar switch; a hidden bar gives its height back to the canvas.
        bar_.style.display = [&state] { return state.viewOptions.statusBar() ? Display::Flex : Display::None; };
        bar_.addChild(makeText(
            [&state]
            {
                std::string n = state.notice.current();
                return n.empty() ? documentText(state) : n;
            }));

        View spacer;
        spacer.style.flexGrow = 1;
        bar_.addChild(std::move(spacer));

        bar_.addChild(makeField([&state] { return cursorText(state); }, 110, "Pointer position (pixels)"));
        bar_.addChild(makeField([&state] { return selectionText(state); }, 100, "Selection size"));
        bar_.addChild(makeField([&state] { return imageSizeText(state); }, 120, "Picture size"));
        bar_.addChild(makeField([&state] { return memoryText(state); }, 120,
                                "Memory the document holds: all layers plus the undo steps. The window's own copy and the program are not counted"));
        bar_.addChild(makeField([&state] { return zoomText(state.viewport); }, 52, "Zoom"));
        bar_.addChild(makeSlider(damage, 140, [&state] { return zoomToSlider(state.viewport.zoom()); },
                                 [&state](float t) { state.viewport.zoomAboutCenter(sliderToZoom(t)); }));
    }
    InfoBar(const InfoBar&) = delete;
    InfoBar& operator=(const InfoBar&) = delete;

    View& view() { return bar_; }

private:
    static Text makeText(std::function<std::string()> label)
    {
        Text t;
        t.label = std::move(label);
        t.fontSize = 13;
        t.color = Color{200, 200, 200};
        return t;
    }

    // A fixed-width box, so the text on its right does not jitter while the numbers change length.
    static View makeField(std::function<std::string()> label, float width, const char* tooltip)
    {
        View box;
        box.style.width = Size::pixel(width);
        box.style.flexShrink = 0;
        box.tooltip = tooltip;
        box.addChild(makeText(std::move(label)));
        return box;
    }

    View bar_;
};
