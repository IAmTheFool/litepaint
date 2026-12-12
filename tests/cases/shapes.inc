// Shape geometry and the line, rectangle and ellipse tools.
// Headers: core/tools/shape_geometry.hpp, shape_tool.hpp, line_tool.hpp,
// box_shape_tool.hpp.

namespace
{
PointerInfo withMods(bool shift, bool alt)
{
    PointerInfo info;
    info.mods.shift = shift;
    info.mods.alt = alt;
    return info;
}

// The box of pixels that are not the page color.
IRect inkBox(const Bitmap& b)
{
    IRect box;
    for (int y = 0; y < b.height(); ++y)
        for (int x = 0; x < b.width(); ++x)
            if (!(b.at(x, y) == kPageColor))
                box = box.united(IRect{x, y, x + 1, y + 1});
    return box;
}

// The pixels that are not the page color, as a set.
std::set<std::pair<int, int>> inkSet(const Bitmap& b)
{
    std::set<std::pair<int, int>> s;
    for (int y = 0; y < b.height(); ++y)
        for (int x = 0; x < b.width(); ++x)
            if (!(b.at(x, y) == kPageColor))
                s.insert({x, y});
    return s;
}

// Drives any tool through press, one move and release at the same end point, then
// settles what is left to commit (a box shape stays editable after the release, see
// BoxShapeTool; `dragOnly` leaves it so).
struct ShapeRig
{
    Artwork art{300, 300};
    Brush brush;
    ColorState colors;
    float pxScale = 1.0f;
    bool smooth = false;

    ShapeRig() { brush.width = 1.0f; }

    ToolContext ctx() { return ToolContext{art, brush, pxScale, smooth, colors.color1, colors.color2}; }
    void dragOnly(Tool& tool, Point from, Point to, bool shift = false, bool alt = false)
    {
        ToolContext c = ctx();
        const PointerInfo info = withMods(shift, alt);
        tool.pointerDown(c, from, info);
        tool.pointerMove(c, to, info);
        tool.pointerUp(c, to, info);
    }
    void drag(Tool& tool, Point from, Point to, bool shift = false, bool alt = false)
    {
        dragOnly(tool, from, to, shift, alt);
        ToolContext c = ctx();
        tool.deactivate(c); // commits a shape that is still being edited
    }
    const Bitmap& bitmap() const { return art.bitmap(); }
};

// The pixels of the hard-edged line from `a` to `b` (document points) with a 1 pixel stamp.
std::set<std::pair<int, int>> bresenhamSet(Point a, Point b)
{
    std::set<std::pair<int, int>> s;
    raster::bresenham(static_cast<int>(std::floor(a.x)), static_cast<int>(std::floor(a.y)), static_cast<int>(std::floor(b.x)),
                      static_cast<int>(std::floor(b.y)), [&](int x, int y) { s.insert({x, y}); });
    return s;
}
} // namespace

// ---- geometry ----

TEST_CASE("shape::constrainLine snaps to multiples of 45 degrees and keeps the length", "[shapes]")
{
    const Point o{0, 0};
    Point p = shape::constrainLine(o, Point{10, 1}); // nearly horizontal
    REQUIRE(p.y == 0.0f);
    REQUIRE(near(p.x, std::sqrt(101.0f)));
    p = shape::constrainLine(o, Point{1, 10}); // nearly vertical
    REQUIRE(p.x == 0.0f);
    REQUIRE(near(p.y, std::sqrt(101.0f)));
    p = shape::constrainLine(o, Point{10, 8}); // closer to the diagonal
    REQUIRE(near(p.x, p.y));
    REQUIRE(near(std::sqrt(p.x * p.x + p.y * p.y), std::sqrt(164.0f)));
    p = shape::constrainLine(o, Point{-10, -1});
    REQUIRE(p.y == 0.0f);
    REQUIRE(near(p.x, -std::sqrt(101.0f)));
    p = shape::constrainLine(o, Point{-7, 8}); // down-left diagonal
    REQUIRE(near(p.x, -p.y));
    REQUIRE(p.x < 0);
}

