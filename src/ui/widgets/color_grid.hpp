#pragma once
#include <functional>
#include <optional>
#include <utility>
#include "liteui.hpp"
#include "core/color/color_editor.hpp"
#include "ui/color_convert.hpp"

// A grid of small color squares for the Edit Colors dialog, `columns` to a row.
// `at(i)` says what cell i shows (nothing: an empty slot, drawn dark). Clicking a
// filled cell makes its color the dialog's working color.
inline View makeColorGrid(ColorEditor& editor, std::size_t count, std::size_t columns,
                          std::function<std::optional<Rgba8>(std::size_t)> at, float cell = 22)
{
    View grid;
    grid.style.direction = FlexDirection::Column;
    grid.style.gap = 3;
    for (std::size_t first = 0; first < count; first += columns)
    {
        View row;
        row.style.direction = FlexDirection::Row;
        row.style.gap = 3;
        for (std::size_t i = first; i < first + columns && i < count; ++i)
        {
            View v;
            v.style.width = Size::pixel(cell);
            v.style.height = Size::pixel(cell);
            v.style.flexShrink = 0;
            v.style.borderRadius = 3.0f;
            v.style.borderWidth = 1.0f;
            v.style.borderColor = Color{110, 110, 115, 255};
            v.style.cursor = Cursor::Pointer;
            v.style.backgroundColor = [at, i]
            {
                const auto c = at(i);
                return c ? toColor(*c) : Color{38, 38, 41, 255};
            };
            v.onClick = [&editor, at, i]
            {
                if (const auto c = at(i))
                    editor.picker().follow(*c);
            };
            row.addChild(std::move(v));
        }
        grid.addChild(std::move(row));
    }
    return grid;
}
