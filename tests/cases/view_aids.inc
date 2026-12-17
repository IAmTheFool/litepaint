// The View tab's aids: the pixel rulers, the pixel grid, the thumbnail (navigator) and the
// switches that show or hide them. All of it is arithmetic or state; what the canvas draws
// from it is checked by hand (docs/manual-tests.md, "View tab").

// ---- Rulers -------------------------------------------------------------------------------

TEST_CASE("Ruler scale: the smallest 1-2-5 step that keeps the labels apart", "[ruler][view]")
{
    for (float k : {0.05f, 0.1f, 0.25f, 0.5f, 1.0f, 1.5f, 2.0f, 3.2f, 4.0f, 8.0f, 12.8f, 16.0f, 32.0f, 64.0f})
    {
        const RulerScale s = rulerScale(k);
        INFO("k = " << k << ", major = " << s.major);
        REQUIRE(static_cast<float>(s.major) * k >= kRulerLabelGap);
        REQUIRE(s.minor >= 1);
        REQUIRE(s.major % s.minor == 0);
    }
    REQUIRE(rulerScale(1.0f).major == 100);
    REQUIRE(rulerScale(1.0f).minor == 10);
    REQUIRE(rulerScale(1.0f).mid);
    REQUIRE(rulerScale(10.0f).major == 10);
    REQUIRE(rulerScale(32.0f).major == 2);
    REQUIRE(rulerScale(32.0f).minor == 1);
    REQUIRE_FALSE(rulerScale(32.0f).mid);
    REQUIRE(rulerScale(0.05f).major == 2000);
}

TEST_CASE("Ruler scale: one step smaller would crowd the labels", "[ruler][view]")
{
    std::vector<long> steps; // 1, 2, 5, 10, 20, 50, ...
    for (long p = 1; p <= 100'000'000L; p *= 10)
        for (const long lead : {1L, 2L, 5L})
            steps.push_back(p * lead);
    for (int i = 0; i < 100; ++i) // k from 0.05 up to about 40, in steps of 7%
    {
        const float k = 0.05f * std::pow(1.07f, static_cast<float>(i));
        const long major = rulerScale(k).major;
        const auto it = std::find(steps.begin(), steps.end(), major);
        REQUIRE(it != steps.end()); // always a step of the sequence
        if (it != steps.begin())
            REQUIRE(static_cast<float>(*(it - 1)) * k < kRulerLabelGap); // the one before is too tight
    }
}

TEST_CASE("Ruler scale survives a k that is not a size", "[ruler][view][robust]")
{
    for (float k : {0.0f, -1.0f, std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity()})
    {
        const RulerScale s = rulerScale(k);
        REQUIRE(s.major == 1);
        REQUIRE(s.minor == 1);
    }
    REQUIRE(rulerScale(1.0e-12f).major >= 1);
}

TEST_CASE("Ruler ticks at 100%: majors every 100, mids every 50, minors every 10", "[ruler][view]")
{
    const auto ticks = rulerTicks(0.0f, 1.0f, 250.0f);
    REQUIRE(ticks.size() == 26); // 0, 10, ..., 250
    for (std::size_t i = 0; i < ticks.size(); ++i)
    {
        const long v = static_cast<long>(i) * 10;
        REQUIRE(ticks[i].value == v);
        REQUIRE(near(ticks[i].pos, static_cast<float>(v), 0.001f));
        const RulerTickLevel want = v % 100 == 0 ? RulerTickLevel::Major : v % 50 == 0 ? RulerTickLevel::Mid : RulerTickLevel::Minor;
        REQUIRE(ticks[i].level == want);
    }
}

