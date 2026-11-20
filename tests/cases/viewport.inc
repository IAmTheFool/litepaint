// Viewport: fit, zoom anchoring, scroll clamping, panning, scrollbars, dpr.

TEST_CASE("Viewport fit shrinks the page to the view", "[viewport]")
{
    Viewport vp(kPageW, kPageH);
    vp.setViewSize(1000, 700); // the first layout runs the pending fit
    // The height is the tighter axis: (700 - 2 * margin) / page height.
    REQUIRE(near(vp.zoom(), (700 - 2 * kViewMargin) / kPageH, 0.001f));
    const ViewGeometry g = vp.geometry();
    REQUIRE_FALSE(g.hbar);
    REQUIRE_FALSE(g.vbar);
}

TEST_CASE("Viewport fit never enlarges past 100%", "[viewport]")
{
    Viewport vp(kPageW, kPageH);
    vp.setViewSize(5000, 5000);
    REQUIRE(vp.zoom() == 1.0f);
}

TEST_CASE("Viewport centers the page on an axis that fits", "[viewport]")
{
    Viewport vp(kPageW, kPageH);
    vp.setViewSize(5000, 5000);
    const ViewGeometry g = vp.geometry();
    REQUIRE(near(g.offX, (5000 - (kPageW + 2 * kViewMargin)) / 2));
    REQUIRE(g.maxX == 0.0f);
    // The page's top-left corner maps to document (0, 0).
    const Point p = vp.toDoc(g.offX + kViewMargin, g.offY + kViewMargin);
    REQUIRE(near(p.x, 0.0f));
    REQUIRE(near(p.y, 0.0f));
}

TEST_CASE("Viewport zoomAbout keeps the anchored document point fixed", "[viewport]")
{
    Viewport vp(kPageW, kPageH);
    vp.setViewSize(500, 400);
    vp.zoomAboutCenter(1.0f);

    const float ax = 100, ay = 80;
    const Point before = vp.toDoc(ax, ay);
    vp.zoomAbout(2.0f, ax, ay);
    const Point after = vp.toDoc(ax, ay);
    REQUIRE(near(vp.zoom(), 2.0f));
    REQUIRE(near(before.x, after.x));
    REQUIRE(near(before.y, after.y));

    vp.zoomAbout(0.7f, 300, 200); // zooming out about another point
    const Point p2 = vp.toDoc(300, 200);
    vp.zoomAbout(0.9f, 300, 200);
    REQUIRE(near(vp.toDoc(300, 200).x, p2.x, 0.05f));
    REQUIRE(near(vp.toDoc(300, 200).y, p2.y, 0.05f));
}

TEST_CASE("Viewport zoom is clamped", "[viewport]")
{
    Viewport vp(kPageW, kPageH);
    vp.setViewSize(500, 400);
    vp.zoomAboutCenter(1000.0f);
    REQUIRE(vp.zoom() == kMaxZoom);
    vp.zoomAboutCenter(0.00001f);
    REQUIRE(vp.zoom() == kMinZoom);
}

TEST_CASE("Viewport wheel: notch steps, +dy zooms out", "[viewport]")
{
    Viewport vp(kPageW, kPageH);
    vp.setViewSize(500, 400);
    vp.zoomAboutCenter(1.0f);
    vp.zoomWithWheel(-1.0f, false, 100, 100);
    REQUIRE(near(vp.zoom(), kWheelZoomStep, 0.001f));
    vp.zoomWithWheel(+1.0f, false, 100, 100);
    REQUIRE(near(vp.zoom(), 1.0f, 0.001f));
    const unsigned r = vp.revision();
    vp.zoomWithWheel(0.0f, false, 100, 100); // no delta: nothing happens
    REQUIRE(vp.revision() == r);
}

