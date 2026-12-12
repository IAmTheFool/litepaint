#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include "core/color/rgba.hpp"

inline constexpr float kMinBrushWidth = 1.0f;   // document units
inline constexpr float kMaxBrushWidth = 100.0f;
inline constexpr float kMinOpacity = 0.05f;     // 5%; the maximum is 1

// How the next stroke is made: its size and opacity. The COLORS are not here: Paint
// has two, Color 1 and Color 2 (core/color/color_state.hpp), and which one a stroke
// uses depends on the button that draws it.
struct Brush
{
    float width = 4.0f;   // kMinBrushWidth..kMaxBrushWidth
    float opacity = 1.0f; // kMinOpacity..1

    // The color a stroke is stored with: `picked` with the opacity in its alpha,
    // rounded half up. The eraser ignores it (it paints the page).
    Rgba8 strokeColor(Rgba8 picked) const
    {
        Rgba8 c = picked;
        c.a = static_cast<uint8_t>(std::clamp(static_cast<float>(picked.a) * opacity + 0.5f, 0.0f, 255.0f));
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

// The sizes of Paint's size menu, in document units (pixels), thinnest first.
inline constexpr std::array<float, 4> kSizePresets{1.0f, 3.0f, 5.0f, 8.0f};
