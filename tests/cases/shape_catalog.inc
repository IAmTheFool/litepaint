// Phase 4: the shape catalog, the polygon fill and the outline / fill options.

namespace
{
constexpr Rgba8 kLineInk{200, 0, 0, 255};
constexpr Rgba8 kFillInk{0, 0, 200, 255};

// A fresh picture with one shape dragged from `a` to `b`.
Bitmap drawnShape(ShapeKind kind, bool outline, bool fill, Point a, Point b, float width = 1.0f, bool smooth = false)
{
    Artwork art(200, 160);
    Brush brush;
    brush.width = width;
    ToolContext ctx{art, brush, 1.0f, smooth, kLineInk, kFillInk};
    ctx.shapes = ShapeOptions{kind, outline, fill};
    BoxShapeTool tool;
    const PointerInfo info;
    tool.pointerDown(ctx, a, info);
    tool.pointerMove(ctx, b, info);
    tool.pointerUp(ctx, b, info);
    return art.bitmap();
}

// Which pixels can be reached from the top left corner without crossing paint
// (up, down, left, right only).
std::vector<bool> outsideOf(const Bitmap& b)
{
    std::vector<bool> seen(static_cast<std::size_t>(b.width() * b.height()), false);
    std::vector<std::pair<int, int>> todo{{0, 0}};
    while (!todo.empty())
    {
        const auto [x, y] = todo.back();
        todo.pop_back();
        if (!b.contains(x, y) || b.at(x, y) != kPageColor)
            continue;
        const auto i = static_cast<std::size_t>(y) * static_cast<std::size_t>(b.width()) + static_cast<std::size_t>(x);
        if (seen[i])
            continue;
        seen[i] = true;
        todo.insert(todo.end(), {{x + 1, y}, {x - 1, y}, {x, y + 1}, {x, y - 1}});
    }
    return seen;
}

int inkCount(const Bitmap& b, Rgba8 c)
{
    int n = 0;
    for (int y = 0; y < b.height(); ++y)
        for (int x = 0; x < b.width(); ++x)
            n += b.at(x, y) == c ? 1 : 0;
    return n;
}

struct Drag
{
    Point a, b;
};
constexpr Drag kDrags[] = {{{20.5f, 20.5f}, {170.5f, 130.5f}},
                           {{11.5f, 7.5f}, {48.5f, 90.5f}},
                           {{100.5f, 100.5f}, {105.5f, 106.5f}},
                           {{3.5f, 3.5f}, {196.5f, 19.5f}}};
} // namespace

TEST_CASE("Every catalog shape has a name and fills its box exactly", "[shapes][catalog]")
{
    const IRect box{10, 20, 111, 101};
    for (std::size_t i = 0; i < kShapeCount; ++i)
    {
        const auto kind = static_cast<ShapeKind>(i);
        CAPTURE(shapeName(kind));
        REQUIRE(std::string(shapeName(kind)) != "");
        const auto corners = shapes::outline(kind, box);
        REQUIRE(corners.size() >= 3);
        int x0 = 1000, y0 = 1000, x1 = -1000, y1 = -1000;
        for (const raster::Vertex v : corners)
        {
            x0 = std::min(x0, v.x), y0 = std::min(y0, v.y);
            x1 = std::max(x1, v.x), y1 = std::max(y1, v.y);
        }
        REQUIRE(x0 == 10);
        REQUIRE(y0 == 20);
        REQUIRE(x1 == 110);
        REQUIRE(y1 == 100);
    }
}

TEST_CASE("A fill never leaks past the outline, and the outline has no holes", "[shapes][catalog]")
{
    for (std::size_t i = 0; i < kShapeCount; ++i)
        for (const Drag d : kDrags)
        {
            const auto kind = static_cast<ShapeKind>(i);
            CAPTURE(shapeName(kind), d.a.x, d.a.y);
            const Bitmap line = drawnShape(kind, true, false, d.a, d.b);
            const Bitmap solid = drawnShape(kind, false, true, d.a, d.b);
            const auto outside = outsideOf(line);
            bool leaked = false;
            for (int y = 0; y < solid.height(); ++y)
                for (int x = 0; x < solid.width(); ++x)
                    leaked = leaked || (solid.at(x, y) == kFillInk && outside[static_cast<std::size_t>(y) * static_cast<std::size_t>(solid.width()) + static_cast<std::size_t>(x)]);
            REQUIRE_FALSE(leaked);
            REQUIRE(inkCount(solid, kFillInk) >= inkCount(line, kLineInk) / 2);
        }
}

