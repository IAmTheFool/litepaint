// Golden pictures: the exact pixels of each tool, as a hash. The engine is integer arithmetic
// so these are the same on every compiler and machine. A hash that changes means the PICTURE
// changed: look at it before updating the number (render the scene, compare by eye), and
// update docs/decisions.md if it was meant.

namespace
{
// FNV-1a over the size and every byte of the picture.
std::uint64_t goldenHash(const Bitmap& b)
{
    std::uint64_t h = 1469598103934665603ull;
    auto mix = [&](std::uint8_t byte) { h = (h ^ byte) * 1099511628211ull; };
    for (int v : {b.width(), b.height()})
        for (int i = 0; i < 4; ++i)
            mix(static_cast<std::uint8_t>((static_cast<unsigned>(v) >> (8 * i)) & 0xFFu));
    for (int y = 0; y < b.height(); ++y)
        for (int x = 0; x < b.width(); ++x)
        {
            const Rgba8 p = b.at(x, y);
            mix(p.r);
            mix(p.g);
            mix(p.b);
            mix(p.a);
        }
    return h;
}

// One scene: a fresh 200 x 150 picture, one tool, one drag through `pts`.
Bitmap goldenScene(ToolId id, float width, bool smooth, std::initializer_list<Point> pts, float opacity = 1.0f,
                   ShapeKind kind = ShapeKind::Rectangle)
{
    Artwork art(200, 150);
    Brush brush;
    brush.width = width;
    brush.opacity = opacity;
    ToolContext ctx{art, brush, 1.0f, smooth, Rgba8{0, 0, 0, 255}};
    ctx.shapes.kind = kind;
    ToolSet tools;
    Tool& tool = tools.get(id);
    const PointerInfo info;
    const Point* p = pts.begin();
    tool.pointerDown(ctx, *p, info);
    for (++p; p != pts.end(); ++p)
        tool.pointerMove(ctx, *p, info);
    tool.pointerUp(ctx, *(pts.end() - 1), info);
    return art.bitmap();
}
} // namespace

TEST_CASE("Golden: hard lines", "[golden]")
{
    REQUIRE(goldenHash(goldenScene(ToolId::Line, 1, false, {{10.5f, 10.5f}, {180.5f, 120.5f}})) == 0xdfff80a2ace9dcecull);
    REQUIRE(goldenHash(goldenScene(ToolId::Line, 5, false, {{20.5f, 130.5f}, {170.5f, 20.5f}})) == 0xb13bc2da293d56ecull);
    REQUIRE(goldenHash(goldenScene(ToolId::Line, 12, false, {{30.5f, 75.5f}, {170.5f, 75.5f}})) == 0x89999f53d3c85d7dull);
}

TEST_CASE("Golden: hard rectangles and ellipses", "[golden]")
{
    REQUIRE(goldenHash(goldenScene(ToolId::Shape, 1, false, {{20.5f, 20.5f}, {170.5f, 120.5f}})) == 0xcf43dc1c1839c78dull);
    REQUIRE(goldenHash(goldenScene(ToolId::Shape, 6, false, {{30.5f, 30.5f}, {150.5f, 100.5f}})) == 0x898130baf5f2056dull);
    REQUIRE(goldenHash(goldenScene(ToolId::Shape, 1, false, {{20.5f, 20.5f}, {170.5f, 120.5f}}, 1.0f, ShapeKind::Oval)) == 0x47161fdd7a9e3b0dull);
    REQUIRE(goldenHash(goldenScene(ToolId::Shape, 7, false, {{40.5f, 25.5f}, {160.5f, 125.5f}}, 1.0f, ShapeKind::Oval)) == 0xdb527fa1a45f05ddull);
}