TEST_CASE("Ruler ticks start where the page starts, not at the edge of the ruler", "[ruler][view]")
{
    // The page's pixel 0 is 24 units in: the first tick is there, and none lies before it
    // unless the ruler shows pixels left of the page.
    const auto ticks = rulerTicks(24.0f, 1.0f, 300.0f);
    REQUIRE_FALSE(ticks.empty());
    REQUIRE(near(ticks.front().pos, 4.0f, 0.001f)); // pixel -20, 4 units in
    REQUIRE(ticks.front().value == -20);
    bool zero = false;
    for (const RulerTick& t : ticks)
        if (t.value == 0)
        {
            zero = true;
            REQUIRE(near(t.pos, 24.0f, 0.001f));
            REQUIRE(t.level == RulerTickLevel::Major);
        }
    REQUIRE(zero);
}

TEST_CASE("Ruler ticks of a scrolled page: negative origin, ticks stay in range and in order", "[ruler][view]")
{
    const float k = 4.0f;
    const auto ticks = rulerTicks(-1234.5f, k, 700.0f);
    REQUIRE_FALSE(ticks.empty());
    for (std::size_t i = 0; i < ticks.size(); ++i)
    {
        REQUIRE(ticks[i].pos >= 0.0f);
        REQUIRE(ticks[i].pos <= 700.0f);
        REQUIRE(near(ticks[i].pos, -1234.5f + static_cast<float>(ticks[i].value) * k, 0.01f));
        if (i > 0)
            REQUIRE(ticks[i].pos > ticks[i - 1].pos);
    }
}

TEST_CASE("Ruler ticks left of zero keep their levels (negative pixels)", "[ruler][view]")
{
    const auto ticks = rulerTicks(500.0f, 1.0f, 400.0f); // pixels -500 to -100
    REQUIRE_FALSE(ticks.empty());
    for (const RulerTick& t : ticks)
    {
        REQUIRE(t.value <= -100);
        if (t.value % 100 == 0)
            REQUIRE(t.level == RulerTickLevel::Major);
        else if (t.value % 50 == 0)
            REQUIRE(t.level == RulerTickLevel::Mid);
        else
            REQUIRE(t.level == RulerTickLevel::Minor);
    }
    REQUIRE(ticks.front().value == -500);
}

TEST_CASE("Ruler ticks when zoomed in: a tick on every pixel", "[ruler][view]")
{
    const auto ticks = rulerTicks(10.0f, 32.0f, 200.0f); // 3200%
    REQUIRE(rulerScale(32.0f).minor == 1);
    for (std::size_t i = 1; i < ticks.size(); ++i)
        REQUIRE(ticks[i].value - ticks[i - 1].value == 1);
    for (const RulerTick& t : ticks)
        REQUIRE((t.value % 2 == 0) == (t.level == RulerTickLevel::Major));
}

TEST_CASE("Ruler ticks never run away: bad input is empty, huge input is capped", "[ruler][view][robust]")
{
    const float nan = std::numeric_limits<float>::quiet_NaN();
    const float inf = std::numeric_limits<float>::infinity();
    REQUIRE(rulerTicks(0.0f, 0.0f, 100.0f).empty());
    REQUIRE(rulerTicks(0.0f, -2.0f, 100.0f).empty());
    REQUIRE(rulerTicks(0.0f, 1.0f, 0.0f).empty());
    REQUIRE(rulerTicks(0.0f, 1.0f, -5.0f).empty());
    REQUIRE(rulerTicks(nan, 1.0f, 100.0f).empty());
    REQUIRE(rulerTicks(0.0f, nan, 100.0f).empty());
    REQUIRE(rulerTicks(0.0f, 1.0f, inf).empty());
    REQUIRE(rulerTicks(inf, 1.0f, 100.0f).empty());
    REQUIRE(rulerTicks(1.0e30f, 1.0f, 100.0f).empty()); // the page is nowhere near
    REQUIRE(rulerTicks(-1.0e30f, 1.0f, 100.0f).empty());
    REQUIRE(static_cast<long>(rulerTicks(0.0f, 0.05f, 1.0e7f).size()) <= kMaxRulerTicks + 1);
}

// ---- Gridlines ----------------------------------------------------------------------------

