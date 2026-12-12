// Brush: core/brush/brush.hpp (width, opacity, key stepping, slider maths) and
// how the tools use the opacity.

TEST_CASE("Brush starts opaque with the default width", "[brush]")
{
    const Brush b;
    REQUIRE(b.opacity == 1.0f);
    REQUIRE(b.width == 4.0f);
    REQUIRE(b.strokeColor(Rgba8{20, 20, 20, 255}) == Rgba8{20, 20, 20, 255});
}

TEST_CASE("Brush setWidth clamps to 1..100", "[brush]")
{
    Brush b;
    b.setWidth(0.0f);
    REQUIRE(b.width == kMinBrushWidth);
    b.setWidth(-5.0f);
    REQUIRE(b.width == kMinBrushWidth);
    b.setWidth(250.0f);
    REQUIRE(b.width == kMaxBrushWidth);
    b.setWidth(37.0f);
    REQUIRE(b.width == 37.0f);
}

TEST_CASE("Brush setOpacity clamps to 5%..100%", "[brush]")
{
    Brush b;
    b.setOpacity(0.0f);
    REQUIRE(b.opacity == kMinOpacity);
    b.setOpacity(-1.0f);
    REQUIRE(b.opacity == kMinOpacity);
    b.setOpacity(3.0f);
    REQUIRE(b.opacity == 1.0f);
    b.setOpacity(0.5f);
    REQUIRE(b.opacity == 0.5f);
}

TEST_CASE("Brush strokeColor puts the opacity in the alpha and keeps the color", "[brush]")
{
    Brush b;
    const Rgba8 picked{10, 20, 30, 255};
    b.opacity = 0.5f;
    REQUIRE(b.strokeColor(picked) == Rgba8{10, 20, 30, 128}); // 127.5 rounds up
    b.opacity = 1.0f;
    REQUIRE(b.strokeColor(picked).a == 255);
    b.opacity = kMinOpacity;
    REQUIRE(b.strokeColor(picked).a == 13); // 12.75
    REQUIRE(picked.a == 255);               // the picked color itself is untouched
}

TEST_CASE("Brush stepWidth going up: 1 below 10, 5 to 50, 10 above", "[brush]")
{
    Brush b;
    b.setWidth(1.0f);
    const float expected[] = {2, 3, 4, 5, 6, 7, 8, 9, 10, 15, 20, 25, 30, 35, 40, 45, 50, 60, 70, 80, 90, 100};
    for (float e : expected)
    {
        b.stepWidth(+1);
        REQUIRE(b.width == e);
    }
}

TEST_CASE("Brush stepWidth going down retraces the same stops", "[brush]")
{
    Brush b;
    b.setWidth(100.0f);
    const float expected[] = {90, 80, 70, 60, 50, 45, 40, 35, 30, 25, 20, 15, 10, 9, 8, 7, 6, 5, 4, 3, 2, 1};
    for (float e : expected)
    {
        b.stepWidth(-1);
        REQUIRE(b.width == e);
    }
}

TEST_CASE("Brush stepWidth holds at both ends", "[brush]")
{
    Brush b;
    b.setWidth(kMaxBrushWidth);
    b.stepWidth(+1);
    REQUIRE(b.width == kMaxBrushWidth);
    b.setWidth(kMinBrushWidth);
    b.stepWidth(-1);
    REQUIRE(b.width == kMinBrushWidth);
}

TEST_CASE("Brush stepWidth from a width between stops lands on the next stop", "[brush]")
{
    Brush b;
    b.setWidth(12.0f);
    b.stepWidth(+1);
    REQUIRE(b.width == 15.0f);
    b.setWidth(12.0f);
    b.stepWidth(-1);
    REQUIRE(b.width == 10.0f);
    b.setWidth(53.0f);
    b.stepWidth(+1);
    REQUIRE(b.width == 60.0f);
    b.setWidth(53.0f);
    b.stepWidth(-1);
    REQUIRE(b.width == 50.0f);
    b.setWidth(7.5f);
    b.stepWidth(+1);
    REQUIRE(b.width == 8.0f);
}

TEST_CASE("Brush stepWidth with direction 0 changes nothing", "[brush]")
{
    Brush b;
    b.setWidth(33.0f);
    b.stepWidth(0);
    REQUIRE(b.width == 33.0f);
}

TEST_CASE("The size slider covers 1..100 and favors small sizes", "[brush]")
{
    REQUIRE(sliderToWidth(0.0f) == 1.0f);
    REQUIRE(sliderToWidth(1.0f) == 100.0f);
    REQUIRE(sliderToWidth(-1.0f) == 1.0f); // positions outside 0..1 are clamped
    REQUIRE(sliderToWidth(2.0f) == 100.0f);
    REQUIRE(sliderToWidth(0.5f) < 50.0f); // the middle of the bar is a small size
    float prev = 0;
    for (int i = 0; i <= 100; ++i)
    {
        const float w = sliderToWidth(static_cast<float>(i) / 100.0f);
        REQUIRE(w >= prev); // never goes backward
        prev = w;
    }
}

