#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include "core/document/artwork.hpp"

// Resize and Skew of the whole picture: the dialog's numbers and the pixels.

// The dialog's Width and Height, in percent or pixels of a baseW x baseH picture.
struct ResizeForm
{
    int baseW = 1, baseH = 1;
    int w = 100, h = 100;
    bool percent = true, keepAspect = true;

    static int scale(int v, int num, int den)
    {
        const std::int64_t r = (std::int64_t{v} * num + den / 2) / den;
        return static_cast<int>(std::clamp<std::int64_t>(r, 1, 1000000));
    }
    void reset(int width, int height) { *this = ResizeForm{width, height}; }
    void setWidth(int v)
    {
        w = v;
        if (keepAspect)
            h = percent ? v : scale(v, baseH, baseW);
    }
    void setHeight(int v)
    {
        h = v;
        if (keepAspect)
            w = percent ? v : scale(v, baseW, baseH);
    }
    void setPercent(bool p)
    {
        if (p == percent)
            return;
        w = p ? scale(w, 100, baseW) : scale(baseW, w, 100);
        h = p ? scale(h, 100, baseH) : scale(baseH, h, 100);
        percent = p;
    }
    int targetWidth() const { return percent ? scale(baseW, w, 100) : w; }
    int targetHeight() const { return percent ? scale(baseH, h, 100) : h; }
};

// Area averaging (alpha-weighted): a whole-number enlargement stays crisp, and a
// reduction uses every source pixel.
inline Bitmap resized(const Bitmap& src, int width, int height)
{
    Bitmap out(width, height, Rgba8{0, 0, 0, 0});
    const double sx = double(src.width()) / width, sy = double(src.height()) / height;
    for (int y = 0; y < height; ++y)
        for (int x = 0; x < width; ++x)
        {
            const double x0 = x * sx, x1 = (x + 1) * sx, y0 = y * sy, y1 = (y + 1) * sy;
            double r = 0, g = 0, b = 0, a = 0, area = 0;
            for (int v = int(y0); v < src.height() && v < y1; ++v)
                for (int u = int(x0); u < src.width() && u < x1; ++u)
                {
                    const double k = (std::min<double>(x1, u + 1) - std::max<double>(x0, u)) *
                                     (std::min<double>(y1, v + 1) - std::max<double>(y0, v));
                    const Rgba8 p = src.at(u, v);
                    area += k;
                    a += k * p.a;
                    r += k * p.a * p.r;
                    g += k * p.a * p.g;
                    b += k * p.a * p.b;
                }
            const auto byte = [](double d) { return static_cast<std::uint8_t>(std::clamp(std::lround(d), 0L, 255L)); };
            if (a > 0)
                out.at(x, y) = Rgba8{byte(r / a), byte(g / a), byte(b / a), byte(a / area)};
        }
    return out;
}

// Slants by whole pixels. Horizontal: a positive angle moves lower rows right.
// Vertical: a positive angle moves columns further right down. `fill` covers the
// new corners. Empty when the result would exceed kMaxPageSize.
inline Bitmap skewed(const Bitmap& src, int degrees, bool horizontal, Rgba8 fill)
{
    if (degrees == 0)
        return src;
    const double t = std::tan(std::clamp(degrees, -89, 89) * 3.14159265358979323846 / 180.0);
    const int lines = horizontal ? src.height() : src.width();
    const long extra = std::lround(std::abs(t) * (lines - 1));
    const long width = src.width() + (horizontal ? extra : 0), height = src.height() + (horizontal ? 0 : extra);
    if (width > kMaxPageSize || height > kMaxPageSize)
        return {};
    Bitmap out(int(width), int(height), fill);
    for (int y = 0; y < src.height(); ++y)
        for (int x = 0; x < src.width(); ++x)
        {
            const int line = horizontal ? y : x;
            const int off = int(std::lround(std::abs(t) * (t > 0 ? line : lines - 1 - line)));
            out.at(x + (horizontal ? off : 0), y + (horizontal ? 0 : off)) = src.at(x, y);
        }
    return out;
}
