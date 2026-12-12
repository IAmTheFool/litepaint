#pragma once
#include <functional>
#include <string>
#include <utility>
#include <vector>
#include "liteui.hpp"
#include "ui/widgets/icon_button.hpp"

// One cell of a gallery: an icon, its tooltip, whether it is the selected one
// (read live) and what a click does.
struct GalleryCell
{
    IconPainter icon;
    std::string tooltip;
    std::function<bool()> selected;
    std::function<void()> onClick;
};

// A grid of icon buttons, `columns` to a row (the rows are made here, so the
// grid does not depend on wrapping). Phase 4's 23 shapes are 23 cells.
inline View makeGalleryGrid(const std::vector<GalleryCell>& cells, std::size_t columns, float cellSize)
{
    View grid;
    grid.style.direction = FlexDirection::Column;
    grid.style.gap = 4;
    View row;
    std::size_t inRow = 0;
    auto flush = [&]
    {
        if (inRow == 0)
            return;
        grid.addChild(std::move(row));
        row = View{};
        inRow = 0;
    };
    for (const GalleryCell& c : cells)
    {
        if (inRow == 0)
        {
            row.style.direction = FlexDirection::Row;
            row.style.gap = 4;
        }
        row.addChild(makeIconButton(cellSize, c.icon, c.selected, c.onClick, c.tooltip));
        if (++inRow == columns)
            flush();
    }
    flush();
    return grid;
}
