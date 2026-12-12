#pragma once
#include <algorithm>
#include <cstdlib>
#include <span>
#include <vector>
#include "core/geometry/irect.hpp"
#include "core/raster/polygon.hpp"
#include "core/shapes/shape_kind.hpp"
#include "core/shapes/shape_paths.hpp"

// Turns a shape of the catalog into a polygon of whole pixels that fills a box.
// Integers only, so a shape is the same picture on every compiler. Offsets are
// measured from the box's middle and rounded away from zero, which keeps a
// mirror-symmetric outline mirror symmetric in pixels.
namespace shapes
{
inline constexpr int kFine = 16; // curve points are computed in 1/16 pixel

namespace detail
{
// n / d rounded half away from zero (d > 0).
constexpr long long roundDiv(long long n, long long d) { return n >= 0 ? (n + d / 2) / d : -((-n + d / 2) / d); }

struct Fine
{
    long long x = 0, y = 0; // from the middle of the box, in 1/16 pixel
};

// From the middle-relative fine value back to a pixel of lo..lo+span.
constexpr int toPixel(long long v, int lo, int span)
{
    const long long half = static_cast<long long>(span) * kFine / 2;
    if (v <= 0)
        return lo + static_cast<int>(roundDiv(v + half, kFine));
    return lo + span - static_cast<int>(roundDiv(half - v, kFine));
}

inline void push(std::vector<raster::Vertex>& out, const IRect& box, Fine p)
{
    const raster::Vertex v{toPixel(p.x, box.x0, box.width() - 1), toPixel(p.y, box.y0, box.height() - 1)};
    if (out.empty() || out.back().x != v.x || out.back().y != v.y)
        out.push_back(v);
}

inline void curveTo(std::vector<raster::Vertex>& out, const IRect& box, Fine p0, Fine c1, Fine c2, Fine p1)
{
    auto dist = [](Fine a, Fine b) { return std::llabs(a.x - b.x) + std::llabs(a.y - b.y); };
    const long long n = std::clamp((dist(p0, c1) + dist(c1, c2) + dist(c2, p1)) / (4LL * kFine), 4LL, 64LL);
    for (long long k = 1; k <= n; ++k)
    {
        const long long m = n - k;
        const long long a = m * m * m, b = 3 * m * m * k, c = 3 * m * k * k, d = k * k * k, all = n * n * n;
        push(out, box,
             Fine{roundDiv(a * p0.x + b * c1.x + c * c2.x + d * p1.x, all),
                  roundDiv(a * p0.y + b * c1.y + c * c2.y + d * p1.y, all)});
    }
}

inline std::vector<raster::Vertex> flatten(std::span<const Node> nodes, const IRect& box)
{
    const long long w = box.width() - 1, h = box.height() - 1;
    auto fine = [&](UnitPoint u)
    {
        return Fine{roundDiv((2LL * u.x - kUnit) * w * kFine, 2LL * kUnit),
                    roundDiv((2LL * u.y - kUnit) * h * kFine, 2LL * kUnit)};
    };
    std::vector<raster::Vertex> out;
    Fine at = fine(nodes.front().to);
    push(out, box, at);
    for (const Node& n : nodes.subspan(1))
    {
        const Fine to = fine(n.to);
        if (n.curve)
            curveTo(out, box, at, fine(n.c1), fine(n.c2), to);
        else
            push(out, box, to);
        at = to;
    }
    return out;
}

// A rounded rectangle's corners keep their size in pixels however wide the box is,
// so it is built for the box rather than scaled from the unit square.
inline std::vector<raster::Vertex> roundedRect(const IRect& box)
{
    const long long w = static_cast<long long>(box.width() - 1) * kFine, h = static_cast<long long>(box.height() - 1) * kFine;
    const long long r = std::min({std::min(w, h) / 4, 20LL * kFine});
    const long long k = r - r * 552 / 1000; // control point distance from the corner
    const long long x0 = -w / 2, x1 = w / 2, y0 = -h / 2, y1 = h / 2;
    std::vector<raster::Vertex> out;
    push(out, box, {x0 + r, y0});
    push(out, box, {x1 - r, y0});
    curveTo(out, box, {x1 - r, y0}, {x1 - k, y0}, {x1, y0 + k}, {x1, y0 + r});
    push(out, box, {x1, y1 - r});
    curveTo(out, box, {x1, y1 - r}, {x1, y1 - k}, {x1 - k, y1}, {x1 - r, y1});
    push(out, box, {x0 + r, y1});
    curveTo(out, box, {x0 + r, y1}, {x0 + k, y1}, {x0, y1 - k}, {x0, y1 - r});
    push(out, box, {x0, y0 + r});
    curveTo(out, box, {x0, y0 + r}, {x0, y0 + k}, {x0 + k, y0}, {x0 + r, y0});
    return out;
}
} // namespace detail

// The corners of `kind` filling the pixel box `box` (its last row and column are
// box.y1 - 1 and box.x1 - 1). The polygon closes from the last corner to the first.
inline std::vector<raster::Vertex> outline(ShapeKind kind, const IRect& box)
{
    if (box.empty())
        return {};
    auto from = [&](std::span<const Node> nodes) { return detail::flatten(nodes, box); };
    switch (kind)
    {
    case ShapeKind::Oval: return from(kOval);
    case ShapeKind::Rectangle: return from(kRectangle);
    case ShapeKind::RoundedRectangle: return detail::roundedRect(box);
    case ShapeKind::Triangle: return from(kTriangle);
    case ShapeKind::RightTriangle: return from(kRightTriangle);
    case ShapeKind::Diamond: return from(kDiamond);
    case ShapeKind::Pentagon: return from(kPentagon);
    case ShapeKind::Hexagon: return from(kHexagon);
    case ShapeKind::RightArrow: return from(kRightArrow);
    case ShapeKind::LeftArrow: return from(kLeftArrow);
    case ShapeKind::UpArrow: return from(kUpArrow);
    case ShapeKind::DownArrow: return from(kDownArrow);
    case ShapeKind::FourPointStar: return from(kStar4);
    case ShapeKind::FivePointStar: return from(kStar5);
    case ShapeKind::SixPointStar: return from(kStar6);
    case ShapeKind::RoundedCallout: return from(kRoundedCallout);
    case ShapeKind::OvalCallout: return from(kOvalCallout);
    case ShapeKind::CloudCallout: return from(kCloudCallout);
    case ShapeKind::Heart: return from(kHeart);
    case ShapeKind::Lightning: return from(kLightning);
    case ShapeKind::Count: break;
    }
    return {};
}
} // namespace shapes