TEST_CASE("fillPolygon covers the right area and keeps a symmetric shape symmetric", "[shapes][catalog][raster]")
{
    // A triangle 101 wide and 101 tall covers about half of its box.
    const Bitmap tri = drawnShape(ShapeKind::Triangle, false, true, {10.5f, 10.5f}, {110.5f, 110.5f});
    REQUIRE(std::abs(inkCount(tri, kFillInk) - 101 * 101 / 2) < 200);

    for (const ShapeKind kind : {ShapeKind::Diamond, ShapeKind::Pentagon, ShapeKind::FivePointStar, ShapeKind::Heart,
                                 ShapeKind::UpArrow, ShapeKind::FourPointStar})
    {
        CAPTURE(shapeName(kind));
        Bitmap b(121, 121, kPageColor);
        PlainSurface surface(b);
        Painter painter(surface, kFillInk);
        const auto corners = shapes::outline(kind, IRect{10, 10, 111, 111});
        painter.draw([&](Painter& sink) { raster::fillPolygon(sink, corners, sink.clip()); });
        bool same = true;
        for (int y = 0; y < 121; ++y)
            for (int x = 0; x < 121; ++x)
                same = same && b.at(x, y) == b.at(120 - x, y);
        REQUIRE(same);
    }
}

TEST_CASE("Outline takes the pressed button's color and fill the other", "[shapes][catalog]")
{
    for (std::size_t i = 0; i < kShapeCount; ++i)
    {
        const auto kind = static_cast<ShapeKind>(i);
        CAPTURE(shapeName(kind));
        const Bitmap both = drawnShape(kind, true, true, {20.5f, 20.5f}, {170.5f, 130.5f}, 3.0f);
        REQUIRE(inkCount(both, kLineInk) > 0);
        REQUIRE(inkCount(both, kFillInk) > 0);
    }
    REQUIRE(isBlank(drawnShape(ShapeKind::Heart, false, false, {20.5f, 20.5f}, {170.5f, 130.5f})));
}

TEST_CASE("A filled shape dragged around leaves no ghost, is one undo step, and cancels cleanly", "[shapes][catalog]")
{
    for (const bool smooth : {false, true})
    {
        Artwork art(200, 160);
        Brush brush;
        brush.width = 5.0f;
        brush.setOpacity(0.5f);
        ToolContext ctx{art, brush, 1.0f, smooth, kLineInk, kFillInk};
        ctx.shapes = ShapeOptions{ShapeKind::SixPointStar, true, true};
        BoxShapeTool tool;
        const PointerInfo info;
        const Bitmap blank = art.bitmap();

        tool.pointerDown(ctx, {100.5f, 80.5f}, info);
        tool.pointerMove(ctx, {190.5f, 150.5f}, info);
        tool.cancel(ctx);
        REQUIRE(art.bitmap() == blank);
        REQUIRE_FALSE(art.canUndo());

        tool.pointerDown(ctx, {50.5f, 40.5f}, info);
        tool.pointerMove(ctx, {190.5f, 150.5f}, info);
        tool.pointerMove(ctx, {5.5f, 5.5f}, info);
        tool.pointerUp(ctx, {150.5f, 120.5f}, info);
        const Bitmap dragged = art.bitmap();
        tool.deactivate(ctx); // settles the shape: one undo step
        REQUIRE(art.history().undoSteps() == 1);
        art.undo();
        REQUIRE(art.bitmap() == blank);

        tool.pointerDown(ctx, {50.5f, 40.5f}, info);
        tool.pointerUp(ctx, {150.5f, 120.5f}, info);
        REQUIRE(art.bitmap() == dragged);
    }
}

TEST_CASE("A shape dragged far outside the picture is clipped, not a crash", "[shapes][catalog]")
{
    for (std::size_t i = 0; i < kShapeCount; ++i)
    {
        const Bitmap b = drawnShape(static_cast<ShapeKind>(i), true, true, {-5000.0f, -4000.0f}, {6000.0f, 5000.0f}, 9.0f);
        REQUIRE(b.width() == 200);
    }
}

TEST_CASE("Choosing a shape selects the Shape tool and reaches the tool context", "[shapes][catalog][state]")
{
    AppState state;
    state.selectShape(ShapeKind::Heart);
    REQUIRE(state.activeTool == ToolId::Shape);
    REQUIRE(state.toolContext().shapes.kind == ShapeKind::Heart);
    REQUIRE(state.toolContext().shapes.outline);
    REQUIRE_FALSE(state.toolContext().shapes.fill);
}

// Looked at by eye when pinned: every shape, outlined and filled, in one picture.
TEST_CASE("Golden: every catalog shape", "[golden][shapes][catalog]")
{
    Artwork art(1050, 600);
    Brush brush;
    brush.width = 3.0f;
    BoxShapeTool tool;
    const PointerInfo info;
    for (std::size_t i = 0; i < kShapeCount; ++i)
    {
        ToolContext ctx{art, brush, 1.0f, false, kLineInk, kFillInk};
        ctx.shapes = ShapeOptions{static_cast<ShapeKind>(i), true, true};
        const std::size_t column = i % 7, row = (i - column) / 7; // exact: no rounding in the division
        const float x = static_cast<float>(column) * 150 + 15.5f, y = static_cast<float>(row) * 200 + 20.5f;
        tool.pointerDown(ctx, {x, y}, info);
        tool.pointerUp(ctx, {x + 120, y + 150}, info);
    }
    REQUIRE(goldenHash(art.bitmap()) == 0xfb12901b9f69efbaull);
}
