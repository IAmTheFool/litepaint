#pragma once
#include "core/raster/stamp.hpp"
#include "core/shapes/shape_kind.hpp"

// A drag shorter than this (screen units, so it does not depend on zoom) makes
// no shape: a plain click draws nothing.
inline constexpr float kShapeMinDrag = 3.0f;

// How a shape is drawn: the brush as it was at the press, and the smoothing flag.
struct ShapeStyle
{
    float width = 1.0f;
    bool smooth = false;
    raster::Stamp stamp;  // the tip for hard-edged lines: round, `width` across
    ShapeOptions options; // which box shape, outline and fill
};
