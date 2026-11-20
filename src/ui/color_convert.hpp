#pragma once
#include "liteui.hpp"
#include "core/color/rgba.hpp"

// core/ has its own Rgba8; this is the one place it meets liteui's Color.
inline Color toColor(const Rgba8& c) { return Color{c.r, c.g, c.b, c.a}; }
