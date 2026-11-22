#pragma once
#include "core/tools/tool.hpp"

// The Hand tool: a left-button drag pans the view. The panning itself is the
// canvas's (it already pans with the middle and right buttons), because it is a
// change of the view, not of the document. So this tool only says so, through
// pansView(), and does nothing if it is ever sent an event.
class HandTool final : public Tool
{
public:
    void pointerDown(ToolContext&, Point, const PointerInfo&) override {}
    void pointerMove(ToolContext&, Point, const PointerInfo&) override {}
    void pointerUp(ToolContext&, Point, const PointerInfo&) override {}
    void cancel(ToolContext&) override {}

    bool pansView() const override { return true; }
    bool usesColor() const override { return false; }
};