TEST_CASE("shape::constrainLine works from any start and with no length", "[shapes]")
{
    Point p = shape::constrainLine(Point{5, 5}, Point{25, 6});
    REQUIRE(p.y == 5.0f);
    REQUIRE(near(p.x, 5 + std::sqrt(401.0f)));
    p = shape::constrainLine(Point{3, 4}, Point{3, 4});
    REQUIRE(p.x == 3.0f);
    REQUIRE(p.y == 4.0f);
}

TEST_CASE("shape::makeBox normalizes a drag in any direction", "[shapes]")
{
    shape::Box b = shape::makeBox(Point{10, 20}, Point{4, 5}, false, false);
    REQUIRE(b.x0 == 4.0f);
    REQUIRE(b.y0 == 5.0f);
    REQUIRE(b.x1 == 10.0f);
    REQUIRE(b.y1 == 20.0f);
    REQUIRE(b.w() == 6.0f);
    REQUIRE(b.h() == 15.0f);
}

TEST_CASE("shape::makeBox square uses the longer side toward the pointer", "[shapes]")
{
    shape::Box b = shape::makeBox(Point{0, 0}, Point{10, 4}, true, false);
    REQUIRE(b.x0 == 0.0f);
    REQUIRE(b.y0 == 0.0f);
    REQUIRE(b.x1 == 10.0f);
    REQUIRE(b.y1 == 10.0f);
    b = shape::makeBox(Point{0, 0}, Point{-10, 4}, true, false);
    REQUIRE(b.x0 == -10.0f);
    REQUIRE(b.x1 == 0.0f);
    REQUIRE(b.y0 == 0.0f);
    REQUIRE(b.y1 == 10.0f);
}

TEST_CASE("shape::makeBox from the center grows both ways", "[shapes]")
{
    shape::Box b = shape::makeBox(Point{5, 5}, Point{8, 9}, false, true);
    REQUIRE(b.x0 == 2.0f);
    REQUIRE(b.y0 == 1.0f);
    REQUIRE(b.x1 == 8.0f);
    REQUIRE(b.y1 == 9.0f);
    b = shape::makeBox(Point{0, 0}, Point{3, -7}, true, true); // square from the center
    REQUIRE(b.x0 == -7.0f);
    REQUIRE(b.y0 == -7.0f);
    REQUIRE(b.x1 == 7.0f);
    REQUIRE(b.y1 == 7.0f);
}

TEST_CASE("shape::rectPoints is a closed outline of 5 points", "[shapes]")
{
    const auto pts = shape::rectPoints(shape::Box{1, 2, 11, 7});
    REQUIRE(pts.size() == 5);
    REQUIRE(pts[0].x == 1.0f);
    REQUIRE(pts[0].y == 2.0f);
    REQUIRE(pts[1].x == 11.0f);
    REQUIRE(pts[1].y == 2.0f);
    REQUIRE(pts[2].x == 11.0f);
    REQUIRE(pts[2].y == 7.0f);
    REQUIRE(pts[3].x == 1.0f);
    REQUIRE(pts[3].y == 7.0f);
    REQUIRE(pts[4].x == pts[0].x);
    REQUIRE(pts[4].y == pts[0].y);
}

TEST_CASE("shape::ellipsePoints lies on the ellipse and closes exactly", "[shapes]")
{
    const shape::Box box{10, 20, 50, 40}; // center (30, 30), radii 20 and 10
    const auto pts = shape::ellipsePoints(box);
    REQUIRE(pts.size() == static_cast<size_t>(shape::kEllipseSegments) + 1);
    for (const Point& p : pts)
    {
        const float u = (p.x - 30) / 20, v = (p.y - 30) / 10;
        REQUIRE(near(u * u + v * v, 1.0f, 0.0001f));
    }
    REQUIRE(pts.front().x == pts.back().x);
    REQUIRE(pts.front().y == pts.back().y);
    REQUIRE(near(pts[0].x, 50.0f));                                // rightmost
    REQUIRE(near(pts[shape::kEllipseSegments / 4].y, 40.0f));      // bottom
    REQUIRE(near(pts[shape::kEllipseSegments / 2].x, 10.0f));      // leftmost
    REQUIRE(near(pts[3 * shape::kEllipseSegments / 4].y, 20.0f));  // top
}

