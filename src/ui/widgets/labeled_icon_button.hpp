#pragma once
#include <functional>
#include <string>
#include <utility>
#include "liteui.hpp"
#include "ui/widgets/icon_button.hpp"

// An icon over a short caption, for the ribbon's big buttons. `selected` is read
// live (the outline); the icon is drawn through `paint` like makeIconButton's.
inline View makeLabeledIconButton(float width, const std::string& label, IconPainter paint,
                                  std::function<bool()> selected, std::function<void()> onClick,
                                  std::string tooltip = "")
{
    View b;
    b.style.direction = FlexDirection::Column;
    b.style.alignItems = Align::Center;
    b.style.justifyContent = Justify::Center;
    b.style.gap = 2;
    b.style.width = Size::pixel(width);
    b.style.height = Size::pixel(58);
    b.style.flexShrink = 0;
    b.style.borderRadius = 6.0f;
    b.style.borderWidth = [selected] { return selected() ? 2.0f : 1.0f; };
    b.style.borderColor = [selected] { return selected() ? Color{70, 150, 240, 255} : Color{90, 90, 95, 255}; };
    b.style.backgroundColor = Color{70, 70, 75, 255};
    b.style.hoverColor = Color{90, 90, 96, 255};
    b.style.cursor = Cursor::Pointer;
    b.tooltip = std::move(tooltip);

    View glyph;
    glyph.isCanvas = true;
    glyph.style.width = Size::pixel(28);
    glyph.style.height = Size::pixel(28);
    glyph.onPaint = [paint = std::move(paint)](CanvasContext& ctx) { paint(ctx, ctx.width(), ctx.height()); };
    b.addChild(std::move(glyph));

    Text t;
    t.label = label;
    t.fontSize = 12;
    t.color = Color{215, 215, 220};
    b.addChild(t);
    b.onClick = std::move(onClick);
    return b;
}
