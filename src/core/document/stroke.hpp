#pragma once
#include <cstdint>
#include <vector>
#include "core/color/rgba.hpp"
#include "core/geometry/point.hpp"

// How a stroke combines with what is under it.
//   Normal  paints `color` over the picture.
//   Erase   removes what is under it. The renderer decides how: today it paints
//           the page colour (see ui/panels/canvas_paint.hpp); once the canvas can
//           composite it can punch real transparency. `color` is not used to
//           paint an Erase stroke.
// The numbers are part of the .litepaint format (version 3): never renumber.
enum class StrokeMode : std::uint8_t
{
    Normal = 0,
    Erase = 1,
};

// One pen stroke, in document units (not scaled by zoom).
struct Stroke
{
    std::vector<Point> pts;
    Rgba8 color;
    float width = 1.0f;
    StrokeMode mode = StrokeMode::Normal;
};