TEST_CASE("Golden: smooth lines, rectangles and ellipses", "[golden]")
{
    REQUIRE(goldenHash(goldenScene(ToolId::Line, 1, true, {{10.5f, 10.5f}, {180.5f, 120.5f}})) == 0x4eca43ca1fc4c26cull);
    REQUIRE(goldenHash(goldenScene(ToolId::Line, 9, true, {{20.5f, 130.5f}, {170.5f, 20.5f}})) == 0xece7029a04b26b4cull);
    REQUIRE(goldenHash(goldenScene(ToolId::Shape, 4, true, {{30.5f, 30.5f}, {150.5f, 100.5f}})) == 0x6454758accfe5bbdull);
    REQUIRE(goldenHash(goldenScene(ToolId::Shape, 4, true, {{40.5f, 25.5f}, {160.5f, 125.5f}}, 1.0f, ShapeKind::Oval)) == 0xbc7cf60e5376dbbdull);
}

TEST_CASE("Golden: the pen, solid and translucent", "[golden]")
{
    const auto wave = {Point{10.5f, 75.5f}, Point{40.5f, 20.5f}, Point{70.5f, 130.5f}, Point{100.5f, 30.5f},
                       Point{130.5f, 120.5f}, Point{160.5f, 40.5f}, Point{190.5f, 75.5f}};
    REQUIRE(goldenHash(goldenScene(ToolId::Pen, 1, false, wave)) == 0xb38f10369a2011bdull);
    REQUIRE(goldenHash(goldenScene(ToolId::Pen, 8, false, wave)) == 0xbd440e2eb6613754ull);
    REQUIRE(goldenHash(goldenScene(ToolId::Pen, 20, false, wave, 0.4f)) == 0xa24cb2bd04eed9c7ull);
}

TEST_CASE("Golden: the eraser, hard and smooth", "[golden]")
{
    auto erased = [](bool smooth)
    {
        Artwork art(200, 150);
        art.setBitmap(Bitmap(200, 150, Rgba8{30, 60, 90, 255}));
        Brush brush;
        brush.width = 17.0f;
        ToolContext ctx{art, brush, 1.0f, smooth};
        EraserTool eraser;
        const PointerInfo info;
        eraser.pointerDown(ctx, Point{20.5f, 20.5f}, info);
        eraser.pointerMove(ctx, Point{100.5f, 100.5f}, info);
        eraser.pointerMove(ctx, Point{180.5f, 30.5f}, info);
        eraser.pointerUp(ctx, Point{180.5f, 30.5f}, info);
        return art.bitmap();
    };
    REQUIRE(goldenHash(erased(false)) == 0x4500c867ed6d8bfdull);
    REQUIRE(goldenHash(erased(true)) == 0x41fc1ad27cc76e14ull);
}

TEST_CASE("Golden: filled rectangle and ellipse", "[golden]")
{
    Bitmap bm(200, 150, kPageColor);
    PlainSurface surface(bm);
    Painter red(surface, Rgba8{200, 30, 30, 255});
    red.draw([&](Painter& s) { raster::fillRect(s, IRect{10, 10, 90, 70}, s.clip()); });
    Painter blue(surface, Rgba8{30, 30, 200, 160});
    blue.draw([&](Painter& s) { raster::fillEllipse(s, IRect{50, 40, 190, 140}, s.clip()); });
    REQUIRE(goldenHash(bm) == 0x37333b4d95a9c6baull);
}

TEST_CASE("Golden: an old .litepaint file", "[golden]")
{
    std::istringstream in("LITEPAINT3\n200 150\n2\n0 0 0 0 255 6 4\n10.5 10.5\n60.5 120.5\n110.5 20.5\n190.5 100.5\n"
                          "0 200 0 0 128 20 2\n20.5 75.5\n180.5 75.5\n");
    const std::optional<litepaint::Loaded> loaded = litepaint::parse(in);
    REQUIRE(loaded.has_value());
    REQUIRE(goldenHash(litepaint::rasterize(must(loaded))) == 0x7cfd45832720764dull);
}
