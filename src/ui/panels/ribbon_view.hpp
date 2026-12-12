#pragma once
#include "liteui.hpp"
#include "state/app_state.hpp"
#include "ui/widgets/group_box.hpp"
#include "ui/widgets/toggle_button.hpp"

// The View tab: Zoom (the same steps as the View menu) and Options.
inline View makeViewTab(AppState& state)
{
    auto step = [&state](float factor) { state.viewport.zoomAboutCenter(state.viewport.zoom() * factor); };
    auto never = [] { return false; };

    View zoom;
    zoom.style.direction = FlexDirection::Row;
    zoom.style.gap = 6;
    zoom.addChild(makeToggleButton("Zoom in", 76, never, [step] { step(kButtonZoomStep); }, "Zoom in (Ctrl+=)"));
    zoom.addChild(makeToggleButton("Zoom out", 76, never, [step] { step(1.0f / kButtonZoomStep); }, "Zoom out (Ctrl+-)"));
    zoom.addChild(makeToggleButton("100%", 60, never, [&state] { state.viewport.zoomAboutCenter(1.0f); }, "Actual size (Ctrl+1)"));
    zoom.addChild(makeToggleButton("Fit", 50, never, [&state] { state.viewport.requestFit(); }, "Fit to window (Ctrl+0)"));

    View options;
    options.style.direction = FlexDirection::Row;
    options.style.gap = 6;
    options.addChild(makeToggleButton("Wheel zooms", 100, [&state] { return state.wheelZooms; },
                                      [&state] { state.wheelZooms = !state.wheelZooms; },
                                      "On: the wheel zooms. Off: the wheel scrolls and Ctrl+wheel zooms"));
    options.addChild(makeToggleButton("Smooth edges", 100, [&state] { return state.smoothEdges; },
                                      [&state] { state.smoothEdges = !state.smoothEdges; },
                                      "Anti-alias the eraser and the shapes"));

    View tab;
    tab.style.direction = FlexDirection::Row;
    tab.style.alignItems = Align::Stretch;
    tab.addChild(makeGroupBox("Zoom", std::move(zoom)));
    tab.addChild(makeGroupBox("Options", std::move(options)));
    return tab;
}
