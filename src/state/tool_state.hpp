#pragma once
#include "core/brush/brush.hpp"
#include "core/color/color_state.hpp"
#include "core/color/palette.hpp"
#include "core/color/recent_colors.hpp"
#include "core/tools/tool_set.hpp"

// What the user draws with: the brush, the two colors, the tools and which one is
// active, and the colors drawn with recently. Select a tool through
// AppState::selectTool, not by assigning activeTool: it calls the lifecycle hooks.
struct ToolState
{
    Brush brush;       // size and opacity
    ColorState colors; // Color 1 (left button) and Color 2 (right button)
    ToolId activeTool = ToolId::Pen;
    ToolId previousTool = ToolId::Pen; // the tool used before the active one (Pick color goes back to it)
    ToolSet tools;
    ShapeOptions shapes; // the Shape tool's shape, outline and fill
    CustomColors customColors; // saved with "Add to Custom Colors"
    RecentColors recentColors; // colors drawn with, newest first
    // Anti-alias the eraser and the shapes (Decision D3). Off by default: hard pixels,
    // like classic Paint. The pen always smooths. Toggled in the Tool menu.
    bool smoothEdges = false;
    TextOptions textOptions; // the Text tool's font and style

    Tool& currentTool() { return tools.get(activeTool); }
};
