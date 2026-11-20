#pragma once
#include <vector>
#include "core/color/rgba.hpp"
#include "core/geometry/point.hpp"

// One pen stroke, in document units (not scaled by zoom).
struct Stroke
{
    std::vector<Point> pts;
    Rgba8 color;
    float width = 1.0f;
};
