#pragma once
#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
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
            c.setBase(i, px);
        c.cover[i] = coverage;
        px = mode_ == PaintMode::Erase ? raster::erased(c.base(i), coverage)
                                       : raster::over(c.base(i), raster::withCoverage(color_, coverage));
        const IRect one{x, y, x + 1, y + 1};
        dirty_ = dirty_.united(one);
        painted_ = painted_.united(one);
    }

    // plot(x, y, 255) for the pixels x0 <= x < x1 of row y, in one call: what a fill reports
    // (raster::floodFill uses it when the sink has it). The result is exactly that of the
    // single calls, but the chunk is looked up once per 128 pixels and the dirty box grows once
    // per piece instead of once per pixel.
    void plotRun(int y, int x0, int x1)
    {
        Bitmap& bm = s_.pixels();
        if (y < 0 || y >= bm.height())
            return;
        x0 = std::max(x0, 0);
        x1 = std::min(x1, bm.width());
        // An opaque color laid over anything is that color (raster::over's first rule).
        const bool plain = mode_ == PaintMode::Over && color_.a == 255;
        const Rgba8 coat = raster::withCoverage(color_, 255);
        Rgba8* row = bm.row(y);
        const unsigned uy = static_cast<unsigned>(y);
        const std::size_t line = static_cast<std::size_t>(uy & 127u) * kChunkSize;
        for (int x = x0; x < x1;)
        {
            const int cx = x >> 7;
            const int end = std::min(x1, (cx + 1) << 7);
            Chunk& c = chunk(cx, static_cast<int>(uy >> 7));
            int first = -1, last = -1;
            const std::size_t k0 = line + static_cast<std::size_t>(x & 127), n = static_cast<std::size_t>(end - x);
            // The usual case, by far: nothing of this stroke reached this piece of the row yet.
            // Then the whole piece is saved and painted with block operations.
            if (plain && std::all_of(c.cover.begin() + static_cast<std::ptrdiff_t>(k0), c.cover.begin() + static_cast<std::ptrdiff_t>(k0 + n),
                                     [](std::uint8_t v) { return v == 0; }))
            {
                static_assert(sizeof(Rgba8) == sizeof(std::uint32_t));
                std::memcpy(&c.baseWords[k0], row + x, n * sizeof(Rgba8));
                std::memset(&c.cover[k0], 255, n);
                std::fill(row + x, row + end, color_);
                first = x;
                last = end - 1;
            }
            else
                for (int i = x; i < end; ++i)
                {
                    const std::size_t k = line + static_cast<std::size_t>(i & 127);
                    if (c.cover[k] == 255)
                        continue;
                    if (c.cover[k] == 0)
                        c.setBase(k, row[i]);
                    c.cover[k] = 255;
                    row[i] = plain ? color_ : mode_ == PaintMode::Erase ? raster::erased(c.base(k), 255) : raster::over(c.base(k), coat);
                    if (first < 0)
                        first = i;
                    last = i;
                }
            if (first >= 0)
            {
                const IRect piece{first, y, last + 1, y + 1};
                dirty_ = dirty_.united(piece);
                painted_ = painted_.united(piece);
            }
            x = end;
        }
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
                        bm.at(x, y) = c->base(i);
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
        // The pixels as they were, as raw words. NOT initialized (a new chunk would otherwise write
        // 64 KB it never reads: base[k] means something only where cover[k] != 0), so a Chunk is
        // made with `new Chunk`, never with make_unique, which would zero it all.
        std::array<std::uint32_t, kArea> baseWords;
        Rgba8 base(std::size_t k) const { return std::bit_cast<Rgba8>(baseWords[k]); }
        void setBase(std::size_t k, Rgba8 c) { baseWords[k] = std::bit_cast<std::uint32_t>(c); }
    };

    // The data of square (cx, cy), made (and its old pixels saved by the surface)
    // the first time the stroke reaches it.
    Chunk& chunk(int cx, int cy)
    {
        std::unique_ptr<Chunk>& slot = chunks_[static_cast<std::size_t>(cy) * static_cast<std::size_t>(cols_) + static_cast<std::size_t>(cx)];
        if (!slot)
        {
            s_.willWrite(IRect{cx * kChunkSize, cy * kChunkSize, (cx + 1) * kChunkSize, (cy + 1) * kChunkSize});
            slot.reset(new Chunk); // not make_unique: see Chunk::baseWords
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
