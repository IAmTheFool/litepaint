#pragma once
#include <string>
#include "liteui.hpp"
#include "core/brush/brush.hpp"
#include "state/app_state.hpp"

// One row of the size list: a line as thick as the size, and its name. The
// selected size is outlined. A click picks it and closes the popup.
inline View makeSizeRow(AppState& state, float width)
{
    View row;
    row.style.direction = FlexDirection::Row;
    row.style.alignItems = Align::Center;
    row.style.gap = 10;
    row.style.width = Size::pixel(120);
    row.style.height = Size::pixel(26);
    row.style.flexShrink = 0;
    row.style.padding = EdgeInsets{0, 8, 0, 8};
    row.style.borderRadius = 5.0f;
    row.style.borderWidth = [&state, width] { return state.brush.width == width ? 2.0f : 0.0f; };
    row.style.borderColor = Color{70, 150, 240, 255};
    row.style.hoverColor = Color{70, 70, 76, 255};
    row.style.cursor = Cursor::Pointer;

    View line;
    line.style.width = Size::pixel(44);
    line.style.height = Size::pixel(width);
    line.style.flexShrink = 0;
    line.style.backgroundColor = Color{235, 235, 235, 255};
    row.addChild(std::move(line));

    Text label;
    label.label = std::to_string(static_cast<int>(width)) + " px";
    label.fontSize = 13;
    label.color = Color{225, 225, 230};
    row.addChild(label);

    row.onClick = [&state, width]
    {
        state.brush.setWidth(width);
        state.closeOverlay(Overlay::Popup);
    };
    return row;
}
