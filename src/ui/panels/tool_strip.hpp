#pragma once
#include "liteui.hpp"
#include "state/app_state.hpp"
#include "ui/widgets/icon_button.hpp"
#include "ui/widgets/tool_icons.hpp"

// The vertical strip left of the canvas: one button per tool. The selected
// tool is read live from AppState::activeTool.
class ToolStrip
{
public:
    explicit ToolStrip(AppState& state)
    {
        strip_.style.direction = FlexDirection::Column;
        strip_.style.alignItems = Align::Center;
        strip_.style.gap = 6;
        strip_.style.width = Size::pixel(kWidth);
        strip_.style.flexShrink = 0;
        strip_.style.padding = EdgeInsets{8, 6, 8, 6};
        strip_.style.backgroundColor = Color{45, 45, 48};

        for (ToolId id : kAllTools)
            add(state, id, iconFor(id));
    }
    ToolStrip(const ToolStrip&) = delete;
    ToolStrip& operator=(const ToolStrip&) = delete;

    View& view() { return strip_; }

private:
    static constexpr float kWidth = 48;
    static constexpr float kButton = 36;

    static IconPainter iconFor(ToolId id)
    {
        switch (id)
        {
        case ToolId::Pen: return drawPenIcon;
        case ToolId::Eraser: return drawEraserIcon;
        case ToolId::Line: return drawLineIcon;
        case ToolId::Rect: return drawRectIcon;
        case ToolId::Ellipse: return drawEllipseIcon;
        case ToolId::Hand: return drawHandIcon;
        }
        return drawPenIcon;
    }

    void add(AppState& state, ToolId id, IconPainter icon)
    {
        strip_.addChild(makeIconButton(
            kButton, std::move(icon), [&state, id] { return state.activeTool == id; },
            [&state, id] { state.activeTool = id; },
            std::string(toolName(id)) + " (" + toolKey(id) + ")"));
    }

    View strip_;
};
