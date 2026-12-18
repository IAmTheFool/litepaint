#pragma once
#include "liteui.hpp"
#include "core/viewport/zoom_slider.hpp"
#include "state/app_state.hpp"
#include "state/status_text.hpp"
#include "ui/damage_poller.hpp"
#include "ui/widgets/group_box.hpp"
#include "ui/widgets/slider.hpp"
#include "ui/widgets/toggle_button.hpp"

// The View tab: Zoom (the same steps as the View menu, plus a slider and the percentage, so
// the zoom stays within reach while the status bar is hidden), Show or hide (rulers,
// gridlines, status bar, thumbnail: state/view_options.hpp) and Options.
inline View makeViewTab(AppState& state, DamagePoller& damage)
{
    auto step = [&state](float factor) { state.viewport.zoomAboutCenter(state.viewport.zoom() * factor); };
    auto never = [] { return false; };

    View zoomButtons;
    zoomButtons.style.direction = FlexDirection::Row;
    zoomButtons.style.gap = 6;
    zoomButtons.addChild(makeToggleButton("Zoom in", 76, never, [step] { step(kButtonZoomStep); }, "Zoom in (Ctrl+=)"));
    zoomButtons.addChild(makeToggleButton("Zoom out", 76, never, [step] { step(1.0f / kButtonZoomStep); }, "Zoom out (Ctrl+-)"));
    zoomButtons.addChild(makeToggleButton("100%", 60, never, [&state] { state.viewport.zoomAboutCenter(1.0f); }, "Actual size (Ctrl+1)"));
    zoomButtons.addChild(makeToggleButton("Fit", 50, never, [&state] { state.viewport.requestFit(); }, "Fit to window (Ctrl+0)"));

    View zoomSlider;
    zoomSlider.style.direction = FlexDirection::Row;
    zoomSlider.style.alignItems = Align::Center;
    zoomSlider.style.gap = 8;
    zoomSlider.addChild(makeSlider(damage, 210, [&state] { return zoomToSlider(state.viewport.zoom()); },
                                   [&state](float t) { state.viewport.zoomAboutCenter(sliderToZoom(t)); },
                                   [&state] { return state.ribbonTab == 1; })); // only while the View tab shows
    Text percent;
    percent.label = [&state] { return zoomText(state.viewport); };
    percent.fontSize = 13;
    percent.color = Color{200, 200, 200};
    zoomSlider.addChild(std::move(percent));

    View zoom;
    zoom.style.direction = FlexDirection::Column;
    zoom.style.gap = 6;
    zoom.addChild(std::move(zoomButtons));
    zoom.addChild(std::move(zoomSlider));

    // Two rows of two, all the same width so the columns line up.
    auto showButton = [&state](const char* label, ViewOption which, const char* tooltip)
    {
        return makeToggleButton(label, 92, [&state, which] { return state.viewOptions.get(which); },
                                [&state, which] { state.viewOptions.toggle(which); }, tooltip);
    };
    View showTop, showBottom;
    showTop.style.direction = showBottom.style.direction = FlexDirection::Row;
    showTop.style.gap = showBottom.style.gap = 6;
    showTop.addChild(showButton("Rulers", ViewOption::Rulers, "Rulers in pixels (Ctrl+R)"));
    showTop.addChild(showButton("Gridlines", ViewOption::Gridlines, "Pixel grid, shown at 400% zoom and above (Ctrl+G)"));
    showBottom.addChild(showButton("Status bar", ViewOption::StatusBar, "The bar at the bottom"));
    showBottom.addChild(showButton("Thumbnail", ViewOption::Thumbnail, "A small copy of the whole picture; click or drag in it to move the view"));
    View show;
    show.style.direction = FlexDirection::Column;
    show.style.gap = 6;
    show.addChild(std::move(showTop));
    show.addChild(std::move(showBottom));

    View options;
    options.style.direction = FlexDirection::Row;
    options.style.gap = 6;
    options.addChild(makeToggleButton("Wheel zooms", 100, [&state] { return state.wheelZooms; },
                                      [&state] { state.wheelZooms = !state.wheelZooms; },
                                      "On: the wheel zooms. Off: the wheel scrolls and Ctrl+wheel zooms"));
    options.addChild(makeToggleButton("Smooth edges", 100, [&state] { return state.smoothEdges; },
                                      [&state] { state.smoothEdges = !state.smoothEdges; },
                                      "Anti-alias the eraser and the shapes"));
    options.addChild(makeToggleButton("Transparent", 100, [&state] { return state.colors.transparentBack; },
                                      [&state] { state.colors.transparentBack = !state.colors.transparentBack; },
                                      "On: the eraser, Delete and a moved selection leave transparent pixels instead of Color 2"));

    View tab;
    tab.style.direction = FlexDirection::Row;
    tab.style.alignItems = Align::Stretch;
    tab.addChild(makeGroupBox("Zoom", std::move(zoom)));
    tab.addChild(makeGroupBox("Show or hide", std::move(show)));
    tab.addChild(makeGroupBox("Options", std::move(options)));
    return tab;
}
