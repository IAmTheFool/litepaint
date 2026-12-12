#pragma once
#include <utility>
#include "liteui.hpp"
#include "state/app_state.hpp"

// The z order of the popup layer: its backdrop, and the panels above it.
inline constexpr int kPopupZ = 120;

// A popup's panel: shown while popup `id` is the open one, with its top left
// corner at PopupState::x / y (read live). It is an absolute view inside the
// popup layer's backdrop, and one zIndex above it (zIndex is global in liteui, so
// a panel at the backdrop's level would lose every press to the backdrop).
inline View makePopupPanel(AppState& state, PopupId id, View content)
{
    View panel;
    panel.style.position = Position::Absolute;
    panel.style.zIndex = kPopupZ + 1;
    panel.style.left = [&state] { return state.popup().x; };
    panel.style.top = [&state] { return state.popup().y; };
    panel.style.display = [&state, id]
    { return state.overlays().isOpen(Overlay::Popup) && state.popup().id == id ? Display::Flex : Display::None; };
    panel.style.direction = FlexDirection::Column;
    panel.style.padding = EdgeInsets{6, 6, 6, 6};
    panel.style.backgroundColor = Color{45, 45, 48, 255};
    panel.style.borderRadius = 8.0f;
    panel.style.borderWidth = 1.0f;
    panel.style.borderColor = Color{100, 100, 105, 255};
    panel.onPointerDown = [](PointerEvent& e) { e.stopPropagation(); };
    panel.onWheel = [](WheelEvent& e) { e.stopPropagation(); };
    panel.addChild(std::move(content));
    return panel;
}
