#pragma once
#include <functional>
#include <string>
#include <utility>
#include "liteui.hpp"

// Draws a glyph into a w x h canvas (logical units).
using IconPainter = std::function<void(CanvasContext&, float w, float h)>;

// A square button with a glyph drawn through the canvas path API (no image
// files). `selected` is polled every frame to show the outline, so nothing is
// rebuilt when the selection changes; the glyph itself is drawn once.
inline View makeIconButton(float size, IconPainter paint, std::function<bool()> selected,
                           std::function<void()> onClick, std::string tooltip = "")
{
    View outer;
    outer.style.width = Size::pixel(size);
    outer.style.height = Size::pixel(size);
    outer.style.flexShrink = 0;
    outer.style.justifyContent = Justify::Center;
    outer.style.alignItems = Align::Center;
    outer.style.borderRadius = 6.0f;
    outer.style.borderWidth = [selected] { return selected() ? 2.0f : 1.0f; };
    outer.style.borderColor = [selected]
    {
        return selected() ? Color{70, 150, 240, 255} : Color{90, 90, 95, 255};
    };
    outer.style.backgroundColor = Color{70, 70, 75, 255};
    outer.style.hoverColor = Color{90, 90, 96, 255};
    outer.style.cursor = Cursor::Pointer;
    outer.tooltip = std::move(tooltip);

    View glyph;
    glyph.isCanvas = true;
    glyph.style.width = Size::pixel(size - 12);
    glyph.style.height = Size::pixel(size - 12);
    glyph.onPaint = [paint = std::move(paint)](CanvasContext& ctx)
    { paint(ctx, ctx.width(), ctx.height()); };
    outer.addChild(std::move(glyph));

    outer.onClick = std::move(onClick);
    return outer;
}
