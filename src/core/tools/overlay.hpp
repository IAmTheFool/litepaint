#pragma once
#include <algorithm>
#include <optional>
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
    Highlight,  // a see-through wash over the rectangle a..b (selected text)
    Caret,      // the text cursor, from a down to b
};

struct OverlayItem
{
    OverlayKind kind = OverlayKind::Handle;
    Point a;
    Point b;

    bool operator==(const OverlayItem& o) const
    {
        return kind == o.kind && a.x == o.a.x && a.y == o.a.y && b.x == o.b.x && b.y == o.b.y;
    }
};

// A box in document units (x0 <= x1, y0 <= y1).
struct OverlayBounds
{
    float x0 = 0, y0 = 0, x1 = 0, y1 = 0;
};

struct ToolOverlay
{
    std::vector<OverlayItem> items;
    int phase = 0; // how far the dashes have marched, in screen units

    bool empty() const { return items.empty(); }
    void dashedRect(Point a, Point b) { items.push_back({OverlayKind::DashedRect, a, b}); }
    void line(Point a, Point b) { items.push_back({OverlayKind::Line, a, b}); }
    void handle(Point at) { items.push_back({OverlayKind::Handle, at, at}); }
    void highlight(Point a, Point b) { items.push_back({OverlayKind::Highlight, a, b}); }
    void caret(Point a, Point b) { items.push_back({OverlayKind::Caret, a, b}); }

    // The canvas compares this frame's overlay with the last one to know whether
    // it has to repaint the part of the view that shows it.
    bool operator==(const ToolOverlay& o) const { return items == o.items && phase == o.phase; }

    // The box that holds every point of every item (a handle counts as its center:
    // the canvas adds the handle's size, which is in screen units), or nothing when
    // the overlay is empty.
    std::optional<OverlayBounds> bounds() const
    {
        if (items.empty())
            return std::nullopt;
        OverlayBounds r{items[0].a.x, items[0].a.y, items[0].a.x, items[0].a.y};
        for (const OverlayItem& it : items)
            for (const Point p : {it.a, it.b})
            {
                r.x0 = std::min(r.x0, p.x);
                r.y0 = std::min(r.y0, p.y);
                r.x1 = std::max(r.x1, p.x);
                r.y1 = std::max(r.y1, p.y);
            }
        return r;
    }
};
