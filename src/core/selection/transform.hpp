#pragma once
#include <cstdint>
#include "core/raster/bitmap.hpp"

// Exact pixel transforms: nothing is resampled.
enum class Transform
{
    RotateRight,
    RotateLeft,
    Rotate180,
    FlipHorizontal,
    FlipVertical,
    InvertColors,
};

constexpr bool swapsSides(Transform t) { return t == Transform::RotateRight || t == Transform::RotateLeft; }

struct Source
{
    int x = 0, y = 0;
};

// The source pixel that lands on (x, y) of the result; w x h is the SOURCE size.
constexpr Source sourceOf(Transform t, int x, int y, int w, int h)
{
    switch (t)
    {
    case Transform::RotateRight:
        return {y, h - 1 - x};
    case Transform::RotateLeft:
        return {w - 1 - y, x};
    case Transform::Rotate180:
        return {w - 1 - x, h - 1 - y};
    case Transform::FlipHorizontal:
        return {w - 1 - x, y};
    case Transform::FlipVertical:
        return {x, h - 1 - y};
    case Transform::InvertColors:
        break;
    }
    return {x, y};
}

inline Bitmap transformed(const Bitmap& in, Transform t)
{
    const int w = in.width(), h = in.height();
    Bitmap out(swapsSides(t) ? h : w, swapsSides(t) ? w : h, Rgba8{0, 0, 0, 0});
    for (int y = 0; y < out.height(); ++y)
        for (int x = 0; x < out.width(); ++x)
        {
            const Source s = sourceOf(t, x, y, w, h);
            Rgba8 p = in.at(s.x, s.y);
            if (t == Transform::InvertColors && p.a != 0) // nothing to invert in a transparent pixel
                p = Rgba8{static_cast<std::uint8_t>(255 - p.r), static_cast<std::uint8_t>(255 - p.g),
                          static_cast<std::uint8_t>(255 - p.b), p.a};
            out.at(x, y) = p;
        }
    return out;
}