// ---- tools ----

// ---- the tools ----

TEST_CASE("LineTool draws a one pixel line exactly as Bresenham, as one undo step", "[shapes][line]")
{
    ShapeRig r;
    r.colors.color1 = Rgba8{200, 0, 0, 255};
    LineTool line;
    r.drag(line, Point{10.5f, 10.5f}, Point{60.5f, 40.5f});
    REQUIRE(inkSet(r.bitmap()) == bresenhamSet(Point{10.5f, 10.5f}, Point{60.5f, 40.5f}));
    REQUIRE(r.bitmap().at(10, 10) == Rgba8{200, 0, 0, 255});
    REQUIRE(r.bitmap().at(60, 40) == Rgba8{200, 0, 0, 255});
    REQUIRE(r.art.history().undoSteps() == 1);
    REQUIRE_FALSE(r.art.editOpen());
    REQUIRE(r.art.undo());
    REQUIRE(isBlank(r.bitmap()));
}

TEST_CASE("LineTool with a wide brush has hard edges: only the color and the page", "[shapes][line]")
{
    ShapeRig r;
    r.colors.color1 = Rgba8{0, 0, 0, 255};
    r.brush.width = 7.0f;
    LineTool line;
    r.drag(line, Point{20.5f, 20.5f}, Point{120.5f, 70.5f});
    for (int y = 0; y < 300; ++y)
        for (int x = 0; x < 300; ++x)
        {
            const Rgba8 c = r.bitmap().at(x, y);
            REQUIRE((c == kPageColor || c == Rgba8{0, 0, 0, 255}));
        }
    REQUIRE(inkedPixels(r.bitmap()) > 7 * 100);
}

TEST_CASE("LineTool with smoothing on has soft edges", "[shapes][line]")
{
    ShapeRig r;
    r.smooth = true;
    r.colors.color1 = Rgba8{0, 0, 0, 255};
    r.brush.width = 7.0f;
    LineTool line;
    r.drag(line, Point{20.5f, 20.5f}, Point{120.5f, 70.5f});
    bool soft = false;
    for (int y = 0; y < 300; ++y)
        for (int x = 0; x < 300; ++x)
            soft = soft || (r.bitmap().at(x, y).r > 0 && r.bitmap().at(x, y).r < 255);
    REQUIRE(soft);
}

TEST_CASE("LineTool Shift snaps the end, Alt draws from the center", "[shapes][line]")
{
    ShapeRig r;
    LineTool line;
    r.drag(line, Point{10.5f, 10.5f}, Point{60.5f, 13.5f}, true, false);
    const IRect a = inkBox(r.bitmap());
    REQUIRE(a.height() == 1); // snapped to horizontal
    REQUIRE(a.y0 == 10);
    REQUIRE(a.x0 == 10);
    REQUIRE(a.x1 > 58);

    ShapeRig c;
    c.drag(line, Point{100.5f, 100.5f}, Point{130.5f, 100.5f}, false, true);
    const IRect b = inkBox(c.bitmap());
    REQUIRE(b.x0 == 70); // mirrored around the press point
    REQUIRE(b.x1 == 131);
    REQUIRE(b.y0 == 100);
}

TEST_CASE("Shape tools: the release event's modifiers decide the final shape", "[shapes]")
{
    ShapeRig r;
    RectTool rect;
    ToolContext ctx = r.ctx();
    rect.pointerDown(ctx, Point{50.5f, 50.5f}, withMods(false, false));
    rect.pointerMove(ctx, Point{90.5f, 60.5f}, withMods(true, false)); // Shift held while dragging: a square
    rect.pointerUp(ctx, Point{90.5f, 60.5f}, withMods(false, false));  // released without it
    REQUIRE(inkBox(r.bitmap()) == IRect{50, 50, 91, 61}); // not a square
}

