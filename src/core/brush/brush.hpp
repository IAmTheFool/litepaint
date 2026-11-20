#pragma once
#include <array>
#include "core/color/rgba.hpp"

// The pen the next stroke will use.
struct Brush
{
    Rgba8 color{20, 20, 20, 255};
    float width = 4.0f;
};

inline constexpr std::array<Rgba8, 10> kPalette{{
    Rgba8{20, 20, 20, 255},   Rgba8{255, 255, 255, 255}, Rgba8{220, 50, 50, 255},
    Rgba8{245, 166, 35, 255}, Rgba8{245, 220, 60, 255},  Rgba8{80, 180, 90, 255},
    Rgba8{50, 110, 220, 255}, Rgba8{150, 80, 200, 255},  Rgba8{230, 120, 170, 255},
    Rgba8{120, 80, 50, 255},
}};

// A preset: `width` is the stroke width in document units, `diameter` the dot
// drawn on its button.
struct BrushSize
{
    float diameter;
    float width;
};

inline constexpr std::array<BrushSize, 3> kBrushSizes{{
    BrushSize{6, 2},
    BrushSize{12, 4},
    BrushSize{20, 8},
}};
