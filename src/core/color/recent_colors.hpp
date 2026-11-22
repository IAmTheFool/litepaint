#pragma once
#include <algorithm>
#include <cstddef>
#include <vector>
#include "core/color/rgba.hpp"

// The colors most recently drawn with, newest first, without duplicates.
class RecentColors
{
public:
    static constexpr size_t kMax = 10;

    const std::vector<Rgba8>& colors() const { return colors_; }

    // Moves `c` to the front (or adds it there); the oldest falls off past kMax.
    void use(const Rgba8& c)
    {
        if (!colors_.empty() && colors_.front() == c)
            return;
        colors_.erase(std::remove(colors_.begin(), colors_.end(), c), colors_.end());
        colors_.insert(colors_.begin(), c);
        if (colors_.size() > kMax)
            colors_.resize(kMax);
    }

private:
    std::vector<Rgba8> colors_;
};
