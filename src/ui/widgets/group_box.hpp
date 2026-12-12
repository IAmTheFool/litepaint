#pragma once
#include <string>
#include <utility>
#include "liteui.hpp"

// One ribbon group: its content on top, its name in small letters below, and a
// thin line on its right edge to set it apart from the next group.
inline View makeGroupBox(const std::string& title, View content)
{
    View box;
    box.style.direction = FlexDirection::Column;
    box.style.alignItems = Align::Center;
    box.style.gap = 4;
    box.style.flexShrink = 0;
    box.style.padding = EdgeInsets{4, 10, 4, 10};
    box.style.borderRadius = 0.0f;

    View body;
    body.style.flexGrow = 1;
    body.style.justifyContent = Justify::Center;
    body.addChild(std::move(content));
    box.addChild(std::move(body));

    Text caption;
    caption.label = title;
    caption.fontSize = 12;
    caption.color = Color{150, 150, 156};
    box.addChild(caption);

    View line; // the divider, as a child that fills the right edge
    line.style.position = Position::Absolute;
    line.style.right = 0.0f;
    line.style.top = 6.0f;
    line.style.bottom = 6.0f;
    line.style.width = Size::pixel(1);
    line.style.backgroundColor = Color{75, 75, 80, 255};
    box.addChild(std::move(line));
    return box;
}
