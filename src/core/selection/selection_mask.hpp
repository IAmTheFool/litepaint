#pragma once
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>
#include "core/geometry/irect.hpp"
#include "core/raster/polygon.hpp"

// Which pixels are selected: a box in picture pixels and one byte per pixel of
// it. Built clipped to the picture, so a mask never names a pixel outside it.
class SelectionMask
{
public:
    SelectionMask() = default;

    static SelectionMask rect(const IRect& r, const IRect& canvas)
    {
        SelectionMask m(r.intersect(canvas));
        std::fill(m.bits_.begin(), m.bits_.end(), std::uint8_t{1});
        return m;
    }

    // Free-form: the inside (non-zero rule) and the pixels on the outline.
    static SelectionMask polygon(std::span<const raster::Vertex> p, const IRect& canvas)
    {
        if (p.empty())
            return {};
        IRect box{p[0].x, p[0].y, p[0].x + 1, p[0].y + 1};
        for (const raster::Vertex v : p)
            box = box.united(IRect{v.x, v.y, v.x + 1, v.y + 1});
        SelectionMask m(box.intersect(canvas));
        if (m.empty())
            return m;
        raster::fillPolygon(m, p, m.box_);
        raster::strokePolygon(m, raster::Stamp::square(1), p, m.box_);
        return m;
    }

    // A mask over `box` holding the pixels `selected(x, y)` says yes to.
    template <class Fn>
    static SelectionMask where(const IRect& box, Fn selected)
    {
        SelectionMask m(box);
        for (int y = m.box_.y0; y < m.box_.y1; ++y)
            for (int x = m.box_.x0; x < m.box_.x1; ++x)
                m.bits_[m.index(x, y)] = selected(x, y) ? 1 : 0;
        return m;
    }

    bool empty() const { return box_.empty(); }
    const IRect& box() const { return box_; }
    bool contains(int x, int y) const { return box_.contains(x, y) && bits_[index(x, y)] != 0; }

    // The rasterizers' sink.
    void plot(int x, int y, int coverage)
    {
        if (coverage > 0 && box_.contains(x, y))
            bits_[index(x, y)] = 1;
    }

    // Invert Selection: every pixel of `canvas` that was not selected. The box
    // is the whole canvas; it is not shrunk to fit.
    SelectionMask inverted(const IRect& canvas) const
    {
        SelectionMask m(canvas);
        for (int y = m.box_.y0; y < m.box_.y1; ++y)
            for (int x = m.box_.x0; x < m.box_.x1; ++x)
                m.bits_[m.index(x, y)] = contains(x, y) ? 0 : 1;
        return m;
    }

private:
    explicit SelectionMask(const IRect& box)
        : box_(box), bits_(static_cast<std::size_t>(box.width()) * static_cast<std::size_t>(box.height()), 0)
    {
    }

    std::size_t index(int x, int y) const
    {
        return static_cast<std::size_t>(y - box_.y0) * static_cast<std::size_t>(box_.width()) +
               static_cast<std::size_t>(x - box_.x0);
    }

    IRect box_;
    std::vector<std::uint8_t> bits_;
};
