// What the wheel does (core/viewport/wheel_mapping.hpp) and Viewport::scrollBy.

TEST_CASE("The wheel scrolls by default, like Paint", "[wheel]")
{
    REQUIRE(wheelAction(false, false, false) == WheelAction::ScrollY);
    REQUIRE(wheelAction(false, true, false) == WheelAction::ScrollX);
    REQUIRE(wheelAction(true, false, false) == WheelAction::Zoom);
}

TEST_CASE("With 'wheel zooms' the wheel zooms and Ctrl scrolls", "[wheel]")
{
    REQUIRE(wheelAction(false, false, true) == WheelAction::Zoom);
    REQUIRE(wheelAction(false, true, true) == WheelAction::Zoom);
    REQUIRE(wheelAction(true, false, true) == WheelAction::ScrollY);
    REQUIRE(wheelAction(true, true, true) == WheelAction::ScrollX);
}

TEST_CASE("Ctrl+Shift+wheel zooms in Paint's mode too", "[wheel]")
{
    REQUIRE(wheelAction(true, true, false) == WheelAction::Zoom);
}

namespace
{
// A view much smaller than the zoomed page, so both axes scroll.
Viewport scrollableView()
{
    Viewport vp(kPageW, kPageH);
    vp.setViewSize(300, 300);
    vp.zoomAboutCenter(4.0f);
    return vp;
}
} // namespace

TEST_CASE("Viewport::scrollBy moves the view and bumps the revision", "[wheel][viewport]")
{
    Viewport vp = scrollableView();
    REQUIRE(vp.geometry().maxY > 200.0f); // the test needs room to scroll
    const float y0 = vp.scrollY(), x0 = vp.scrollX();
    const unsigned rev = vp.revision();
    vp.scrollBy(0.0f, 40.0f);
    REQUIRE(near(vp.scrollY(), y0 + 40.0f));
    REQUIRE(vp.scrollX() == x0);
    REQUIRE(vp.revision() != rev);
    vp.scrollBy(25.0f, 0.0f);
    REQUIRE(near(vp.scrollX(), x0 + 25.0f));
}

TEST_CASE("Viewport::scrollBy is clamped at both ends", "[wheel][viewport]")
{
    Viewport vp = scrollableView();
    vp.scrollBy(0.0f, 1.0e6f);
    REQUIRE(near(vp.scrollY(), vp.geometry().maxY));
    vp.scrollBy(1.0e6f, 0.0f);
    REQUIRE(near(vp.scrollX(), vp.geometry().maxX));
    vp.scrollBy(-1.0e6f, -1.0e6f);
    REQUIRE(vp.scrollX() == 0.0f);
    REQUIRE(vp.scrollY() == 0.0f);
}

TEST_CASE("Viewport::scrollBy at an end changes nothing and repaints nothing", "[wheel][viewport]")
{
    Viewport vp = scrollableView();
    vp.scrollBy(-1.0e6f, -1.0e6f); // to the top left
    const unsigned rev = vp.revision();
    vp.scrollBy(0.0f, -30.0f);
    vp.scrollBy(0.0f, 0.0f);
    REQUIRE(vp.revision() == rev);
}

TEST_CASE("Viewport::scrollBy does not move a page that fits", "[wheel][viewport]")
{
    Viewport vp(kPageW, kPageH);
    vp.setViewSize(5000, 5000);
    vp.scrollBy(100.0f, 100.0f);
    REQUIRE(vp.scrollX() == 0.0f);
    REQUIRE(vp.scrollY() == 0.0f);
}
