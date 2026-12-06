// Color model: core/color/hsv.hpp, color_picker.hpp, recent_colors.hpp, and the
// popup state in state/app_state.hpp.

TEST_CASE("toHsv gives the primary and secondary hues", "[color]")
{
    struct Case { Rgba8 c; float h; };
    const Case cases[] = {{{255, 0, 0, 255}, 0},   {{255, 255, 0, 255}, 60}, {{0, 255, 0, 255}, 120},
                          {{0, 255, 255, 255}, 180}, {{0, 0, 255, 255}, 240}, {{255, 0, 255, 255}, 300}};
    for (const Case& k : cases)
    {
        const Hsv hsv = toHsv(k.c);
        REQUIRE(near(hsv.h, k.h));
        REQUIRE(near(hsv.s, 1.0f));
        REQUIRE(near(hsv.v, 1.0f));
    }
    REQUIRE(near(toHsv(Rgba8{255, 128, 0, 255}).h, 30.1f, 0.2f));
}

TEST_CASE("toHsv: grays and black have no saturation and hue 0", "[color]")
{
    Hsv w = toHsv(Rgba8{255, 255, 255, 255});
    REQUIRE(w.s == 0.0f);
    REQUIRE(w.h == 0.0f);
    REQUIRE(near(w.v, 1.0f));
    Hsv k = toHsv(Rgba8{0, 0, 0, 255});
    REQUIRE(k.s == 0.0f);
    REQUIRE(k.v == 0.0f);
    Hsv g = toHsv(Rgba8{128, 128, 128, 255});
    REQUIRE(g.s == 0.0f);
    REQUIRE(near(g.v, 128 / 255.0f));
}

TEST_CASE("toRgba converts known colors and wraps the hue", "[color]")
{
    REQUIRE(toRgba(Hsv{0, 1, 1}) == Rgba8{255, 0, 0, 255});
    REQUIRE(toRgba(Hsv{120, 1, 1}) == Rgba8{0, 255, 0, 255});
    REQUIRE(toRgba(Hsv{240, 1, 1}) == Rgba8{0, 0, 255, 255});
    REQUIRE(toRgba(Hsv{60, 1, 1}) == Rgba8{255, 255, 0, 255});
    REQUIRE(toRgba(Hsv{30, 1, 1}) == Rgba8{255, 128, 0, 255});
    REQUIRE(toRgba(Hsv{0, 0, 0.5f}) == Rgba8{128, 128, 128, 255});
    REQUIRE(toRgba(Hsv{360, 1, 1}) == Rgba8{255, 0, 0, 255});   // 360 is red again
    REQUIRE(toRgba(Hsv{-60, 1, 1}) == Rgba8{255, 0, 255, 255}); // -60 is 300
    REQUIRE(toRgba(Hsv{720 + 120, 1, 1}) == Rgba8{0, 255, 0, 255});
    REQUIRE(toRgba(Hsv{0, 5, 7}) == Rgba8{255, 0, 0, 255}); // s and v are clamped
    REQUIRE(toRgba(Hsv{0, 1, 1}, 77).a == 77);
}

TEST_CASE("RGB to HSV and back is exact for every gray and a sweep of colors", "[color]")
{
    for (int g = 0; g < 256; ++g)
    {
        const Rgba8 c{static_cast<uint8_t>(g), static_cast<uint8_t>(g), static_cast<uint8_t>(g), 255};
        REQUIRE(toRgba(toHsv(c)) == c);
    }
    int bad = 0;
    for (int r = 0; r < 256; r += 5)
        for (int g = 0; g < 256; g += 5)
            for (int b = 0; b < 256; b += 5)
            {
                const Rgba8 c{static_cast<uint8_t>(r), static_cast<uint8_t>(g), static_cast<uint8_t>(b), 255};
                if (!(toRgba(toHsv(c)) == c))
                    ++bad;
            }
    REQUIRE(bad == 0);
    const int edge[] = {0, 1, 2, 127, 128, 253, 254, 255};
    for (int r : edge)
        for (int g : edge)
            for (int b : edge)
            {
                const Rgba8 c{static_cast<uint8_t>(r), static_cast<uint8_t>(g), static_cast<uint8_t>(b), 255};
                REQUIRE(toRgba(toHsv(c)) == c);
            }
}

