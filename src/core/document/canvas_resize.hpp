#pragma once
#include <algorithm>
#include <cmath>
#include "core/document/artwork.hpp"
#include "core/geometry/point.hpp"

// The drag of the three canvas-size handles (right edge, bottom edge, corner).
// `k` is canvas units per picture pixel: handles keep one size on screen and sit
// just OUTSIDE the page, so they never take a press meant for drawing.
struct CanvasResize
{
    enum class Grip { None, Right, Bottom, Corner };

    Grip grip = Grip::None; // None: no drag running
    int width = 0, height = 0; // the size a release would give

    bool active() const { return grip != Grip::None; }

    static Point center(Grip g, int w, int h, float k)
    {
        const float off = 4.0f / k;
        const float fw = static_cast<float>(w), fh = static_cast<float>(h);
        return {g == Grip::Bottom ? fw / 2 : fw + off, g == Grip::Right ? fh / 2 : fh + off};
    }

    static Grip hit(Point p, int w, int h, float k)
    {
        for (const Grip g : {Grip::Corner, Grip::Right, Grip::Bottom})
        {
            const Point c = center(g, w, h, k);
            if (std::abs(p.x - c.x) * k <= 5.0f && std::abs(p.y - c.y) * k <= 5.0f)
                return g;
        }
        return Grip::None;
    }

    void begin(Grip g, Point at, int w, int h)
    {
        grip = g;
        start_ = at;
        width = baseW_ = w;
        height = baseH_ = h;
    }

    // The size follows how far the pointer moved, so the press itself changes nothing.
    void drag(Point p)
    {
        const auto size = [](int base, float moved) {
            const float v = std::clamp(static_cast<float>(base) + moved, static_cast<float>(kMinPageSize),
                                       static_cast<float>(kMaxPageSize));
            return static_cast<int>(std::lround(v));
        };
        if (grip == Grip::Right || grip == Grip::Corner)
            width = size(baseW_, p.x - start_.x);
        if (grip == Grip::Bottom || grip == Grip::Corner)
            height = size(baseH_, p.y - start_.y);
    }

    void end() { grip = Grip::None; }

private:
    Point start_{};
    int baseW_ = 0, baseH_ = 0;
};
