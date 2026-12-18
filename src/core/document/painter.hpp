#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <utility>
#include <vector>
#include "core/color/rgba.hpp"
#include "core/document/paint_surface.hpp"
#include "core/document/pixel_delta.hpp"
#include "core/geometry/irect.hpp"
#include "core/raster/blend.hpp"

// Paints ONE stroke (one color, one opacity) onto a surface. It is the sink the
// raster functions report coverage to (raster/stamp.hpp): plot(x, y, coverage).
//
// THE RULE that makes a translucent stroke look right: a pixel ends as the color
// the pixel had BEFORE this stroke, painted over with the stroke's color at
// (opacity x the LARGEST coverage any part of the stroke gave that pixel). So a
// line made of overlapping stamps, or a path that crosses itself, is as dark as
// one coat of paint, not as dark as the number of overlaps. To do that a painter
// remembers, for each 128 x 128 square it has reached, the pixels as they were
// (`base`) and the largest coverage so far (`cover`). That also lets it take its
// own paint off again: restore() puts the base pixels back, which is how a shape
// preview is redrawn without keeping the picture around.
//
// The color's alpha is the opacity. A painter in Erase mode paints no color: the same rule
// takes that much of the pixel's alpha away (raster::erased), so a soft edge is a soft hole.
// A painter belongs to ONE edit: when the edit
// ends (or a new document replaces it) alive() turns false and every call does
// nothing, so a tool that outlives a Clear cannot draw on the page.
//
// Draw inside draw(): it runs your function with the painter as the sink and then
// tells the surface what changed, once.
// What a painter does to a pixel it covers: lay its color over it, or take it away.
enum class PaintMode
{
    Over,
    Erase,
};

class Painter
{
public:
    Painter(PaintSurface& surface, Rgba8 color, PaintMode mode = PaintMode::Over)
        : s_(surface), color_(color), mode_(mode), session_(surface.session())
    {
        const Bitmap& b = s_.pixels();
        cols_ = (b.width() + kChunkSize - 1) / kChunkSize;
        rows_ = (b.height() + kChunkSize - 1) / kChunkSize;
        chunks_.resize(static_cast<std::size_t>(cols_) * static_cast<std::size_t>(rows_));
    }
    Painter(const Painter&) = delete;
    Painter& operator=(const Painter&) = delete;

    // True while the edit this painter was made for is the one that is open.
    bool alive() const { return s_.accepting() && s_.session() == session_; }

    // The pixels a line or shape may reach: the whole picture.
    IRect clip() const { return s_.pixels().bounds(); }

    // The box of everything painted and not taken back.
    const IRect& painted() const { return painted_; }

    template <class Fn>
    void draw(Fn&& fn)
    {
        if (!alive())
            return;
        fn(*this);
        flush();
    }

    // The sink call. Use inside draw().
    void plot(int x, int y, std::uint8_t coverage)
    {
        Bitmap& bm = s_.pixels();
        if (coverage == 0 || !bm.contains(x, y))
            return;
        // x and y are inside the bitmap, so not negative: shifts and masks instead of / and %.
        static_assert(kChunkSize == 128, "the shifts below are for 128");
        const unsigned ux = static_cast<unsigned>(x), uy = static_cast<unsigned>(y);
        Chunk& c = chunk(static_cast<int>(ux >> 7), static_cast<int>(uy >> 7));
        const std::size_t i = static_cast<std::size_t>(uy & 127u) * kChunkSize + static_cast<std::size_t>(ux & 127u);
        if (coverage <= c.cover[i])
            return;
        Rgba8& px = bm.at(x, y);
        if (c.cover[i] == 0)
            c.base[i] = px;
        c.cover[i] = coverage;
        px = mode_ == PaintMode::Erase ? raster::erased(c.base[i], coverage)
                                       : raster::over(c.base[i], raster::withCoverage(color_, coverage));
        const IRect one{x, y, x + 1, y + 1};
        dirty_ = dirty_.united(one);
        painted_ = painted_.united(one);
    }

    // Takes this painter's paint off the pixels of `r`: they go back to what they
    // were before the stroke, and later painting there starts from nothing.
    void restore(const IRect& r)
    {
        if (!alive())
            return;
        Bitmap& bm = s_.pixels();
        const IRect area = bm.bounds().intersect(r);
        for (int cy = area.y0 / kChunkSize; !area.empty() && cy <= (area.y1 - 1) / kChunkSize; ++cy)
            for (int cx = area.x0 / kChunkSize; cx <= (area.x1 - 1) / kChunkSize; ++cx)
            {
                Chunk* c = chunks_[static_cast<std::size_t>(cy) * static_cast<std::size_t>(cols_) + static_cast<std::size_t>(cx)].get();
                if (!c)
                    continue;
                const IRect part = area.intersect(IRect{cx * kChunkSize, cy * kChunkSize, (cx + 1) * kChunkSize, (cy + 1) * kChunkSize});
                for (int y = part.y0; y < part.y1; ++y)
                    for (int x = part.x0; x < part.x1; ++x)
                    {
                        const std::size_t i = static_cast<std::size_t>(y % kChunkSize) * kChunkSize + static_cast<std::size_t>(x % kChunkSize);
                        if (c->cover[i] == 0)
                            continue;
                        bm.at(x, y) = c->base[i];
                        c->cover[i] = 0;
                    }
                dirty_ = dirty_.united(part);
            }
        flush();
    }

    // Takes all of it off.
    void restoreAll()
    {
        const IRect r = painted_;
        painted_ = IRect{};
        restore(r);
    }

private:
    struct Chunk
    {
        static constexpr std::size_t kArea = static_cast<std::size_t>(kChunkSize) * kChunkSize;
        std::array<std::uint8_t, kArea> cover{};
        std::vector<Rgba8> base = std::vector<Rgba8>(kArea);
    };

    // The data of square (cx, cy), made (and its old pixels saved by the surface)
    // the first time the stroke reaches it.
    Chunk& chunk(int cx, int cy)
    {
        std::unique_ptr<Chunk>& slot = chunks_[static_cast<std::size_t>(cy) * static_cast<std::size_t>(cols_) + static_cast<std::size_t>(cx)];
        if (!slot)
        {
            s_.willWrite(IRect{cx * kChunkSize, cy * kChunkSize, (cx + 1) * kChunkSize, (cy + 1) * kChunkSize});
            slot = std::make_unique<Chunk>();
        }
        return *slot;
    }

    void flush()
    {
        if (!dirty_.empty())
            s_.wrote(dirty_);
        dirty_ = IRect{};
    }

    PaintSurface& s_;
    Rgba8 color_;
    PaintMode mode_;
    std::uint64_t session_;
    int cols_ = 0, rows_ = 0;
    std::vector<std::unique_ptr<Chunk>> chunks_;
    IRect dirty_, painted_;
};
