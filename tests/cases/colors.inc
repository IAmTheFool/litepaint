// The two-color model: Color 1 (left button) and Color 2 (right button), and how a
// gesture gets the colors of the button that started it. core/color/color_state.hpp,
// core/tools/pointer.hpp, AppState::toolContext.

TEST_CASE("ColorState starts with near black Color 1 and white Color 2", "[colors]")
{
    const ColorState c;
    REQUIRE(c.color1 == Rgba8{20, 20, 20, 255});
    REQUIRE(c.color2 == Rgba8{255, 255, 255, 255});
}

TEST_CASE("ColorState get and other pick the slot", "[colors]")
{
    ColorState c;
    c.get(ColorSlot::Secondary) = Rgba8{1, 2, 3, 255};
    REQUIRE(c.color2 == Rgba8{1, 2, 3, 255});
    REQUIRE(c.get(ColorSlot::Primary) == c.color1);
    REQUIRE(ColorState::other(ColorSlot::Primary) == ColorSlot::Secondary);
    REQUIRE(ColorState::other(ColorSlot::Secondary) == ColorSlot::Primary);
}

TEST_CASE("colorFor: left Color 1, right Color 2, everything else Color 1", "[colors]")
{
    ColorState c;
    c.color1 = Rgba8{10, 0, 0, 255};
    c.color2 = Rgba8{0, 10, 0, 255};
    REQUIRE(colorFor(c, PointerButton::Left) == c.color1);
    REQUIRE(colorFor(c, PointerButton::Right) == c.color2);
    REQUIRE(colorFor(c, PointerButton::Middle) == c.color1);
    REQUIRE(colorFor(c, PointerButton::None) == c.color1);
    REQUIRE(otherColorFor(c, PointerButton::Left) == c.color2);
    REQUIRE(otherColorFor(c, PointerButton::Right) == c.color1);
}

TEST_CASE("AppState::toolContext hands out the colors of the button", "[colors][app]")
{
    AppState state;
    state.colors.color1 = Rgba8{200, 0, 0, 255};
    state.colors.color2 = Rgba8{0, 0, 200, 255};
    const ToolContext left = state.toolContext(PointerButton::Left);
    REQUIRE(left.color == Rgba8{200, 0, 0, 255});
    REQUIRE(left.altColor == Rgba8{0, 0, 200, 255});
    const ToolContext right = state.toolContext(PointerButton::Right);
    REQUIRE(right.color == Rgba8{0, 0, 200, 255});
    REQUIRE(right.altColor == Rgba8{200, 0, 0, 255});
    REQUIRE(&left.art == &state.artwork);
    REQUIRE(left.pxScale == state.viewport.pxScale());
    REQUIRE(left.smoothEdges == state.smoothEdges);
    REQUIRE(state.toolContext().color == left.color); // the default is the left button
}

TEST_CASE("The pen draws with Color 1 on the left button and Color 2 on the right", "[colors][tools][pen]")
{
    ToolRig r;
    r.brush.width = 6.0f;
    r.colors.color1 = Rgba8{200, 0, 0, 255};
    r.colors.color2 = Rgba8{0, 0, 200, 255};

    r.info.button = PointerButton::Left;
    r.down({20.5f, 20.5f});
    r.up({20.5f, 20.5f});
    r.info.button = PointerButton::Right;
    r.down({60.5f, 60.5f});
    r.up({60.5f, 60.5f});

    REQUIRE(r.at(20, 20) == Rgba8{200, 0, 0, 255});
    REQUIRE(r.at(60, 60) == Rgba8{0, 0, 200, 255});
}

TEST_CASE("The opacity applies to Color 2 as well", "[colors][tools][pen]")
{
    ToolRig r;
    r.brush.width = 6.0f;
    r.brush.setOpacity(0.5f);
    r.colors.color2 = Rgba8{0, 0, 200, 255};
    r.info.button = PointerButton::Right;
    r.down({30.5f, 30.5f});
    r.up({30.5f, 30.5f});
    REQUIRE(r.at(30, 30) == raster::over(kPageColor, Rgba8{0, 0, 200, 128}));
}

TEST_CASE("A shape's outline uses the color of the button that drew it", "[colors][tools][shapes]")
{
    for (const PointerButton button : {PointerButton::Left, PointerButton::Right})
    {
        ToolRig r(ToolId::Shape);
        r.brush.width = 3.0f;
        r.colors.color1 = Rgba8{200, 0, 0, 255};
        r.colors.color2 = Rgba8{0, 0, 200, 255};
        r.info.button = button;
        r.down({10.5f, 10.5f});
        r.move({90.5f, 70.5f});
        r.up({90.5f, 70.5f});
        const Rgba8 want = button == PointerButton::Left ? r.colors.color1 : r.colors.color2;
        REQUIRE(r.at(50, 10) == want); // on the top edge
        REQUIRE(r.at(50, 40) == kPageColor); // not filled
    }
}

TEST_CASE("The eraser paints Color 2 with the left button and color-erases with the right", "[colors][tools][eraser]")
{
    const Rgba8 ground{30, 60, 90, 255};
    for (const PointerButton button : {PointerButton::Left, PointerButton::Right})
    {
        ToolRig r(ToolId::Eraser);
        r.art.setBitmap(Bitmap(200, 200, ground));
        r.brush.width = 9.0f;
        r.colors.color1 = Rgba8{200, 0, 0, 255};
        r.colors.color2 = Rgba8{0, 0, 200, 255};
        r.info.button = button;
        r.down({50.5f, 50.5f});
        r.up({50.5f, 50.5f});
        // Left: Color 2 over whatever is there. Right: only pixels equal to Color 1 change,
        // and this picture has none, so it stays as it was.
        REQUIRE(r.at(50, 50) == (button == PointerButton::Left ? Rgba8{0, 0, 200, 255} : ground));
    }
}

TEST_CASE("A left and a right stroke are two undo steps, each with its own color", "[colors][tools][pen]")
{
    ToolRig r;
    r.brush.width = 6.0f;
    r.colors.color2 = Rgba8{0, 0, 200, 255};
    r.down({20.5f, 20.5f});
    r.up({20.5f, 20.5f});
    r.info.button = PointerButton::Right;
    r.down({60.5f, 60.5f});
    r.up({60.5f, 60.5f});

    REQUIRE(r.art.undo());
    REQUIRE(r.at(60, 60) == kPageColor);
    REQUIRE(r.at(20, 20) == r.colors.color1);
    REQUIRE(r.art.undo());
    REQUIRE(r.at(20, 20) == kPageColor);
}
