#pragma once
#include "liteui.hpp"
#include "state/app_state.hpp"
#include "ui/color_convert.hpp"
#include "ui/widgets/custom_swatch.hpp"
#include "ui/widgets/group_box.hpp"
#include "ui/widgets/swatch.hpp"
#include "ui/widgets/toggle_button.hpp"

// The Colors group of the Home tab: the Color 1 / Color 2 selectors, the default
// palette (two rows) and the custom colors (one row), and Edit colors.
namespace ribbon_detail
{
// A big square showing one of the two colors, with its name; the selected one is
// outlined. Click selects it (a palette click then changes it).
inline View makeColorSelector(AppState& state, ColorSlot slot, const char* name)
{
    View col;
    col.style.direction = FlexDirection::Column;
    col.style.alignItems = Align::Center;
    col.style.gap = 3;
    col.style.width = Size::pixel(50);
    col.style.flexShrink = 0;
    col.style.cursor = Cursor::Pointer;

    View box;
    box.style.width = Size::pixel(36);
    box.style.height = Size::pixel(36);
    box.style.borderRadius = 6.0f;
    box.style.backgroundColor = [&state, slot] { return toColor(state.colors.get(slot)); };
    box.style.borderWidth = [&state, slot] { return state.colors.active == slot ? 3.0f : 1.0f; };
    box.style.borderColor = [&state, slot]
    { return state.colors.active == slot ? Color{70, 150, 240, 255} : Color{110, 110, 115, 255}; };
    col.addChild(std::move(box));

    Text t;
    t.label = std::string(name);
    t.fontSize = 12;
    t.color = Color{215, 215, 220};
    col.addChild(t);

    col.tooltip = std::string(name) + ": the left button draws with Color 1, the right with Color 2";
    col.onClick = [&state, slot] { state.colors.active = slot; };
    return col;
}

inline View makePaletteGrid(AppState& state)
{
    View grid;
    grid.style.direction = FlexDirection::Column;
    grid.style.gap = 3;
    for (std::size_t row = 0; row < 2; ++row)
    {
        View r;
        r.style.direction = FlexDirection::Row;
        r.style.gap = 3;
        for (std::size_t i = 0; i < 10; ++i)
            r.addChild(makeSwatch(kPaintPalette[row * 10 + i], state.colors));
        grid.addChild(std::move(r));
    }
    View custom;
    custom.style.direction = FlexDirection::Row;
    custom.style.gap = 3;
    for (std::size_t i = 0; i < CustomColors::kRibbonShown; ++i)
        custom.addChild(makeCustomSwatch(state, i));
    grid.addChild(std::move(custom));
    return grid;
}
} // namespace ribbon_detail

inline View makeColorsGroup(AppState& state)
{
    View row;
    row.style.direction = FlexDirection::Row;
    row.style.alignItems = Align::Center;
    row.style.gap = 6;
    row.addChild(ribbon_detail::makeColorSelector(state, ColorSlot::Primary, "Color 1"));
    row.addChild(ribbon_detail::makeColorSelector(state, ColorSlot::Secondary, "Color 2"));
    row.addChild(ribbon_detail::makePaletteGrid(state));
    row.addChild(makeToggleButton("Edit colors", 84, [] { return false; },
                                  [&state] { state.openEditColors(state.colors.active); },
                                  "Choose any color for the selected one"));
    return makeGroupBox("Colors", std::move(row));
}
