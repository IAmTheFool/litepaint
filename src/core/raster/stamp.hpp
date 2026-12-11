#pragma once
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>
#include "core/geometry/irect.hpp"

// How the raster code paints: every shape is described by calling
//     sink.plot(x, y, coverage)
// for each pixel it touches, where coverage 1..255 says how much of the pixel the
// shape covers (255: all of it). A pixel may be reported many times (the stamps
// of a thick line overlap); the sink keeps the largest coverage. Nothing in
// core/raster knows what the sink does with it: the document's Painter writes
// color, a test counts pixels.
namespace raster
{

// A small mask that is pressed onto the picture at a point: the pen's tip. A line
// is "a stamp placed at every step" (see lines.hpp), so the stamp decides what a
// thick line looks like at its ends and along its sides.
//
// `size` is the diameter in whole pixels (at least 1). The stamp is placed on a
// CENTER pixel and covers `left() = size / 2` pixels to the left of and above it
// and the rest to the right and below, so an odd size is centered on the pixel
// and an even size has its extra pixel on the right and bottom. Coverage here is
// 0 or 255 (hard edges, Decision D3); a textured brush later puts other values in.
class Stamp
{
public:
    enum class Shape : std::uint8_t
    {
        Round,  // the pixels whose center lies inside the circle of diameter `size`
        Square, // all size x size pixels
    };

    explicit Stamp(Shape shape = Shape::Round, int size = 1)
        : size_(std::max(size, 1)), cover_(cells(size_), 0), first_(static_cast<std::size_t>(size_), 0), last_(static_cast<std::size_t>(size_), -1)
    {
        const int d = size_;
        for (int j = 0; j < d; ++j)
            for (int i = 0; i < d; ++i)
            {
                bool in = true;
                if (shape == Shape::Round)
                {
                    // Pixel center (i + 1/2, j + 1/2) against the circle around (d/2, d/2) of radius d/2,
                    // multiplied out by 2 and then squared so that it is exact in integers.
                    const long long dx = 2LL * i + 1 - d, dy = 2LL * j + 1 - d;
                    in = dx * dx + dy * dy <= static_cast<long long>(d) * d;
                }
                cover_[static_cast<std::size_t>(j) * static_cast<std::size_t>(d) + static_cast<std::size_t>(i)] =
                    in ? 255 : 0;
            }
        findRuns();
    }

    static Stamp round(int size) { return Stamp(Shape::Round, size); }
    static Stamp square(int size) { return Stamp(Shape::Square, size); }

    int size() const { return size_; }
    int left() const { return size_ / 2; } // pixels before the center pixel, in x and in y
    int right() const { return size_ - 1 - left(); }

    // Coverage of the cell (i, j), 0 <= i, j < size.
    std::uint8_t at(int i, int j) const
    {
        return cover_[static_cast<std::size_t>(j) * static_cast<std::size_t>(size_) + static_cast<std::size_t>(i)];
    }

    // True when every row is one unbroken run of full coverage (round and square stamps are):
    // then rowFirst/rowLast describe the stamp completely, and Stamper can press it cheaply.
    bool solid() const { return solid_; }
    // The first and last covered cell of row j; rowFirst > rowLast when the row is empty. Only
    // meaningful when solid().
    int rowFirst(int j) const { return first_[static_cast<std::size_t>(j)]; }
    int rowLast(int j) const { return last_[static_cast<std::size_t>(j)]; }

    // Number of pixels with coverage.
    int pixelCount() const { return static_cast<int>(std::count_if(cover_.begin(), cover_.end(), [](std::uint8_t c) { return c != 0; })); }

private:
    static std::size_t cells(int s) { return static_cast<std::size_t>(s) * static_cast<std::size_t>(s); }