TEST_CASE("toHex writes #RRGGBB in upper case and ignores alpha", "[color]")
{
    REQUIRE(toHex(Rgba8{255, 0, 128, 255}) == "#FF0080");
    REQUIRE(toHex(Rgba8{0, 0, 0, 255}) == "#000000");
    REQUIRE(toHex(Rgba8{1, 171, 254, 10}) == "#01ABFE");
}

TEST_CASE("parseHex reads 6 and 3 digit forms, with or without #", "[color]")
{
    REQUIRE(parseHex("#FF0080") == Rgba8{255, 0, 128, 255});
    REQUIRE(parseHex("ff0080") == Rgba8{255, 0, 128, 255});
    REQUIRE(parseHex("#f08") == Rgba8{255, 0, 136, 255});
    REQUIRE(parseHex("F08") == Rgba8{255, 0, 136, 255});
    REQUIRE(parseHex("  #123456 ") == Rgba8{0x12, 0x34, 0x56, 255});
    REQUIRE(parseHex("#aBcDeF") == Rgba8{0xAB, 0xCD, 0xEF, 255});
}

TEST_CASE("parseHex rejects anything else", "[color]")
{
    for (const char* bad : {"", "#", "#12345", "#1234567", "#GG0000", "##123456", "12 3456", "#12", "0x123456",
                            "#ff00ff00"})
        REQUIRE_FALSE(parseHex(bad).has_value());
}

TEST_CASE("toHex and parseHex round-trip", "[color]")
{
    for (int r = 0; r < 256; r += 51)
        for (int g = 0; g < 256; g += 17)
            for (int b = 0; b < 256; b += 85)
            {
                const Rgba8 c{static_cast<uint8_t>(r), static_cast<uint8_t>(g), static_cast<uint8_t>(b), 255};
                REQUIRE(parseHex(toHex(c)) == c);
            }
}

TEST_CASE("ColorPicker pickSquare maps corners, center and clamps outside", "[color]")
{
    ColorPicker p;
    p.pickSquare(0, 0, 200, 100); // top left: no saturation, full value
    REQUIRE(p.hsv().s == 0.0f);
    REQUIRE(p.hsv().v == 1.0f);
    p.pickSquare(200, 100, 200, 100); // bottom right: full saturation, no value
    REQUIRE(p.hsv().s == 1.0f);
    REQUIRE(p.hsv().v == 0.0f);
    p.pickSquare(100, 50, 200, 100);
    REQUIRE(near(p.hsv().s, 0.5f));
    REQUIRE(near(p.hsv().v, 0.5f));
    p.pickSquare(-30, 500, 200, 100); // outside: clamped
    REQUIRE(p.hsv().s == 0.0f);
    REQUIRE(p.hsv().v == 0.0f);
}

TEST_CASE("ColorPicker pickHue maps the bar to 0..360 and clamps", "[color]")
{
    ColorPicker p;
    p.pickHue(0, 200);
    REQUIRE(p.hsv().h == 0.0f);
    p.pickHue(100, 200);
    REQUIRE(near(p.hsv().h, 180.0f));
    p.pickHue(200, 200);
    REQUIRE(near(p.hsv().h, 360.0f));
    p.pickHue(900, 200);
    REQUIRE(near(p.hsv().h, 360.0f));
    p.pickHue(-5, 200);
    REQUIRE(p.hsv().h == 0.0f);
}

TEST_CASE("ColorPicker ignores a square or bar with no size", "[color]")
{
    ColorPicker p;
    p.pickHue(50, 200);
    const unsigned rev = p.revision();
    p.pickSquare(10, 10, 0, 100);
    p.pickSquare(10, 10, 100, 0);
    p.pickHue(10, 0);
    REQUIRE(p.revision() == rev);
    REQUIRE(near(p.hsv().h, 90.0f));
}

TEST_CASE("ColorPicker keeps the hue while the color is a gray or black", "[color]")
{
    ColorPicker p;
    p.pickHue(100, 360); // hue 100
    p.pickSquare(0, 0, 100, 100); // white: hue has no effect on the color
    REQUIRE(p.color() == Rgba8{255, 255, 255, 255});
    p.follow(p.color()); // the brush now holds white: nothing may change
    REQUIRE(near(p.hsv().h, 100.0f));
    p.pickSquare(50, 100, 100, 100); // black
    p.follow(p.color());
    REQUIRE(near(p.hsv().h, 100.0f));
}