TEST_CASE("The grid shows from 400% up, like Paint", "[grid][view]")
{
    REQUIRE_FALSE(gridVisible(1.0f));
    REQUIRE_FALSE(gridVisible(3.0f));
    REQUIRE_FALSE(gridVisible(3.9f));
    REQUIRE(gridVisible(4.0f));
    REQUIRE(gridVisible(4.0f * 0.9995f)); // 400% to within rounding
    REQUIRE(gridVisible(32.0f));
}

TEST_CASE("Grid span: the pixel boundaries that are on screen", "[grid][view]")
{
    // Page at 24, 8 units per pixel, a 100-unit view: boundaries 0 to 9 are inside it.
    GridSpan s = gridSpan(24.0f, 8.0f, 0.0f, 100.0f, 100);
    REQUIRE(s.first == 0);
    REQUIRE(s.last == 9); // 24 + 9 * 8 = 96
    // Scrolled: the page starts at -80, so boundary 10 is at 0 and 22 is at 96.
    s = gridSpan(-80.0f, 8.0f, 0.0f, 100.0f, 1000);
    REQUIRE(s.first == 10);
    REQUIRE(s.last == 22);
    // A page smaller than the view: the last boundary is the page's far edge.
    s = gridSpan(24.0f, 8.0f, 0.0f, 400.0f, 5);
    REQUIRE(s.first == 0);
    REQUIRE(s.last == 5);
}

TEST_CASE("Grid span: nothing when the page is out of view or the numbers are not sizes", "[grid][view][robust]")
{
    REQUIRE(gridSpan(200.0f, 8.0f, 0.0f, 100.0f, 50).empty());    // the page starts right of the view
    REQUIRE(gridSpan(-1000.0f, 1.0f, 0.0f, 100.0f, 10).empty()); // it ended left of the view
    REQUIRE(gridSpan(0.0f, 0.0f, 0.0f, 100.0f, 10).empty());
    REQUIRE(gridSpan(0.0f, -1.0f, 0.0f, 100.0f, 10).empty());
    REQUIRE(gridSpan(0.0f, 8.0f, 0.0f, 100.0f, 0).empty());
    REQUIRE(gridSpan(std::numeric_limits<float>::quiet_NaN(), 8.0f, 0.0f, 100.0f, 10).empty());
    // A huge scale must not overflow the integers it ends in.
    const GridSpan huge = gridSpan(0.0f, 1.0e30f, 0.0f, 100.0f, 10);
    REQUIRE(huge.first >= 0);
    REQUIRE(huge.last <= 10);
    const GridSpan tiny = gridSpan(0.0f, 1.0e-30f, 0.0f, 100.0f, 10);
    REQUIRE(tiny.first >= 0);
    REQUIRE(tiny.last <= 10);
}

// ---- The thumbnail ------------------------------------------------------------------------

TEST_CASE("Thumbnail layout: a small picture is not enlarged, a big one is shrunk to its box", "[navigator][view]")
{
    NavigatorLayout n = navigatorLayout(100.0f, 50.0f, 800.0f, 600.0f);
    REQUIRE(n.shown);
    REQUIRE(n.scale == 1.0f);
    REQUIRE(n.pw == 100.0f);
    REQUIRE(n.ph == 50.0f);

    n = navigatorLayout(1000.0f, 500.0f, 800.0f, 600.0f);
    REQUIRE(near(n.scale, 0.16f, 0.0001f));
    REQUIRE(near(n.pw, 160.0f));
    REQUIRE(near(n.ph, 80.0f));

    n = navigatorLayout(500.0f, 2000.0f, 800.0f, 600.0f); // tall: the height decides
    REQUIRE(near(n.scale, 0.06f, 0.0001f));
    REQUIRE(near(n.ph, 120.0f));
}

