#pragma once
#include <cmath>
#include <functional>
#include <string>
#include "liteui.hpp"
#include "ui/damage_poller.hpp"
#include "state/app_state.hpp"
#include "ui/widgets/brush_preview.hpp"
#include "ui/widgets/dropdown_button.hpp"
#include "ui/widgets/group_box.hpp"
#include "ui/widgets/labeled_icon_button.hpp"
#include "ui/widgets/shape_icon.hpp"
#include "ui/widgets/toggle_button.hpp"
#include "ui/widgets/slider.hpp"
#include "ui/widgets/tool_icon_table.hpp"

// The Tools, Shapes and Size groups of the Home tab. (The Pen stays in Tools until the
// Brushes group of Phase 3 step 6 takes it.)
namespace ribbon_detail
{
inline bool isShape(ToolId id)
{
    return id == ToolId::Line || id == ToolId::Curve || id == ToolId::Shape || id == ToolId::Polygon;
}

// A fixed-width caption or value next to a slider.
inline View makeCaption(std::function<std::string()> text, float width, Color color)
{
    View box;
    box.style.width = Size::pixel(width);
    box.style.flexShrink = 0;
    Text t;
    t.label = std::move(text);
    t.fontSize = 12;
    t.color = color;
    box.addChild(t);
    return box;
}

inline View makeSliderRow(AppState& state, DamagePoller& damage, const char* name, std::function<float()> get,
                          std::function<void(float)> set, std::function<std::string()> value)
{
    (void)state;
    View row;
    row.style.direction = FlexDirection::Row;
    row.style.alignItems = Align::Center;
    row.style.gap = 6;
    const std::string label = name;
    row.addChild(makeCaption([label] { return label; }, 48, Color{170, 170, 175}));
    row.addChild(makeSlider(damage, 110, std::move(get), std::move(set)));
    row.addChild(makeCaption(std::move(value), 40, Color{220, 220, 225}));
    return row;
}
} // namespace ribbon_detail

inline View makeToolsGroup(AppState& state)
{
    View row;
    row.style.direction = FlexDirection::Row;
    row.style.gap = 4;
    for (const ToolId id : {ToolId::Pencil, ToolId::Fill, ToolId::Eraser, ToolId::Picker, ToolId::Magnifier,
                            ToolId::Pen, ToolId::Select, ToolId::FreeSelect, ToolId::Hand})
        row.addChild(makeLabeledIconButton(
            56, toolName(id),
            [id](CanvasContext& ctx, float w, float h) { toolIconFor(id)(ctx, w, h); },
            [&state, id] { return state.activeTool == id; }, [&state, id] { state.selectTool(id); },
            std::string(toolName(id)) + " (" + toolKey(id) + ")"));
    return makeGroupBox("Tools", std::move(row));
}

// The shape gallery's button: the icon of the shape in use (the rectangle when the
// tool is not a shape) over a dropdown that opens the gallery.
inline View makeShapesGroup(AppState& state)
{
    View col;
    col.style.direction = FlexDirection::Column;
    col.style.alignItems = Align::Center;
    col.style.gap = 4;

    View glyph;
    glyph.isCanvas = true;
    glyph.style.width = Size::pixel(28);
    glyph.style.height = Size::pixel(28);
    glyph.onPaint = [&state](CanvasContext& ctx)
    {
        if (state.activeTool == ToolId::Line || state.activeTool == ToolId::Curve || state.activeTool == ToolId::Polygon)
            toolIconFor(state.activeTool)(ctx, ctx.width(), ctx.height());
        else
            drawShapeIcon(ctx, state.shapes.kind, ctx.width(), ctx.height());
    };
    col.addChild(std::move(glyph));
    col.addChild(makeDropdownButton(
        state, PopupId::Shapes,
        [&state]
        {
            if (state.activeTool == ToolId::Shape)
                return std::string(shapeName(state.shapes.kind));
            return std::string(ribbon_detail::isShape(state.activeTool) ? toolName(state.activeTool) : "Shapes");
        },
        130, 28, "Pick a shape"));

    View styles;
    styles.style.direction = FlexDirection::Column;
    styles.style.gap = 4;
    styles.addChild(makeToggleButton(
        "Outline", 64, [&state] { return state.shapes.outline; },
        [&state] { state.shapes.outline = !state.shapes.outline; }, "Outline in the color of the button you drag with"));
    styles.addChild(makeToggleButton(
        "Fill", 64, [&state] { return state.shapes.fill; }, [&state] { state.shapes.fill = !state.shapes.fill; },
        "Fill with the other color"));

    View row;
    row.style.direction = FlexDirection::Row;
    row.style.gap = 6;
    row.addChild(std::move(col));
    row.addChild(std::move(styles));
    return makeGroupBox("Shapes", std::move(row));
}

inline View makeSizeGroup(AppState& state, DamagePoller& damage)
{
    View row;
    row.style.direction = FlexDirection::Row;
    row.style.alignItems = Align::Center;
    row.style.gap = 10;
    row.addChild(makeBrushPreview(state, damage));

    View col;
    col.style.direction = FlexDirection::Column;
    col.style.gap = 4;
    col.addChild(makeDropdownButton(
        state, PopupId::Size, [&state] { return std::to_string(static_cast<int>(std::lround(state.brush.width))) + " px"; },
        110, 28, "Size presets"));
    col.addChild(ribbon_detail::makeSliderRow(
        state, damage, "Size", [&state] { return widthToSlider(state.brush.width); },
        [&state](float t) { state.brush.setWidth(sliderToWidth(t)); },
        [&state] { return std::to_string(static_cast<int>(std::lround(state.brush.width))); }));
    col.addChild(ribbon_detail::makeSliderRow(
        state, damage, "Opacity", [&state] { return opacityToSlider(state.brush.opacity); },
        [&state](float t) { state.brush.setOpacity(sliderToOpacity(t)); },
        [&state] { return std::to_string(static_cast<int>(std::lround(state.brush.opacity * 100.0f))) + "%"; }));
    row.addChild(std::move(col));
    return makeGroupBox("Size", std::move(row));
}