    void findRuns()
    {
        for (int j = 0; j < size_; ++j)
        {
            int a = size_, b = -1, count = 0;
            for (int i = 0; i < size_; ++i)
                if (at(i, j))
                {
                    a = std::min(a, i);
                    b = i;
                    ++count;
                    solid_ = solid_ && at(i, j) == 255;
                }
            solid_ = solid_ && (count == 0 || count == b - a + 1);
            first_[static_cast<std::size_t>(j)] = a;
            last_[static_cast<std::size_t>(j)] = b;
        }
    }

    int size_;
    std::vector<std::uint8_t> cover_;
    std::vector<int> first_, last_;
    bool solid_ = true;
};

// Presses the stamp on (cx, cy): plots every covered cell.
template <class Sink>
void place(Sink& sink, const Stamp& st, int cx, int cy)
{
    const int x0 = cx - st.left(), y0 = cy - st.left();
    for (int j = 0; j < st.size(); ++j)
        for (int i = 0; i < st.size(); ++i)
            if (const std::uint8_t c = st.at(i, j))
                sink.plot(x0 + i, y0 + j, c);
}

// True when a stamp pressed on (cx, cy) cannot reach `clip`.
inline bool stampOutside(const Stamp& st, int cx, int cy, const IRect& clip)
{
    return cx + st.right() < clip.x0 || cx - st.left() >= clip.x1 || cy + st.right() < clip.y0 ||
           cy - st.left() >= clip.y1;
}

// Presses one stamp at a series of points, plotting only what the stamp ADDS to the
// stamps pressed before it: a pixel a previous press already covered is not reported
// again. A line of stamps then costs the pixels of its outline, not size x size per
// step (a 100 pixel pen drawing is about 100 times less work). The sink sees the same
// set of pixels, at full coverage, as with place() for every press: the sink keeps the
// largest coverage, so leaving out a pixel already reported at 255 changes nothing.
//
// Only solid stamps (Stamp::solid()) are pressed this way; any other stamp, and any
// press that does not overlap the last one, is plain place(). Presses whose stamp cannot
// reach `clip` are skipped.
template <class Sink>
class Stamper
{
public:
    Stamper(Sink& sink, const Stamp& st, const IRect& clip) : sink_(sink), st_(st), clip_(clip) {}

    void press(int cx, int cy)
    {
        if (stampOutside(st_, cx, cy, clip_))
            return;
        if (!st_.solid() || !have_)
            place(sink_, st_, cx, cy);
        else
            pressNew(cx, cy);
        have_ = true;
        lx_ = cx;
        ly_ = cy;
    }

private:
    // Plots the cells of the stamp at (cx, cy) that the stamp at (lx_, ly_) does not cover.
    void pressNew(int cx, int cy)
    {
        const int left = st_.left();
        for (int j = 0; j < st_.size(); ++j)
        {
            const int a = st_.rowFirst(j), b = st_.rowLast(j);
            if (a > b)
                continue;
            const int y = cy - left + j;
            const int x0 = cx - left + a, x1 = cx - left + b; // this row, inclusive
            int p0 = 1, p1 = 0;                                // the previous stamp's run on this row
            const int jp = y - (ly_ - left);
            if (jp >= 0 && jp < st_.size() && st_.rowFirst(jp) <= st_.rowLast(jp))
            {
                p0 = lx_ - left + st_.rowFirst(jp);
                p1 = lx_ - left + st_.rowLast(jp);
            }
            if (p0 > p1 || p1 < x0 || p0 > x1)
            {
                for (int x = x0; x <= x1; ++x)
                    sink_.plot(x, y, 255);
                continue;
            }
            for (int x = x0; x < std::min(p0, x1 + 1); ++x)
                sink_.plot(x, y, 255);
            for (int x = std::max(p1 + 1, x0); x <= x1; ++x)
                sink_.plot(x, y, 255);
        }
    }

    Sink& sink_;
    const Stamp& st_;
    IRect clip_;
    bool have_ = false;
    int lx_ = 0, ly_ = 0;
};

} // namespace raster