TEST_CASE("The size slider round-trips every whole width", "[brush]")
{
    for (int w = 1; w <= 100; ++w)
        REQUIRE(sliderToWidth(widthToSlider(static_cast<float>(w))) == static_cast<float>(w));
    REQUIRE(widthToSlider(0.0f) == 0.0f); // out-of-range widths are clamped
    REQUIRE(near(widthToSlider(500.0f), 1.0f));
}

TEST_CASE("The opacity slider covers 5%..100% in whole percent", "[brush]")
{
    REQUIRE(sliderToOpacity(0.0f) == kMinOpacity);
    REQUIRE(sliderToOpacity(1.0f) == 1.0f);
    REQUIRE(sliderToOpacity(-3.0f) == kMinOpacity);
    REQUIRE(sliderToOpacity(9.0f) == 1.0f);
    REQUIRE(near(sliderToOpacity(0.6f), 0.62f, 0.0001f)); // 5% + 60% of 95%, a whole percent
}

TEST_CASE("The opacity slider round-trips every whole percent from 5 to 100", "[brush]")
{
    for (int p = 5; p <= 100; ++p)
    {
        const float o = sliderToOpacity(opacityToSlider(static_cast<float>(p) / 100.0f));
        REQUIRE(static_cast<int>(o * 100.0f + 0.5f) == p);
    }
    REQUIRE(opacityToSlider(0.0f) == 0.0f); // clamped
    REQUIRE(opacityToSlider(2.0f) == 1.0f);
}

TEST_CASE("PenTool paints with the brush opacity", "[brush][tools]")
{
    Artwork art(100, 100);
    Brush brush;
    brush.setOpacity(0.5f);
    ToolContext ctx{art, brush, 1.0f, false, Rgba8{200, 10, 10, 255}};
    PenTool pen;
    const PointerInfo info;
    pen.pointerDown(ctx, Point{20.5f, 50.5f}, info);
    pen.pointerMove(ctx, Point{80.5f, 50.5f}, info);
    pen.pointerUp(ctx, Point{80.5f, 50.5f}, info);
    REQUIRE(art.bitmap().at(50, 50) == raster::over(kPageColor, Rgba8{200, 10, 10, 128}));
}

TEST_CASE("Opacity is read at press time, like the color and width", "[brush][tools]")
{
    Artwork art(100, 100);
    Brush brush;
    brush.setOpacity(0.8f);
    ToolContext ctx{art, brush, 1.0f};
    PenTool pen;
    const PointerInfo info;
    pen.pointerDown(ctx, Point{20.5f, 50.5f}, info);
    brush.setOpacity(0.1f);
    pen.pointerMove(ctx, Point{80.5f, 50.5f}, info);
    pen.pointerUp(ctx, Point{80.5f, 50.5f}, info);
    REQUIRE(art.bitmap().at(50, 50) == raster::over(kPageColor, Rgba8{20, 20, 20, 204})); // 0.8 * 255
}

TEST_CASE("Shape tools use the brush opacity", "[brush][shapes]")
{
    Artwork art(100, 100);
    Brush brush;
    brush.setOpacity(0.25f);
    ToolContext ctx{art, brush, 1.0f, false, Rgba8{0, 0, 0, 255}};
    RectTool rect;
    const PointerInfo info;
    rect.pointerDown(ctx, Point{10.5f, 10.5f}, info);
    rect.pointerMove(ctx, Point{60.5f, 60.5f}, info);
    REQUIRE(art.bitmap().at(30, 10) == raster::over(kPageColor, Rgba8{0, 0, 0, 64})); // while dragging: 63.75
    rect.pointerUp(ctx, Point{60.5f, 60.5f}, info);
    REQUIRE(art.bitmap().at(30, 10) == raster::over(kPageColor, Rgba8{0, 0, 0, 64}));
}

TEST_CASE("EraserTool ignores the opacity and stays fully opaque", "[brush][tools]")
{
    Artwork art(100, 100);
    art.setBitmap(Bitmap(100, 100, Rgba8{0, 0, 0, 255}));
    Brush brush;
    brush.setOpacity(0.2f);
    brush.width = 5.0f;
    ToolContext ctx{art, brush, 1.0f};
    EraserTool eraser;
    const PointerInfo info;
    eraser.pointerDown(ctx, Point{50.5f, 50.5f}, info);
    eraser.pointerUp(ctx, Point{50.5f, 50.5f}, info);
    REQUIRE(art.bitmap().at(50, 50) == kPageColor);
}

TEST_CASE("Recent colors record the picked color, not the translucent stroke color", "[brush][app]")
{
    AppState state;
    state.colors.color1 = Rgba8{1, 2, 3, 255};
    state.brush.setOpacity(0.3f);
    state.recentColors.use(state.colors.color1); // what the canvas does at press time
    REQUIRE(state.recentColors.colors()[0] == Rgba8{1, 2, 3, 255});
}

TEST_CASE("Brush defaults and presets", "[brush]")
{
    Brush b;
    REQUIRE(b.width == 4.0f);
    REQUIRE(kPaintPalette.size() == 20);
    float last = 0.0f;
    for (const float w : kSizePresets) // Paint's four sizes, thinnest first, all within the brush's range
    {
        REQUIRE(w > last);
        REQUIRE(w >= kMinBrushWidth);
        REQUIRE(w <= kMaxBrushWidth);
        last = w;
    }
}
