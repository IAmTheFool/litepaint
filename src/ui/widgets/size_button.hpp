#pragma once
#include "liteui.hpp"
#include "core/brush/brush.hpp"

// A round button showing a dot of `diameter` that selects stroke `width`.
inline View makeSizeButton(float diameter, float width, Brush& brush)
{
    View outer;
    outer.style.width = Size::pixel(32);
    outer.style.height = Size::pixel(32);
    outer.style.flexShrink = 0;
    outer.style.justifyContent = Justify::Center;
    outer.style.alignItems = Align::Center;
    outer.style.borderRadius = 16.0f;
    outer.style.borderWidth = [&brush, width] { return brush.width == width ? 2.0f : 1.0f; };
    outer.style.borderColor = [&brush, width]
    {
        return brush.width == width ? Color{70, 150, 240, 255} : Color{90, 90, 95, 255};
    };
    outer.style.backgroundColor = Color{70, 70, 75, 255};
    outer.style.hoverColor = Color{90, 90, 96, 255};
    outer.style.cursor = Cursor::Pointer;

    View dot;
    dot.style.width = Size::pixel(diameter);
    dot.style.height = Size::pixel(diameter);
    dot.style.borderRadius = diameter / 2.0f;
    dot.style.backgroundColor = Color{235, 235, 235, 255};
    outer.addChild(std::move(dot));

    outer.onClick = [&brush, width] { brush.width = width; };
    return outer;
}