TEST_CASE("Thumbnail layout: bottom right corner, inside the visible canvas", "[navigator][view]")
{
    const NavigatorLayout n = navigatorLayout(1000.0f, 500.0f, 800.0f, 600.0f);
    REQUIRE(near(n.x + n.w, 800.0f - kNavigatorGap));
    REQUIRE(near(n.y + n.h, 600.0f - kNavigatorGap));
    REQUIRE(near(n.px, n.x + kNavigatorPad));
    REQUIRE(near(n.py, n.y + kNavigatorPad));
    REQUIRE(n.contains(n.px, n.py));
    REQUIRE(n.contains(n.x + n.w - 1, n.y + n.h - 1));
    REQUIRE_FALSE(n.contains(n.x - 1, n.y + 5));
    REQUIRE_FALSE(n.contains(n.x + n.w, n.y + 5)); // the far edge is outside
    REQUIRE_FALSE(n.contains(n.x + 5, n.y - 1));
}

TEST_CASE("Thumbnail layout: hidden when the canvas cannot hold it, and then it takes no press", "[navigator][view]")
{
    NavigatorLayout n = navigatorLayout(1000.0f, 500.0f, 150.0f, 600.0f); // too narrow
    REQUIRE_FALSE(n.shown);
    REQUIRE_FALSE(n.contains(n.x, n.y));
    n = navigatorLayout(1000.0f, 500.0f, 800.0f, 90.0f); // too short
    REQUIRE_FALSE(n.shown);
    n = navigatorLayout(0.0f, 100.0f, 800.0f, 600.0f);
    REQUIRE_FALSE(n.shown);
    n = navigatorLayout(100.0f, -3.0f, 800.0f, 600.0f);
    REQUIRE_FALSE(n.shown);
    n = navigatorLayout(100.0f, 100.0f, 0.0f, 0.0f);
    REQUIRE_FALSE(n.shown);
}

TEST_CASE("Thumbnail: a canvas position means a document point, held inside the picture", "[navigator][view]")
{
    const NavigatorLayout n = navigatorLayout(1000.0f, 500.0f, 800.0f, 600.0f);
    const Point mid = n.toDoc(n.px + n.pw / 2, n.py + n.ph / 2);
    REQUIRE(near(mid.x, 500.0f, 0.01f));
    REQUIRE(near(mid.y, 250.0f, 0.01f));
    const Point corner = n.toDoc(n.px, n.py);
    REQUIRE(near(corner.x, 0.0f));
    REQUIRE(near(corner.y, 0.0f));
    // Outside the panel, in a drag: the nearest edge.
    const Point far = n.toDoc(n.x + 5000, n.y - 5000);
    REQUIRE(near(far.x, 1000.0f));
    REQUIRE(near(far.y, 0.0f));
    const Point off = navigatorLayout(0, 0, 10, 10).toDoc(5, 5);
    REQUIRE(off.x == 0.0f);
    REQUIRE(off.y == 0.0f);
}

TEST_CASE("Thumbnail: a box of the page as a box on the panel", "[navigator][view]")
{
    const NavigatorLayout n = navigatorLayout(1000.0f, 500.0f, 800.0f, 600.0f);
    const DocBox b = n.toCanvas(DocBox{0.0f, 0.0f, 1000.0f, 500.0f});
    REQUIRE(near(b.x0, n.px));
    REQUIRE(near(b.y0, n.py));
    REQUIRE(near(b.x1, n.px + n.pw));
    REQUIRE(near(b.y1, n.py + n.ph));
}

// ---- The viewport and the thumbnail --------------------------------------------------------

TEST_CASE("Visible box: the whole page when it fits, a part of it when zoomed in", "[navigator][viewport][view]")
{
    Viewport fits(100, 100);
    fits.setViewSize(800, 600);
    const DocBox all = fits.visibleDocBox();
    REQUIRE(near(all.x0, 0.0f));
    REQUIRE(near(all.y0, 0.0f));
    REQUIRE(near(all.x1, 100.0f));
    REQUIRE(near(all.y1, 100.0f));

    Viewport big(2000, 1000);
    big.setViewSize(600, 500);
    big.zoomAboutCenter(1.0f);
    const DocBox part = big.visibleDocBox();
    REQUIRE_FALSE(part.empty());
    REQUIRE(part.x1 - part.x0 < 2000.0f);
    REQUIRE(part.y1 - part.y0 < 1000.0f);
    REQUIRE(part.x0 >= 0.0f);
    REQUIRE(part.x1 <= 2000.0f);
}