TEST_CASE("ColorPicker follow takes over a different outside color", "[color]")
{
    ColorPicker p;
    const unsigned rev = p.revision();
    p.follow(Rgba8{0, 0, 255, 255});
    REQUIRE(p.revision() != rev);
    REQUIRE(near(p.hsv().h, 240.0f));
    REQUIRE(p.color() == Rgba8{0, 0, 255, 255});
}

TEST_CASE("ColorPicker follow does nothing for the color it already has", "[color]")
{
    ColorPicker p;
    p.follow(Rgba8{0, 0, 255, 255});
    const unsigned rev = p.revision();
    p.follow(Rgba8{0, 0, 255, 50}); // alpha is not compared
    REQUIRE(p.revision() == rev);
}

TEST_CASE("ColorPicker revision changes on every pick", "[color]")
{
    ColorPicker p;
    unsigned rev = p.revision();
    p.pickSquare(5, 5, 10, 10);
    REQUIRE(p.revision() != rev);
    rev = p.revision();
    p.pickHue(5, 10);
    REQUIRE(p.revision() != rev);
}

TEST_CASE("RecentColors starts empty and puts the newest first", "[color]")
{
    RecentColors r;
    REQUIRE(r.colors().empty());
    r.use(Rgba8{1, 0, 0, 255});
    r.use(Rgba8{2, 0, 0, 255});
    REQUIRE(r.colors().size() == 2);
    REQUIRE(r.colors()[0] == Rgba8{2, 0, 0, 255});
    REQUIRE(r.colors()[1] == Rgba8{1, 0, 0, 255});
}

TEST_CASE("RecentColors moves a reused color to the front without duplicating it", "[color]")
{
    RecentColors r;
    r.use(Rgba8{1, 0, 0, 255});
    r.use(Rgba8{2, 0, 0, 255});
    r.use(Rgba8{3, 0, 0, 255});
    r.use(Rgba8{1, 0, 0, 255});
    REQUIRE(r.colors().size() == 3);
    REQUIRE(r.colors()[0] == Rgba8{1, 0, 0, 255});
    REQUIRE(r.colors()[1] == Rgba8{3, 0, 0, 255});
    REQUIRE(r.colors()[2] == Rgba8{2, 0, 0, 255});
    r.use(Rgba8{1, 0, 0, 255}); // already first: no change
    REQUIRE(r.colors().size() == 3);
}

TEST_CASE("RecentColors keeps at most kMax and drops the oldest", "[color]")
{
    RecentColors r;
    for (int i = 1; i <= 12; ++i)
        r.use(Rgba8{static_cast<uint8_t>(i), 0, 0, 255});
    REQUIRE(r.colors().size() == RecentColors::kMax);
    REQUIRE(r.colors().front() == Rgba8{12, 0, 0, 255});
    REQUIRE(r.colors().back() == Rgba8{3, 0, 0, 255}); // 1 and 2 fell off
}

TEST_CASE("Tools say whether they paint with the brush color", "[color][tools]")
{
    ToolSet set;
    REQUIRE(set.get(ToolId::Pen).usesColor());
    REQUIRE(set.get(ToolId::Line).usesColor());
    REQUIRE(set.get(ToolId::Rect).usesColor());
    REQUIRE(set.get(ToolId::Ellipse).usesColor());
    REQUIRE_FALSE(set.get(ToolId::Eraser).usesColor());
}

TEST_CASE("AppState starts with the color picker closed and no recent colors", "[color][app]")
{
    AppState state;
    REQUIRE_FALSE(state.overlays().isOpen(Overlay::ColorPicker));
    REQUIRE(state.recentColors.colors().empty());
}

TEST_CASE("AppState opens and closes the color picker and counts the openings", "[color][app]")
{
    AppState state;
    const unsigned n = state.overlays().openings(Overlay::ColorPicker);
    state.openOverlay(Overlay::ColorPicker);
    REQUIRE(state.overlays().isOpen(Overlay::ColorPicker));
    REQUIRE(state.overlays().openings(Overlay::ColorPicker) != n);
    state.closeOverlay(Overlay::ColorPicker);
    REQUIRE_FALSE(state.overlays().isOpen(Overlay::ColorPicker));
    const unsigned m = state.overlays().openings(Overlay::ColorPicker);
    state.openOverlay(Overlay::ColorPicker);
    REQUIRE(state.overlays().openings(Overlay::ColorPicker) != m);
}
