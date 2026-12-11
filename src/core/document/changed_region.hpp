#pragma once
#include "core/geometry/irect.hpp"

// Where the picture changed since it was last looked at: one box of pixels that
// grows to hold every change, or "all" when the change has no useful box (a new
// document). A canvas that keeps its pixels between paints repaints just this.
// Artwork fills it; whoever shows the picture drains it (Artwork::takeChanged).
//
// The rule: a box may be too big, never too small.
class ChangedRegion
{
public:
    bool any() const { return any_; }
    bool all() const { return all_; }
    // Meaningful only when any() && !all().
    const IRect& bounds() const { return box_; }

    void addAll() { any_ = all_ = true; }

    // An empty box changes nothing.
    void add(const IRect& r)
    {
        if (all_ || r.empty())
            return;
        box_ = any_ ? box_.united(r) : r;
        any_ = true;
    }

private:
    bool any_ = false, all_ = false;
    IRect box_;
};
