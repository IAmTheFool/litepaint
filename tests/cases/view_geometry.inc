// core/viewport/view_geometry.hpp: where the page sits in the view, whether a
// scrollbar shows, and how long its thumb is. The arithmetic alone, with no
// Viewport (viewport.inc covers it through the Viewport).

TEST_CASE("computeViewGeometry: a page that fits has no bars and is centered", "[viewport][geometry]")
{
    // 100 x 80 page at 1:1 in a 300 x 200 view: content is 148 x 128.
    const ViewGeometry g = computeViewGeometry(100, 80, 1.0f, 300, 200);
    REQUIRE(near(g.cw, 100 + 2 * kViewMargin, 0.001f));
    REQUIRE(near(g.ch, 80 + 2 * kViewMargin, 0.001f));
    REQUIRE_FALSE(g.hbar);
    REQUIRE_FALSE(g.vbar);
    REQUIRE(g.availW == 300.0f);
    REQUIRE(g.availH == 200.0f);
    REQUIRE(near(g.offX, (300 - g.cw) / 2, 0.001f));
    REQUIRE(near(g.offY, (200 - g.ch) / 2, 0.001f));
    REQUIRE(g.maxX == 0.0f);
    REQUIRE(g.maxY == 0.0f);
}

TEST_CASE("computeViewGeometry: an axis that overflows scrolls and is not centered", "[viewport][geometry]")
{
    // Wide but not tall: only a horizontal bar, which takes height from the view.
    const ViewGeometry g = computeViewGeometry(1000, 50, 1.0f, 300, 200);
    REQUIRE(g.hbar);
    REQUIRE_FALSE(g.vbar);
    REQUIRE(g.availW == 300.0f);
    REQUIRE(g.availH == 200.0f - kScrollbarSize);
    REQUIRE(near(g.maxX, g.cw - 300.0f, 0.001f));
    REQUIRE(g.offX == 0.0f);
    REQUIRE(g.maxY == 0.0f);
    REQUIRE(g.offY > 0.0f); // the other axis still fits, so it is centered
}

TEST_CASE("computeViewGeometry: a bar can make the other bar necessary", "[viewport][geometry]")
{
    // The page just fits the height, but the horizontal bar eats 12 units of it,
    // so the vertical bar is needed too: settled by the second pass.
    const float docH = 200.0f - 2 * kViewMargin - 5.0f; // fits 200 with 5 to spare
    const ViewGeometry g = computeViewGeometry(1000, docH, 1.0f, 300, 200);
    REQUIRE(g.hbar);
    REQUIRE(g.vbar);
    REQUIRE(g.availW == 300.0f - kScrollbarSize);
    REQUIRE(g.availH == 200.0f - kScrollbarSize);
}

TEST_CASE("computeViewGeometry: half a pixel of slack stops a bar appearing from rounding", "[viewport][geometry]")
{
    const float exact = 300.0f - 2 * kViewMargin;
    REQUIRE_FALSE(computeViewGeometry(exact, 10, 1.0f, 300, 200).hbar);        // fits exactly
    REQUIRE_FALSE(computeViewGeometry(exact + 0.4f, 10, 1.0f, 300, 200).hbar); // within the slack
    REQUIRE(computeViewGeometry(exact + 0.6f, 10, 1.0f, 300, 200).hbar);       // clearly over
}

TEST_CASE("computeViewGeometry: pxScale scales the page, not the margin", "[viewport][geometry]")
{
    const ViewGeometry half = computeViewGeometry(200, 100, 0.5f, 1000, 1000);
    REQUIRE(near(half.cw, 100 + 2 * kViewMargin, 0.001f));
    REQUIRE(near(half.ch, 50 + 2 * kViewMargin, 0.001f));
    const ViewGeometry twice = computeViewGeometry(200, 100, 2.0f, 1000, 1000);
    REQUIRE(near(twice.cw, 400 + 2 * kViewMargin, 0.001f));
}

