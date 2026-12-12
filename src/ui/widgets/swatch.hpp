#pragma once
#include "liteui.hpp"
#include "core/color/color_state.hpp"
#include "ui/color_convert.hpp"

// A palette square. Click sets the selected color (Color 1 or Color 2, see
// ColorState::active), right-click sets Color 2 (Paint's rule). The outline shows
// which colors are in use (blue: Color 1, orange: Color 2) and is read live from
// the colors, so no rebuild is needed.
inline View makeSwatch(Rgba8 color, ColorState& colors, float size = 22)
{
    View v;
    v.style.width = Size::pixel(size);
    v.style.height = Size::pixel(size);
    v.style.flexShrink = 0;
    v.style.backgroundColor = toColor(color);
    v.style.borderRadius = 4.0f;
    v.style.borderWidth = [&colors, color]
    { return colors.color1 == color || colors.color2 == color ? 3.0f : 1.0f; };
    v.style.borderColor = [&colors, color]
    {
        if (colors.color1 == color)
            return Color{70, 150, 240, 255};
        if (colors.color2 == color)
            return Color{245, 166, 35, 255};
        return Color{110, 110, 115, 255};
    };
    v.style.cursor = Cursor::Pointer;
    v.tooltip = "Click: selected color. Right-click: Color 2";
    v.onClick = [&colors, color] { colors.get(colors.active) = color; };
    v.onContextMenu = [&colors, color](PointerEvent&) { colors.color2 = color; };
    return v;
}