TEST_CASE("Viewport pan moves the scroll against the pointer and stays clamped", "[viewport]")
{
    Viewport vp(kPageW, kPageH);
    vp.setViewSize(500, 400);
    vp.zoomAboutCenter(4.0f);
    const ViewGeometry g = vp.geometry();
    REQUIRE(g.hbar);
    REQUIRE(g.vbar);

    // A pan is relative to where the press happened.
    const float sx = vp.scrollX(), sy = vp.scrollY();
    vp.beginPan(200, 200);
    vp.dragTo(170, 180); // pointer moved left/up: the content follows, scroll grows
    REQUIRE(near(vp.scrollX(), std::min(g.maxX, sx + 30.0f)));
    REQUIRE(near(vp.scrollY(), std::min(g.maxY, sy + 20.0f)));
    vp.dragTo(100000, 100000); // far right/down: scroll bottoms out at 0
    REQUIRE(vp.scrollX() == 0.0f);
    REQUIRE(vp.scrollY() == 0.0f);
    vp.dragTo(-100000, -100000); // far left/up: scroll tops out at the maximum
    REQUIRE(near(vp.scrollX(), g.maxX));
    REQUIRE(near(vp.scrollY(), g.maxY));
    vp.endDrag();
    REQUIRE(vp.drag() == ViewDrag::None);

    vp.zoomAboutCenter(0.5f); // shrinking must keep the scroll in range
    const ViewGeometry g2 = vp.geometry();
    REQUIRE(vp.scrollX() <= g2.maxX);
    REQUIRE(vp.scrollY() <= g2.maxY);
}

TEST_CASE("Viewport scrollbar: track click pages, thumb click starts a drag", "[viewport]")
{
    Viewport vp(kPageW, kPageH);
    vp.setViewSize(500, 400);
    vp.zoomAboutCenter(4.0f);
    vp.beginPan(0, 0);
    vp.dragTo(100000, 100000); // scroll to 0, 0
    vp.endDrag();

    const ViewGeometry g = vp.geometry();
    const float barX = vp.viewW() - kScrollbarSize / 2;

    // Not on a scrollbar: the press is not consumed.
    REQUIRE_FALSE(vp.pressScrollbar(100, 100));

    // Below the thumb: one page down.
    REQUIRE(vp.pressScrollbar(barX, g.availH - 2));
    REQUIRE(vp.drag() == ViewDrag::None);
    REQUIRE(near(vp.scrollY(), g.availH));

    // On the thumb: a drag starts, and moving down scrolls further.
    vp.beginPan(0, 0);
    vp.dragTo(100000, 100000);
    vp.endDrag();
    REQUIRE(vp.pressScrollbar(barX, 5));
    REQUIRE(vp.drag() == ViewDrag::VThumb);
    vp.dragTo(barX, 5 + 50);
    REQUIRE(vp.scrollY() > 0.0f);
    vp.endDrag();
}

TEST_CASE("Viewport thumb is at least the minimum length", "[viewport]")
{
    Viewport vp(kPageW, kPageH);
    vp.setViewSize(500, 400);
    vp.zoomAboutCenter(kMaxZoom); // enormous content, tiny thumb
    const ViewGeometry g = vp.geometry();
    REQUIRE(vp.verticalThumb(g).len >= kMinThumbLen);
    REQUIRE(vp.horizontalThumb(g).len >= kMinThumbLen);
}

TEST_CASE("Viewport dpr: pending fit runs once the scale is known", "[viewport]")
{
    Viewport vp(kPageW, kPageH);
    vp.setDpr(2.0f);           // the canvas has painted, but no layout yet
    vp.setViewSize(1000, 700); // runs the pending fit at dpr 2
    // Zoom is in device pixels, so on a 2x display the 1000x700 view is 2000x1400.
    REQUIRE(vp.zoom() == 1.0f);
    REQUIRE(near(vp.pxScale(), 0.5f));
}

TEST_CASE("Viewport dpr change keeps the scrolled point", "[viewport]")
{
    Viewport vp(kPageW, kPageH);
    vp.setViewSize(500, 400);
    vp.setDpr(1.0f);
    vp.zoomAboutCenter(4.0f);
    vp.beginPan(0, 0);
    vp.dragTo(-200, -100);
    vp.endDrag();
    const float sx = vp.scrollX();
    vp.setDpr(2.0f); // content is half as many logical units wide
    REQUIRE(near(vp.scrollX(), sx / 2, 0.5f));
}

TEST_CASE("Viewport revision changes on every state change", "[viewport]")
{
    Viewport vp(kPageW, kPageH);
    unsigned r = vp.revision();
    vp.setViewSize(500, 400);
    REQUIRE(vp.revision() != r);
    r = vp.revision();
    vp.zoomAboutCenter(2.0f);
    REQUIRE(vp.revision() != r);
    r = vp.revision();
    vp.setViewSize(500, 400); // same size, no fit pending: nothing changed
    REQUIRE(vp.revision() == r);
}
