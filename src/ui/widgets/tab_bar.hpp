#pragma once
#include <functional>
#include <string>
#include <utility>
#include <vector>
#include "liteui.hpp"

// A row of tabs; the selected one is lit and underlined. `selected` is read live,
// so a change made elsewhere shows without a rebuild. `select(i)` runs on a click.
inline View makeTabBar(const std::vector<std::string>& names, std::function<int()> selected,
                       std::function<void(int)> select)
{
    View bar;
    bar.style.direction = FlexDirection::Row;
    bar.style.alignItems = Align::End;
    bar.style.gap = 2;
    bar.style.height = Size::pixel(28);
    bar.style.flexShrink = 0;
    for (std::size_t i = 0; i < names.size(); ++i)
    {
        const int index = static_cast<int>(i);
        View tab;
        tab.style.width = Size::pixel(64);
        tab.style.height = Size::pixel(26);
        tab.style.justifyContent = Justify::Center;
        tab.style.alignItems = Align::Center;
        tab.style.borderRadius = 4.0f;
        tab.style.cursor = Cursor::Pointer;
        tab.style.backgroundColor = [selected, index] { return selected() == index ? Color{62, 62, 68, 255} : Color{45, 45, 48, 255}; };
        tab.style.hoverColor = Color{70, 70, 76, 255};
        tab.style.borderWidth = [selected, index] { return selected() == index ? 1.0f : 0.0f; };
        tab.style.borderColor = Color{70, 150, 240, 255};
        Text label;
        label.label = names[i];
        label.fontSize = 14;
        label.color = [selected, index] { return selected() == index ? Color{240, 240, 240} : Color{175, 175, 180}; };
        tab.addChild(label);
        tab.onClick = [select, index] { select(index); };
        bar.addChild(std::move(tab));
    }
    return bar;
}
