#pragma once
#include <vector>
#include "core/geometry/point.hpp"

// What a tool wants drawn ON TOP of the picture without changing it: marching
// ants, resize handles, a rubber band. A description in document units, so core/
// stays free of liteui; the canvas turns it into drawing calls.
enum class OverlayKind
{
    DashedRect, // the rectangle with opposite corners a and b
    Line,       // a rubber band from a to b
    Handle,     // a small square centered on a
};

struct OverlayItem
{
    OverlayKind kind = OverlayKind::Handle;
    Point a;
    Point b;
};

struct ToolOverlay
{
    std::vector<OverlayItem> items;

    bool empty() const { return items.empty(); }
    void dashedRect(Point a, Point b) { items.push_back({OverlayKind::DashedRect, a, b}); }
    void line(Point a, Point b) { items.push_back({OverlayKind::Line, a, b}); }
    void handle(Point at) { items.push_back({OverlayKind::Handle, at, at}); }
};
