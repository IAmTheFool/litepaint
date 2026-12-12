#pragma once
#include <array>
#include "core/viewport/viewport.hpp"

// The zoom levels the Magnifier tool steps through, like Paint's: 12.5% up to
// 3200%, as `zoom` (1.0 = 100%). Pure, so it is tested without a window.
inline constexpr std::array<float, 9> kMagnifierSteps{0.125f, 0.25f, 0.5f, 1.0f, 2.0f, 4.0f, 8.0f, 16.0f, 32.0f};

// The step after `zoom` going in (the smallest step clearly above it) or out (the
// largest step clearly below it). At the ends the end step is returned, and the
// result is always inside [kMinZoom, kMaxZoom]. "Clearly" is 0.5%, so a zoom that
// is a step to within rounding moves on to the next one instead of staying put.
inline float nextMagnifierZoom(float zoom, bool zoomIn)
{
    constexpr float kEps = 0.005f;
    if (zoomIn)
    {
        for (const float s : kMagnifierSteps)
            if (s > zoom * (1.0f + kEps))
                return s;
        return kMagnifierSteps.back();
    }
    for (std::size_t i = kMagnifierSteps.size(); i-- > 0;)
        if (kMagnifierSteps[i] < zoom * (1.0f - kEps))
            return kMagnifierSteps[i];
    return kMagnifierSteps.front();
}
