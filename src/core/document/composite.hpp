#pragma once
#include <vector>
#include "core/document/layer.hpp"
#include "core/geometry/irect.hpp"
#include "core/raster/bitmap.hpp"
#include "core/raster/blend.hpp"

// Putting the layers together. The picture you see is the visible layers painted
// bottom to top with raster::over, each pixel's alpha first scaled by its layer's opacity. Integers
// only, rounded once, so the result is the same on every compiler (the golden hashes hold it).
//
// The BOTTOM visible layer's pixel is taken as it is (its alpha scaled, its color untouched), so a
// picture of one fully opaque layer comes out exactly as the layer is, even the r g b under an
// alpha of 0, and nothing is lost by looking at it through the compositor.
namespace layers
{

// The layer's pixel with its opacity applied.
inline Rgba8 shown(const Layer& l, int x, int y)
{
    Rgba8 p = l.bitmap.at(x, y);
    if (l.opacity != 255)
        p.a = raster::mul255(p.a, l.opacity);
    return p;
}

// The picture at one pixel (transparent outside it).
inline Rgba8 flatAt(const std::vector<Layer>& ls, int x, int y)
{
    bool first = true;
    Rgba8 out{0, 0, 0, 0};
    for (const Layer& l : ls)
    {
        if (!l.visible || !l.bitmap.contains(x, y))
            continue;
        const Rgba8 p = shown(l, x, y);
        out = first ? p : raster::over(out, p);
        first = false;
    }
    return out;
}

// The picture inside `r` (clipped to the layers) as a bitmap of that size. Empty when there are no
// layers or `r` is outside them.
inline Bitmap flatRegion(const std::vector<Layer>& ls, const IRect& r)
{
    if (ls.empty())
        return Bitmap();
    const IRect c = ls.front().bitmap.bounds().intersect(r);
    if (c.empty())
        return Bitmap();
    Bitmap out(c.width(), c.height(), Rgba8{0, 0, 0, 0});
    bool first = true;
    for (const Layer& l : ls)
    {
        if (!l.visible)
            continue;
        for (int y = 0; y < c.height(); ++y)
        {
            const Rgba8* src = l.bitmap.row(c.y0 + y) + c.x0;
            Rgba8* dst = out.row(y);
            for (int x = 0; x < c.width(); ++x)
            {
                Rgba8 p = src[x];
                if (l.opacity != 255)
                    p.a = raster::mul255(p.a, l.opacity);
                dst[x] = first ? p : raster::over(dst[x], p);
            }
        }
        first = false;
    }
    return out;
}

// The whole picture.
inline Bitmap flatten(const std::vector<Layer>& ls)
{
    return ls.empty() ? Bitmap() : flatRegion(ls, ls.front().bitmap.bounds());
}

// `upper` painted onto `lower` (Merge Down): the lower bitmap with the upper layer's pixels over
// it, at the upper layer's opacity. A hidden upper layer adds nothing.
inline Bitmap mergedDown(const Layer& lower, const Layer& upper)
{
    Bitmap out = lower.bitmap;
    if (!upper.visible)
        return out;
    for (int y = 0; y < out.height(); ++y)
        for (int x = 0; x < out.width(); ++x)
            out.at(x, y) = raster::over(out.at(x, y), shown(upper, x, y));
    return out;
}

} // namespace layers
