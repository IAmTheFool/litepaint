#pragma once
#include <string>
#include "liteui.hpp"
#include "state/app_state.hpp"

// The rows of a context menu. liteui builds its views once, so the panel has
// PopupState::kMaxItems rows and each one reads its label, its enabled state and
// whether it exists from the open menu's items, live.
inline View makeContextMenuRows(AppState& state)
{
    View col;
    col.style.direction = FlexDirection::Column;
    col.style.gap = 2;
    for (std::size_t i = 0; i < PopupState::kMaxItems; ++i)
    {
        auto enabled = [&state, i]
        {
            const auto& items = state.popup().items;
            return i < items.size() && (!items[i].enabled || items[i].enabled());
        };
        View row;
        row.style.width = Size::pixel(180);
        row.style.height = Size::pixel(26);
        row.style.flexShrink = 0;
        row.style.justifyContent = Justify::Center;
        row.style.padding = EdgeInsets{0, 10, 0, 10};
        row.style.borderRadius = 5.0f;
        row.style.hoverColor = Color{70, 70, 76, 255};
        row.style.cursor = Cursor::Pointer;
        row.style.display = [&state, i]
        { return state.popup().id == PopupId::Context && i < state.popup().items.size() ? Display::Flex : Display::None; };
        Text label;
        label.label = std::function<std::string()>(
            [&state, i]
            {
                const auto& items = state.popup().items;
                return i < items.size() ? items[i].label : std::string();
            });
        label.fontSize = 13;
        label.color = [enabled] { return enabled() ? Color{230, 230, 235} : Color{125, 125, 130}; };
        row.addChild(label);
        row.onClick = [&state, i] { state.runContextItem(i); };
        col.addChild(std::move(row));
    }
    return col;
}
