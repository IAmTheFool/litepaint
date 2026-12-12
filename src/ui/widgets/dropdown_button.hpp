#pragma once
#include <functional>
#include <string>
#include <utility>
#include "liteui.hpp"
#include "state/app_state.hpp"

// A button with a small arrow that opens popup `id` right under itself. `label` is
// read live (the current size, say). The popup's corner is worked out from the
// press: the window position of the click minus its position inside the button
// is the button's own top left corner.
inline View makeDropdownButton(AppState& state, PopupId id, std::function<std::string()> label, float width,
                               float height, std::string tooltip = "")
{
    View b;
    b.style.direction = FlexDirection::Row;
    b.style.alignItems = Align::Center;
    b.style.justifyContent = Justify::Center;
    b.style.gap = 6;
    b.style.width = Size::pixel(width);
    b.style.height = Size::pixel(height);
    b.style.flexShrink = 0;
    b.style.borderRadius = 6.0f;
    b.style.borderWidth = 1.0f;
    b.style.borderColor = Color{90, 90, 95, 255};
    b.style.backgroundColor = Color{70, 70, 75, 255};
    b.style.hoverColor = Color{90, 90, 96, 255};
    b.style.cursor = Cursor::Pointer;
    b.tooltip = std::move(tooltip);

    Text t;
    t.label = std::move(label);
    t.fontSize = 13;
    t.color = Color{225, 225, 230};
    b.addChild(t);

    View arrow; // a small down-pointing triangle
    arrow.isCanvas = true;
    arrow.style.width = Size::pixel(10);
    arrow.style.height = Size::pixel(10);
    arrow.onPaint = [](CanvasContext& ctx)
    {
        ctx.beginPath();
        ctx.moveTo(1, 3);
        ctx.lineTo(9, 3);
        ctx.lineTo(5, 8);
        ctx.closePath();
        ctx.setFillColor(Color{200, 200, 205});
        ctx.fill();
    };
    b.addChild(std::move(arrow));

    b.onClick = [&state, id, height](PointerEvent& e)
    {
        if (state.overlays().isOpen(Overlay::Popup) && state.popup().id == id)
            state.closeOverlay(Overlay::Popup); // a second click closes it again
        else
            state.openPopup(id, e.windowX - e.x, e.windowY - e.y + height + 2.0f);
        e.stopPropagation();
    };
    return b;
}