TEST_CASE("Visible box is empty before the view has a size", "[navigator][viewport][view]")
{
    Viewport vp(100, 100);
    REQUIRE(vp.visibleDocBox().empty());
}

TEST_CASE("centerOn puts a document point in the middle of the view", "[navigator][viewport][view]")
{
    Viewport vp(2000, 1000);
    vp.setViewSize(600, 500);
    vp.zoomAboutCenter(1.0f);
    vp.centerOn(Point{1000.0f, 500.0f});
    const DocBox b = vp.visibleDocBox();
    REQUIRE(near((b.x0 + b.x1) / 2, 1000.0f, 0.5f));
    REQUIRE(near((b.y0 + b.y1) / 2, 500.0f, 0.5f));
}

TEST_CASE("centerOn at an edge stops at the scroll range; a page that fits stays put", "[navigator][viewport][view]")
{
    Viewport vp(2000, 1000);
    vp.setViewSize(600, 500);
    vp.zoomAboutCenter(1.0f);
    vp.centerOn(Point{0.0f, 0.0f});
    REQUIRE(vp.scrollX() == 0.0f);
    REQUIRE(vp.scrollY() == 0.0f);
    vp.centerOn(Point{2000.0f, 1000.0f});
    const ViewGeometry g = vp.geometry();
    REQUIRE(near(vp.scrollX(), g.maxX));
    REQUIRE(near(vp.scrollY(), g.maxY));

    Viewport small(100, 100);
    small.setViewSize(800, 600);
    const unsigned rev = small.revision();
    small.centerOn(Point{10.0f, 90.0f});
    REQUIRE(small.scrollX() == 0.0f);
    REQUIRE(small.scrollY() == 0.0f);
    REQUIRE(small.revision() == rev); // nothing moved, nothing to repaint
}

TEST_CASE("Thumbnail press: takes only its own panel, centers, and the drag follows", "[navigator][viewport][view]")
{
    Viewport vp(2000, 1000);
    vp.setViewSize(600, 500);
    vp.zoomAboutCenter(1.0f);
    const NavigatorLayout n = vp.navigator();
    REQUIRE(n.shown);

    REQUIRE_FALSE(vp.pressNavigator(10.0f, 10.0f)); // the picture is not the panel
    REQUIRE(vp.drag() == ViewDrag::None);

    REQUIRE(vp.pressNavigator(n.px + n.pw / 2, n.py + n.ph / 2));
    REQUIRE(vp.drag() == ViewDrag::Navigator);
    DocBox b = vp.visibleDocBox();
    REQUIRE(near((b.x0 + b.x1) / 2, 1000.0f, 1.0f));
    REQUIRE(near((b.y0 + b.y1) / 2, 500.0f, 1.0f));

    vp.dragTo(n.px - 100.0f, n.py - 100.0f); // past the top left: the page's top left
    REQUIRE(vp.scrollX() == 0.0f);
    REQUIRE(vp.scrollY() == 0.0f);
    vp.dragTo(n.px + n.pw + 100.0f, n.py + n.ph + 100.0f);
    const ViewGeometry g = vp.geometry();
    REQUIRE(near(vp.scrollX(), g.maxX));
    REQUIRE(near(vp.scrollY(), g.maxY));
    vp.endDrag();
    REQUIRE(vp.drag() == ViewDrag::None);
}

TEST_CASE("Thumbnail press does nothing when the panel is not shown", "[navigator][viewport][view]")
{
    Viewport vp(2000, 1000);
    vp.setViewSize(150, 100);
    vp.zoomAboutCenter(1.0f);
    REQUIRE_FALSE(vp.navigator().shown);
    REQUIRE_FALSE(vp.pressNavigator(100.0f, 50.0f));
    REQUIRE(vp.drag() == ViewDrag::None);
}

