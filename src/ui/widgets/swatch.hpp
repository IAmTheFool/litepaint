#pragma once
#include "liteui.hpp"
#include "core/brush/brush.hpp"
#include "ui/color_convert.hpp"

// A palette square that selects `color` on the brush. The selection outline is
// read live from the brush by the style callbacks, so no rebuild is needed.
inline View makeSwatch(Rgba8 color, Brush& brush)
{
    View v;
    v.style.width = Size::pixel(26);
    v.style.height = Size::pixel(26);
    v.style.flexShrink = 0;
    v.style.backgroundColor = toColor(color);
    v.style.borderRadius = 6.0f;
    v.style.borderWidth = [&brush, color] { return brush.color == color ? 3.0f : 1.0f; };
    v.style.borderColor = [&brush, color]
    {
        return brush.color == color ? Color{70, 150, 240, 255} : Color{110, 110, 115, 255};
    };
    v.style.cursor = Cursor::Pointer;
    v.onClick = [&brush, color] { brush.color = color; };
    return v;
}