TEST_CASE("RectTool draws a hollow one pixel outline, whichever way it is dragged", "[shapes][rect]")
{
    ShapeRig r;
    RectTool rect;
    r.drag(rect, Point{50.5f, 50.5f}, Point{10.5f, 20.5f}); // dragged up and left
    REQUIRE(inkBox(r.bitmap()) == IRect{10, 20, 51, 51});
    REQUIRE(inkedPixels(r.bitmap()) == 2 * 41 + 2 * 31 - 4);
    REQUIRE_FALSE(r.bitmap().at(30, 35) == Rgba8{20, 20, 20, 255}); // the inside is empty
    REQUIRE(r.bitmap().at(10, 20) == Rgba8{20, 20, 20, 255});       // a corner
    REQUIRE(r.bitmap().at(50, 50) == Rgba8{20, 20, 20, 255});
    REQUIRE(r.art.history().undoSteps() == 1);
}

TEST_CASE("RectTool with a wide brush has square outer corners and the brush as its thickness", "[shapes][rect]")
{
    ShapeRig r;
    r.brush.width = 5.0f;
    r.colors.color1 = Rgba8{0, 0, 0, 255};
    RectTool rect;
    r.drag(rect, Point{50.5f, 50.5f}, Point{150.5f, 120.5f});
    // The outline runs through the edge pixels; the round stamp is 5 across (2 each side).
    REQUIRE(inkBox(r.bitmap()) == IRect{48, 48, 153, 123});
    REQUIRE_FALSE(r.bitmap().at(100, 85) == Rgba8{0, 0, 0, 255}); // hollow
    REQUIRE(r.bitmap().at(100, 50) == Rgba8{0, 0, 0, 255});
    REQUIRE(r.bitmap().at(100, 52) == Rgba8{0, 0, 0, 255});
    REQUIRE_FALSE(r.bitmap().at(100, 54) == Rgba8{0, 0, 0, 255});
}

TEST_CASE("RectTool Shift makes a square and Alt grows from the center", "[shapes][rect]")
{
    ShapeRig r;
    RectTool rect;
    r.drag(rect, Point{50.5f, 50.5f}, Point{80.5f, 60.5f}, true, false);
    REQUIRE(inkBox(r.bitmap()) == IRect{50, 50, 81, 81}); // the longer side, 30

    ShapeRig c;
    c.drag(rect, Point{100.5f, 100.5f}, Point{110.5f, 105.5f}, false, true);
    REQUIRE(inkBox(c.bitmap()) == IRect{90, 95, 111, 106});
}

TEST_CASE("RectTool with smoothing on draws a soft outline through the corners", "[shapes][rect]")
{
    ShapeRig r;
    r.smooth = true;
    r.colors.color1 = Rgba8{0, 0, 0, 255};
    r.brush.width = 3.0f;
    RectTool rect;
    r.drag(rect, Point{50.0f, 50.0f}, Point{150.0f, 120.0f});
    bool soft = false;
    for (int y = 0; y < 300; ++y)
        for (int x = 0; x < 300; ++x)
            soft = soft || (r.bitmap().at(x, y).r > 0 && r.bitmap().at(x, y).r < 255);
    REQUIRE(soft);
    REQUIRE(r.bitmap().at(100, 50).r < 128);   // on the top edge
    REQUIRE(r.bitmap().at(100, 85) == kPageColor); // hollow
    REQUIRE(r.bitmap().at(50, 85).r < 128);
}