TEST_CASE("Thumbnail drag ends when the window shrinks under it", "[navigator][viewport][view]")
{
    Viewport vp(2000, 1000);
    vp.setViewSize(600, 500);
    vp.zoomAboutCenter(1.0f);
    const NavigatorLayout n = vp.navigator();
    REQUIRE(vp.pressNavigator(n.px + 5.0f, n.py + 5.0f));
    vp.setViewSize(150, 100);
    const float sx = vp.scrollX(), sy = vp.scrollY();
    vp.dragTo(20.0f, 20.0f);
    REQUIRE(vp.drag() == ViewDrag::None);
    REQUIRE(vp.scrollX() == sx);
    REQUIRE(vp.scrollY() == sy);
}

TEST_CASE("A scrollbar press still wins over a view with the thumbnail off", "[navigator][viewport][view]")
{
    // The thumbnail is only asked when it is switched on (CanvasViewInput); the viewport's own
    // scrollbar press is unchanged and does not start a Navigator drag.
    Viewport vp(2000, 1000);
    vp.setViewSize(600, 500);
    vp.zoomAboutCenter(1.0f);
    const ViewGeometry g = vp.geometry();
    REQUIRE(vp.pressScrollbar(vp.viewW() - kScrollbarSize / 2, g.availH - 2));
    REQUIRE(vp.drag() != ViewDrag::Navigator);
}

// ---- The switches -------------------------------------------------------------------------

TEST_CASE("View options start like Paint: only the status bar shows", "[viewoptions][view]")
{
    const ViewOptions o;
    REQUIRE_FALSE(o.rulers());
    REQUIRE_FALSE(o.gridlines());
    REQUIRE(o.statusBar());
    REQUIRE_FALSE(o.thumbnail());
    REQUIRE(o.revision() == 0);
}

TEST_CASE("View options: set and toggle each one, by name and by enum", "[viewoptions][view]")
{
    ViewOptions o;
    for (ViewOption which : {ViewOption::Rulers, ViewOption::Gridlines, ViewOption::StatusBar, ViewOption::Thumbnail})
    {
        const bool before = o.get(which);
        o.toggle(which);
        REQUIRE(o.get(which) == !before);
        o.set(which, before);
        REQUIRE(o.get(which) == before);
    }
    o.set(ViewOption::Rulers, true);
    REQUIRE(o.rulers());
    REQUIRE(o.get(ViewOption::Rulers));
    o.set(ViewOption::StatusBar, false);
    REQUIRE_FALSE(o.statusBar());
    // One does not move another.
    REQUIRE_FALSE(o.gridlines());
    REQUIRE_FALSE(o.thumbnail());
}

TEST_CASE("View options: the revision moves only when a value really changes", "[viewoptions][view]")
{
    ViewOptions o;
    const unsigned r0 = o.revision();
    o.set(ViewOption::Gridlines, false); // already off
    o.set(ViewOption::StatusBar, true);  // already on
    REQUIRE(o.revision() == r0);
    o.set(ViewOption::Gridlines, true);
    REQUIRE(o.revision() == r0 + 1);
    o.toggle(ViewOption::Gridlines);
    REQUIRE(o.revision() == r0 + 2);
    REQUIRE_FALSE(o.gridlines());
}

TEST_CASE("View options belong to the view, not the document: New keeps them", "[viewoptions][view][app]")
{
    AppState s;
    s.viewOptions.set(ViewOption::Rulers, true);
    s.viewOptions.set(ViewOption::Gridlines, true);
    s.newDocument(64, 48);
    REQUIRE(s.viewOptions.rulers());
    REQUIRE(s.viewOptions.gridlines());
    REQUIRE(s.viewOptions.statusBar());
    REQUIRE_FALSE(s.dirty()); // a view switch is not an edit
}