TEST_CASE("computeViewGeometry: an empty or tiny view gives sizes of zero, never negative or NaN", "[viewport][geometry]")
{
    for (const auto& [w, h] : {std::pair{0.0f, 0.0f}, {5.0f, 5.0f}, {0.0f, 300.0f}, {300.0f, 1.0f}})
    {
        const ViewGeometry g = computeViewGeometry(816, 1056, 1.0f, w, h);
        for (float v : {g.cw, g.ch, g.availW, g.availH, g.offX, g.offY, g.maxX, g.maxY})
        {
            REQUIRE(std::isfinite(v));
            REQUIRE(v >= 0.0f);
        }
        REQUIRE(g.availW <= w);
        REQUIRE(g.availH <= h);
    }
}

TEST_CASE("computeViewGeometry: the visible area plus what scrolls is always the content", "[viewport][geometry]")
{
    for (float scale : {0.1f, 0.5f, 1.0f, 3.0f})
        for (float viewW : {100.0f, 400.0f, 2000.0f})
        {
            const ViewGeometry g = computeViewGeometry(816, 1056, scale, viewW, 500);
            REQUIRE(near(g.availW + g.maxX, std::max(g.cw, g.availW), 0.001f));
            REQUIRE(near(g.availH + g.maxY, std::max(g.ch, g.availH), 0.001f));
            REQUIRE((g.offX == 0.0f || g.maxX == 0.0f)); // centered or scrolling, never both
            REQUIRE((g.offY == 0.0f || g.maxY == 0.0f));
        }
}

TEST_CASE("Viewport geometry is computeViewGeometry of its own state", "[viewport][geometry]")
{
    Viewport vp(816, 1056);
    vp.setDpr(1.5f);
    vp.setViewSize(640, 480);
    vp.zoomAboutCenter(2.0f);
    const ViewGeometry a = vp.geometry();
    const ViewGeometry b = computeViewGeometry(vp.docW(), vp.docH(), vp.pxScale(), vp.viewW(), vp.viewH());
    REQUIRE(a.cw == b.cw);
    REQUIRE(a.ch == b.ch);
    REQUIRE(a.hbar == b.hbar);
    REQUIRE(a.vbar == b.vbar);
    REQUIRE(a.availW == b.availW);
    REQUIRE(a.availH == b.availH);
    REQUIRE(a.maxX == b.maxX);
    REQUIRE(a.maxY == b.maxY);
}

TEST_CASE("scrollbarThumb: the thumb is proportional to what is visible", "[viewport][geometry]")
{
    // Half of the content visible on a 400 track: a thumb of 200 (track^2 / content).
    const Thumb t = scrollbarThumb(400.0f, 800.0f, 0.0f, 400.0f);
    REQUIRE(near(t.len, 200.0f, 0.001f));
    REQUIRE(t.pos == 0.0f);
}

TEST_CASE("scrollbarThumb: the thumb moves from the start to the end of the track", "[viewport][geometry]")
{
    const float track = 400.0f, content = 800.0f, maxScroll = 400.0f;
    const Thumb start = scrollbarThumb(track, content, 0.0f, maxScroll);
    const Thumb mid = scrollbarThumb(track, content, 200.0f, maxScroll);
    const Thumb end = scrollbarThumb(track, content, 400.0f, maxScroll);
    REQUIRE(start.pos == 0.0f);
    REQUIRE(near(mid.pos, (track - mid.len) / 2, 0.001f));
    REQUIRE(near(end.pos + end.len, track, 0.001f)); // flush with the end
}

TEST_CASE("scrollbarThumb: never shorter than kMinThumbLen, never longer than the track", "[viewport][geometry]")
{
    REQUIRE(scrollbarThumb(400.0f, 400000.0f, 0.0f, 399600.0f).len == kMinThumbLen); // huge content
    REQUIRE(scrollbarThumb(400.0f, 100.0f, 0.0f, 0.0f).len == 400.0f);               // content smaller than the track
    REQUIRE(scrollbarThumb(10.0f, 4000.0f, 0.0f, 3990.0f).len == 10.0f);              // a track shorter than the minimum
}

TEST_CASE("scrollbarThumb: nothing to scroll puts the thumb at the start", "[viewport][geometry]")
{
    const Thumb t = scrollbarThumb(400.0f, 400.0f, 0.0f, 0.0f);
    REQUIRE(t.pos == 0.0f);
    REQUIRE(t.len == 400.0f);
    REQUIRE(scrollbarThumb(0.0f, 0.0f, 0.0f, 0.0f).len == 0.0f); // an empty track: no NaN
}