TEST_CASE("EllipseTool draws the closed one pixel ring of the box; Shift makes a circle", "[shapes][ellipse]")
{
    ShapeRig r;
    EllipseTool ellipse;
    r.drag(ellipse, Point{10.5f, 20.5f}, Point{70.5f, 60.5f});
    const IRect box{10, 20, 71, 61};
    REQUIRE(inkBox(r.bitmap()) == box);
    struct Collect
    {
        std::set<std::pair<int, int>> px;
        void plot(int x, int y, std::uint8_t) { px.insert({x, y}); }
    } expect;
    raster::outlineEllipse(expect, raster::Stamp::round(1), box, IRect{0, 0, 300, 300});
    REQUIRE(inkSet(r.bitmap()) == expect.px);
    REQUIRE_FALSE(r.bitmap().at(40, 40) == Rgba8{20, 20, 20, 255}); // hollow

    ShapeRig c;
    c.drag(ellipse, Point{10.5f, 20.5f}, Point{70.5f, 40.5f}, true, false);
    const IRect cb = inkBox(c.bitmap());
    REQUIRE(cb.width() == cb.height()); // a circle
    REQUIRE(cb.width() == 61);
}

TEST_CASE("EllipseTool with smoothing on draws through the box", "[shapes][ellipse]")
{
    ShapeRig r;
    r.smooth = true;
    r.colors.color1 = Rgba8{0, 0, 0, 255};
    r.brush.width = 3.0f;
    EllipseTool ellipse;
    r.drag(ellipse, Point{50.0f, 50.0f}, Point{150.0f, 110.0f});
    REQUIRE(r.bitmap().at(100, 50).r < 128);
    REQUIRE(r.bitmap().at(150, 80).r < 128);
    REQUIRE(r.bitmap().at(100, 80) == kPageColor);
    REQUIRE(r.bitmap().at(52, 52) == kPageColor); // the corner of the box is outside the ellipse
}

TEST_CASE("Shape tools: a click or a tiny drag draws nothing and is not an edit", "[shapes]")
{
    ShapeRig r;
    LineTool line;
    RectTool rect;
    EllipseTool ellipse;
    const unsigned rev = r.art.revision();
    for (Tool* t : {static_cast<Tool*>(&line), static_cast<Tool*>(&rect), static_cast<Tool*>(&ellipse)})
    {
        r.drag(*t, Point{20, 20}, Point{20, 20}); // plain click
        r.drag(*t, Point{20, 20}, Point{22, 22}); // 2 px: under kShapeMinDrag
    }
    REQUIRE(isBlank(r.bitmap()));
    REQUIRE_FALSE(r.art.canUndo());
    REQUIRE(r.art.revision() == rev); // the document is not dirty
    REQUIRE_FALSE(r.art.editOpen());
}

TEST_CASE("Shape tools: a click does not lose the redo steps", "[shapes]")
{
    ShapeRig r;
    drawDot(r.art, 100, 100);
    r.art.undo();
    REQUIRE(r.art.canRedo());
    RectTool rect;
    r.drag(rect, Point{20, 20}, Point{20, 20});
    REQUIRE(r.art.canRedo());
}

TEST_CASE("Shape tools: the minimum drag is in screen units", "[shapes]")
{
    ShapeRig r;
    r.pxScale = 4.0f; // zoomed in: 1 document unit is 4 screen px
    LineTool line;
    r.drag(line, Point{20.5f, 20.5f}, Point{21.5f, 20.5f});
    REQUIRE_FALSE(isBlank(r.bitmap()));
}

TEST_CASE("Rect and ellipse need both sides, a flat drag draws nothing", "[shapes]")
{
    ShapeRig r;
    RectTool rect;
    EllipseTool ellipse;
    r.drag(rect, Point{10, 10}, Point{90, 10});
    r.drag(ellipse, Point{10, 10}, Point{10, 90});
    REQUIRE(isBlank(r.bitmap()));
    REQUIRE_FALSE(r.art.canUndo());
}

