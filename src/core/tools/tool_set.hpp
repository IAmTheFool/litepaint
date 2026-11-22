#pragma once
#include "core/tools/ellipse_tool.hpp"
#include "core/tools/eraser_tool.hpp"
#include "core/tools/hand_tool.hpp"
#include "core/tools/line_tool.hpp"
#include "core/tools/pen_tool.hpp"
#include "core/tools/rect_tool.hpp"
#include "core/tools/tool.hpp"

// One instance of every tool. Tools may keep state between events (a shape
// tool's preview), so they live as long as the app, not per gesture.
class ToolSet
{
public:
    Tool& get(ToolId id)
    {
        switch (id)
        {
        case ToolId::Pen:
            return pen_;
        case ToolId::Eraser:
            return eraser_;
        case ToolId::Line:
            return line_;
        case ToolId::Rect:
            return rect_;
        case ToolId::Ellipse:
            return ellipse_;
        case ToolId::Hand:
            return hand_;
        }
        return pen_; // not reached: every ToolId has a case above
    }

    // Changes whenever any tool's preview changes (the sum wraps harmlessly:
    // compare with !=, never <).
    unsigned previewRevision() const
    {
        return pen_.previewRevision() + eraser_.previewRevision() + line_.previewRevision() +
               rect_.previewRevision() + ellipse_.previewRevision() + hand_.previewRevision();
    }

private:
    PenTool pen_;
    EraserTool eraser_;
    LineTool line_;
    RectTool rect_;
    EllipseTool ellipse_;
    HandTool hand_;
};
