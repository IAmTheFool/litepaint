// The Pen's CPU cost. A guard, not a benchmark
// (about 0.1 ms a move at width 100 on a 4096 x 4096 page, 1 ms to release) leave room for a frame
// (16.7 ms at 60 fps), and these cases fail when a move's cost starts to depend on the PAGE instead of the
// move. What a window and a GPU add (the upload, the frame) is in manual-tests.md.
//
// Three of the four cases are exact and run in every build. The fourth compares times, so it only means
// something in an optimized build without a sanitizer; elsewhere it skips. Headers: core/tools/pen_tool.hpp,
// freehand_tool.hpp, core/document/artwork.hpp, changed_region.hpp.

#if defined(__SANITIZE_ADDRESS__) || defined(__SANITIZE_THREAD__)
#define LITEPAINT_TIMING_UNRELIABLE 1
#elif defined(__has_feature)
#if __has_feature(address_sanitizer) || __has_feature(thread_sanitizer)
#define LITEPAINT_TIMING_UNRELIABLE 1
#endif
#endif
#ifndef NDEBUG
#define LITEPAINT_TIMING_UNRELIABLE 1
#endif

namespace
{
constexpr float kStep = 6.0f; // pixels between pen points: a moderately fast stroke

// An outward spiral of points kStep apart, 12 px between turns, around (cx, cy): ends 186 px out after 1500 points.
std::vector<Point> penSpiral(int n, float cx, float cy)
{
    std::vector<Point> pts;
    float theta = 0.0f, r = 20.0f;
    for (int i = 0; i < n; ++i)
    {
        pts.push_back({cx + r * std::cos(theta), cy + r * std::sin(theta)});
        theta += kStep / r;
        r = 20.0f + 12.0f * theta / 6.2831853f;
    }
    return pts;
}

// A rig whose picture is side x side and whose brush is `width` wide, with the press done.
struct PenRun
{
    ToolRig r;
    std::vector<Point> pts = penSpiral(1500, 512.0f, 512.0f);
    PenRun(int side, float width)
    {
        r.art.reset(side, side);
        r.brush.width = width;
        r.down(pts.front());
        r.art.takeChanged();
    }
};

#ifndef LITEPAINT_TIMING_UNRELIABLE
double penMovesMs(int side, float width) // mean milliseconds per move, the best of three strokes
{
    double best = 1e9;
    for (int rep = 0; rep < 3; ++rep)
    {
        PenRun run(side, width);
        const auto t0 = std::chrono::steady_clock::now();
        for (std::size_t i = 1; i < run.pts.size(); ++i)
            run.r.move(run.pts[i]);
        const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        best = std::min(best, ms / static_cast<double>(run.pts.size() - 1));
    }
    return best;
}
#endif
} // namespace

TEST_CASE("A pen move changes a box about as big as the brush, on a 4096 x 4096 page too", "[tools][pen][perf]")
{
    for (const float width : {4.0f, 30.0f, 100.0f})
    {
        PenRun run(4096, width);
        const int allowed = static_cast<int>(width + 3.0f * kStep + 24.0f); // the brush, a few steps of lag, the rounding
        int widest = 0;
        bool whole = false;
        for (std::size_t i = 1; i < run.pts.size(); ++i)
        {
            run.r.move(run.pts[i]);
            const ChangedRegion ch = run.r.art.takeChanged();
            whole = whole || ch.all();
            if (ch.any() && !ch.all())
                widest = std::max({widest, ch.bounds().x1 - ch.bounds().x0, ch.bounds().y1 - ch.bounds().y0});
        }
        CAPTURE(width, widest, allowed);
        REQUIRE_FALSE(whole); // "everything changed" would make the canvas repaint the page on every move
        REQUIRE(widest <= allowed);
        REQUIRE(widest >= static_cast<int>(width)); // and the guard sees the strokes: a box smaller than the brush would be a bug too
        run.r.up(run.pts.back());
    }
}

TEST_CASE("A pen stroke's undo step holds the squares it crossed, not the page", "[tools][pen][perf]")
{
    for (const float width : {30.0f, 100.0f})
    {
        PenRun run(4096, width);
        for (std::size_t i = 1; i < run.pts.size(); ++i)
            run.r.move(run.pts[i]);
        run.r.up(run.pts.back());
        // The spiral reaches 186 px + half the brush from (512, 512): at most 4 x 4 squares of 128 x 128 (64 KB each).
        // Allow 24; the page has 1024 squares, so a stroke that saved the page would be 64 MB.
        constexpr std::size_t kSquareBytes = std::size_t{128} * 128 * 4;
        CAPTURE(width, run.r.art.history().undoBytes());
        REQUIRE(run.r.art.history().undoSteps() == 1);
        REQUIRE(run.r.art.history().undoBytes() > 0);
        REQUIRE(run.r.art.history().undoBytes() <= 24 * kSquareBytes);
    }
}

TEST_CASE("A pen stroke paints the same pixels on a small page and on a 4096 x 4096 one", "[tools][pen][perf]")
{
    // The guard above would also pass if the pen painted nothing: this ties it to the picture. Compare the part
    // of the pages the stroke can reach.
    PenRun small(1024, 30.0f), big(4096, 30.0f);
    for (std::size_t i = 1; i < small.pts.size(); ++i)
    {
        small.r.move(small.pts[i]);
        big.r.move(big.pts[i]);
    }
    small.r.up(small.pts.back());
    big.r.up(big.pts.back());
    bool same = true;
    int inked = 0;
    for (int y = 0; y < 1024 && same; ++y)
        for (int x = 0; x < 1024; ++x)
        {
            same = same && small.r.at(x, y) == big.r.at(x, y);
            inked += small.r.inked(x, y) ? 1 : 0;
        }
    REQUIRE(same);
    REQUIRE(inked > 10000);
}

TEST_CASE("A pen move costs the same on a big page as on a small one, and fits a frame", "[tools][pen][perf]")
{
#ifdef LITEPAINT_TIMING_UNRELIABLE
    SKIP("timings mean something only in an optimized build without a sanitizer");
#else
    for (const float width : {30.0f, 100.0f})
    {
        const double small = penMovesMs(1024, width), big = penMovesMs(4096, width);
        CAPTURE(width, small, big);
        // Not the page's size: a move on a 16 times bigger page may cost some more (the caches), not several times more.
        REQUIRE(big <= 4.0 * small + 0.05);
        REQUIRE(big <= 3.0);
    }
    PenRun run(4096, 100.0f);
    for (std::size_t i = 1; i < run.pts.size(); ++i)
        run.r.move(run.pts[i]);
    const auto t0 = std::chrono::steady_clock::now();
    run.r.up(run.pts.back()); // the release compares and compresses the squares the stroke touched
    const double upMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    CAPTURE(upMs);
    REQUIRE(upMs <= 20.0); // about 1 ms measured;
#endif
}