TEST_CASE("ShapeTool paints on the picture while dragging, with no ghost of where it was", "[shapes]")
{
    // Drag around, then compare the picture with one made by dragging straight to the last
    // point: they must be the same, for every kind of shape, smooth or hard.
    for (bool smooth : {false, true})
        for (ToolId id : {ToolId::Line, ToolId::Shape})
        {
            ShapeRig live;
            live.smooth = smooth;
            live.brush.width = 4.0f;
            ToolSet tools;
            Tool& tool = tools.get(id);
            ToolContext ctx = live.ctx();
            const PointerInfo info;
            tool.pointerDown(ctx, Point{100.5f, 100.5f}, info);
            for (Point p : {Point{250.5f, 20.5f}, Point{30.5f, 280.5f}, Point{200.5f, 200.5f}, Point{140.5f, 90.5f}})
            {
                tool.pointerMove(ctx, p, info);
                REQUIRE(live.art.editOpen());
                REQUIRE_FALSE(isBlank(live.bitmap())); // the shape is on the picture
            }
            tool.pointerUp(ctx, Point{140.5f, 90.5f}, info);
            tool.deactivate(ctx);

            ShapeRig direct;
            direct.smooth = smooth;
            direct.brush.width = 4.0f;
            ToolSet tools2;
            direct.drag(tools2.get(id), Point{100.5f, 100.5f}, Point{140.5f, 90.5f});
            REQUIRE(live.bitmap() == direct.bitmap());
            REQUIRE(live.art.history().undoSteps() == 1);
        }
}

TEST_CASE("ShapeTool restores what was under the shape, exactly, as it moves", "[shapes]")
{
    ShapeRig r;
    r.brush.width = 3.0f;
    r.brush.opacity = 0.5f;
    // Something to draw over.
    r.art.beginEdit();
    paintRect(r.art, IRect{0, 100, 300, 130}, Rgba8{255, 0, 0, 255});
    r.art.commitEdit();
    const Bitmap under = r.art.bitmap();

    EllipseTool ellipse;
    ToolContext ctx = r.ctx();
    const PointerInfo info;
    ellipse.pointerDown(ctx, Point{20.5f, 20.5f}, info);
    ellipse.pointerMove(ctx, Point{280.5f, 280.5f}, info); // over the red band, translucent
    REQUIRE_FALSE(r.bitmap() == under);
    ellipse.pointerMove(ctx, Point{22.5f, 22.5f}, info); // under kShapeMinDrag: no shape at all
    REQUIRE(r.bitmap() == under);
    ellipse.cancel(ctx);
    REQUIRE(r.bitmap() == under);
}

TEST_CASE("ShapeTool cancel puts every pixel back and records nothing", "[shapes]")
{
    ShapeRig r;
    drawDot(r.art, 150, 150, 40);
    const Bitmap before = r.bitmap();
    const unsigned rev = r.art.revision();
    RectTool rect;
    ToolContext ctx = r.ctx();
    const PointerInfo info;
    rect.pointerDown(ctx, Point{10.5f, 10.5f}, info);
    rect.pointerMove(ctx, Point{290.5f, 290.5f}, info);
    REQUIRE_FALSE(r.bitmap() == before);
    rect.cancel(ctx);
    REQUIRE(r.bitmap() == before);
    REQUIRE_FALSE(r.art.editOpen());
    REQUIRE(r.art.revision() == rev);
    REQUIRE(r.art.history().undoSteps() == 1);
}

TEST_CASE("ShapeTool: a translucent outline is one coat, corners and all", "[shapes]")
{
    ShapeRig r;
    r.colors.color1 = Rgba8{0, 0, 0, 255};
    r.brush.width = 6.0f;
    r.brush.opacity = 0.5f;
    RectTool rect;
    r.drag(rect, Point{50.5f, 50.5f}, Point{150.5f, 120.5f});
    const Rgba8 coat = raster::over(kPageColor, Rgba8{0, 0, 0, 128});
    REQUIRE(r.bitmap().at(100, 50) == coat);
    REQUIRE(r.bitmap().at(50, 50) == coat); // the corner is where two sides overlap
    REQUIRE(r.bitmap().at(150, 120) == coat);
    for (const auto& [x, y] : inkSet(r.bitmap()))
        REQUIRE(r.bitmap().at(x, y) == coat);
}

