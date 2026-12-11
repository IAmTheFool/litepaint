#pragma once
#include "core/brush/brush.hpp"
#include "core/color/recent_colors.hpp"
#include "core/tools/tool_set.hpp"

// What the user draws with: the brush, the tools and which one is active, and
// the colors drawn with recently.
struct ToolState
{
    Brush brush;
    ToolId activeTool = ToolId::Pen;
    ToolSet tools;
    RecentColors recentColors; // colors drawn with, newest first
    // Anti-alias the eraser and the shapes (Decision D3). Off by default: hard pixels,
    // like classic Paint. The pen always smooths. Toggled in the Tool menu.
    bool smoothEdges = false;

    Tool& currentTool() { return tools.get(activeTool); }
};
