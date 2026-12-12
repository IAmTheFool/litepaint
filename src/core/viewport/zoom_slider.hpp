#pragma once
#include <algorithm>
#include <cmath>
#include "core/viewport/viewport.hpp"

// The status bar's zoom slider: position t (0..1) and the zoom it stands for. The
// scale is logarithmic, so the same slider travel doubles the zoom anywhere on it,
// and the ends are kMinZoom and kMaxZoom.
inline float sliderToZoom(float t)
{
    t = std::clamp(t, 0.0f, 1.0f);
    return kMinZoom * std::pow(kMaxZoom / kMinZoom, t);
}

inline float zoomToSlider(float zoom)
{
    const float z = std::clamp(zoom, kMinZoom, kMaxZoom);
    return std::log(z / kMinZoom) / std::log(kMaxZoom / kMinZoom);
}
