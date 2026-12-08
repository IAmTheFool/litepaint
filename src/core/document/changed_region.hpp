#pragma once
#include <algorithm>
#include <cstddef>
#include <optional>
#include <vector>
#include "core/geometry/point.hpp"

// An axis-aligned box in document units.
struct Bounds
{
    float x0 = 0, y0 = 0, x1 = 0, y1 = 0;
};

// The box around pts[first..], grown by `margin` on every side. Nothing when
// there are no such points. A quadratic curve stays inside the box of its
// control points, so this also bounds a smoothed path through them.
inline std::optional<Bounds> pointsBounds(const std::vector<Point>& pts, std::size_t first, float margin)
{
    const std::size_t n = pts.size();
    if (first >= n)
        return std::nullopt;
    auto it = pts.end() - static_cast<std::ptrdiff_t>(n - first);
    Bounds b{it->x, it->y, it->x, it->y};
    for (++it; it != pts.end(); ++it)
    {
        b.x0 = std::min(b.x0, it->x);
        b.y0 = std::min(b.y0, it->y);
        b.x1 = std::max(b.x1, it->x);
        b.y1 = std::max(b.y1, it->y);
    }
    b.x0 -= margin;
    b.y0 -= margin;
    b.x1 += margin;
    b.y1 += margin;
    return b;
}

// Where the picture changed since it was last looked at: one box that grows to
// hold every change, or "all" when the change has no useful box (undo, clear,
// a new page). A canvas that keeps its pixels between paints repaints just
// this. Drawing fills it; whoever shows the drawing drains it (takeChanged).
class ChangedRegion
{
public:
    bool any() const { return any_; }
    bool all() const { return all_; }
    // Meaningful only when any() && !all().
    const Bounds& bounds() const { return box_; }

    void addAll() { any_ = all_ = true; }

    void add(const Bounds& b)
    {
        if (all_)
            return;
        if (!any_)
        {
            box_ = b;
            any_ = true;
            return;
        }
        box_.x0 = std::min(box_.x0, b.x0);
        box_.y0 = std::min(box_.y0, b.y0);
        box_.x1 = std::max(box_.x1, b.x1);
        box_.y1 = std::max(box_.y1, b.y1);
    }

private:
    bool any_ = false, all_ = false;
    Bounds box_;
};