TEST_CASE("ShapeTool uses the brush as it was at press time", "[shapes]")
{
    ShapeRig r;
    r.brush.width = 3.0f;
    LineTool line;
    ToolContext ctx = r.ctx();
    const PointerInfo info;
    line.pointerDown(ctx, Point{50.5f, 50.5f}, info);
    r.brush.width = 30.0f;
    line.pointerMove(ctx, Point{150.5f, 50.5f}, info);
    line.pointerUp(ctx, Point{150.5f, 50.5f}, info);
    REQUIRE(inkBox(r.bitmap()).height() == 3);
}

TEST_CASE("A shape is one undo step", "[shapes]")
{
    ShapeRig r;
    RectTool rect;
    r.drag(rect, Point{20.5f, 20.5f}, Point{60.5f, 60.5f});
    const Bitmap one = r.bitmap();
    r.drag(rect, Point{25.5f, 25.5f}, Point{90.5f, 90.5f});
    const Bitmap two = r.bitmap();
    REQUIRE(r.art.history().undoSteps() == 2);
    REQUIRE(r.art.undo());
    REQUIRE(r.bitmap() == one);
    REQUIRE(r.art.redo());
    REQUIRE(r.bitmap() == two);
}

TEST_CASE("ShapeTool events without a press are ignored", "[shapes]")
{
    Artwork art(100, 100);
    Brush brush;
    ToolContext ctx{art, brush, 1.0f};
    LineTool line;
    const PointerInfo info;
    line.pointerMove(ctx, Point{50, 50}, info);
    line.pointerUp(ctx, Point{50, 50}, info);
    line.cancel(ctx);
    REQUIRE(isBlank(art.bitmap()));
    REQUIRE_FALSE(art.canUndo());
}

TEST_CASE("ShapeTool draws nothing after Clear in the middle of a drag", "[shapes]")
{
    ShapeRig r;
    RectTool rect;
    ToolContext ctx = r.ctx();
    const PointerInfo info;
    rect.pointerDown(ctx, Point{20.5f, 20.5f}, info);
    rect.pointerMove(ctx, Point{100.5f, 100.5f}, info);
    r.art.clear(); // closes the edit with the shape in it, then clears
    rect.pointerMove(ctx, Point{200.5f, 200.5f}, info);
    rect.pointerUp(ctx, Point{200.5f, 200.5f}, info);
    REQUIRE(isBlank(r.bitmap()));
    REQUIRE_FALSE(r.art.editOpen());
}

TEST_CASE("ShapeTool: a shape off the page, or hanging over its edge, is clipped", "[shapes]")
{
    ShapeRig r;
    RectTool rect;
    r.drag(rect, Point{-500.5f, -500.5f}, Point{-200.5f, -100.5f}); // entirely off the page
    REQUIRE(isBlank(r.bitmap()));
    REQUIRE_FALSE(r.art.canUndo());
    r.drag(rect, Point{-50.5f, 100.5f}, Point{100.5f, 200.5f}); // over the left edge
    REQUIRE(inkBox(r.bitmap()) == IRect{0, 100, 101, 201});
}

TEST_CASE("ShapeTool survives drags thousands of pixels off the page", "[shapes]")
{
    ShapeRig r;
    r.brush.width = 20.0f;
    LineTool line;
    RectTool rect;
    EllipseTool ellipse;
    for (Tool* t : {static_cast<Tool*>(&line), static_cast<Tool*>(&rect), static_cast<Tool*>(&ellipse)})
    {
        r.drag(*t, Point{-1.0e7f, -1.0e7f}, Point{1.0e7f, 1.0e7f});
        r.drag(*t, Point{150.5f, 150.5f}, Point{1.0e9f, -1.0e9f});
        r.smooth = true;
        r.drag(*t, Point{-90000.5f, 50.5f}, Point{90000.5f, 250.5f});
        r.smooth = false;
    }
    REQUIRE_FALSE(r.art.editOpen());
}

TEST_CASE("ToolSet has a tool for every id", "[shapes][app]")
{
    ToolSet set;
    REQUIRE(&set.get(ToolId::Line) != &set.get(ToolId::Shape));
    REQUIRE(&set.get(ToolId::Pen) != &set.get(ToolId::Line));
}
