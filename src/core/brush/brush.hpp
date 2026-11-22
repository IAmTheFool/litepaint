#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include "core/color/rgba.hpp"

inline constexpr float kMinBrushWidth = 1.0f;   // document units
inline constexpr float kMaxBrushWidth = 100.0f;
inline constexpr float kMinOpacity = 0.05f;     // 5%; the maximum is 1

// The pen the next stroke will use.
struct Brush
{
    Rgba8 color{20, 20, 20, 255}; // the color the user picked (opaque)
    float width = 4.0f;           // kMinBrushWidth..kMaxBrushWidth
    float opacity = 1.0f;         // kMinOpacity..1

    // The color a stroke is stored with: the picked color with the opacity in
    // its alpha, rounded half up. The eraser ignores it (it paints the page).
    Rgba8 strokeColor() const
    {
        Rgba8 c = color;
        c.a = static_cast<uint8_t>(std::clamp(static_cast<float>(color.a) * opacity + 0.5f, 0.0f, 255.0f));
        return c;
    }

    void setWidth(float w) { width = std::clamp(w, kMinBrushWidth, kMaxBrushWidth); }
    void setOpacity(float o) { opacity = std::clamp(o, kMinOpacity, 1.0f); }

    // The [ and ] keys. Steps are 1 below 10, 5 from 10 to 50, 10 above, and
    // land on multiples of the step (12 -> 15 going up, 12 -> 10 going down).
    // direction > 0 grows, < 0 shrinks; the ends (1 and 100) hold.
    void stepWidth(int direction)
    {
        auto stepAt = [](float x) { return x < 10.0f ? 1.0f : (x < 50.0f ? 5.0f : 10.0f); };
        float w = width;
        if (direction > 0)
        {
            const float step = stepAt(w);
            w = std::floor(w / step) * step + step;
        }
        else if (direction < 0)
        {
            const float step = stepAt(w - 0.001f);
            w = std::ceil(w / step) * step - step;
        }
        setWidth(w);
    }
};

// Slider positions t (0..1) and the values they stand for. The size slider is
// quadratic so small sizes get fine control; both round to whole numbers (size
// in units, opacity in percent) so what the label says is what the brush has.
inline float sliderToWidth(float t)
{
    t = std::clamp(t, 0.0f, 1.0f);
    return std::clamp(std::round(kMinBrushWidth + (kMaxBrushWidth - kMinBrushWidth) * t * t), kMinBrushWidth,
                      kMaxBrushWidth);
}
inline float widthToSlider(float width)
{
    const float w = std::clamp(width, kMinBrushWidth, kMaxBrushWidth);
    return std::sqrt((w - kMinBrushWidth) / (kMaxBrushWidth - kMinBrushWidth));
}
inline float sliderToOpacity(float t)
{
    t = std::clamp(t, 0.0f, 1.0f);
    return std::clamp(std::round((kMinOpacity + (1.0f - kMinOpacity) * t) * 100.0f) / 100.0f, kMinOpacity, 1.0f);
}
inline float opacityToSlider(float opacity)
{
    return (std::clamp(opacity, kMinOpacity, 1.0f) - kMinOpacity) / (1.0f - kMinOpacity);
}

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
