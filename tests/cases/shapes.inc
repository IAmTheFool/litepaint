// Shape geometry and the line, rectangle and ellipse tools.
// Headers: core/tools/shape_geometry.hpp, shape_tool.hpp, line_tool.hpp,
// rect_tool.hpp, ellipse_tool.hpp.

namespace
{
PointerInfo withMods(bool shift, bool alt)
{
    PointerInfo info;
    info.mods.shift = shift;
    info.mods.alt = alt;
    return info;
}

// Drives any tool through press, one move and release at the same end point.
struct ShapeRig
{
    Drawing drawing;
    Brush brush;
    float pxScale = 1.0f;

    void drag(Tool& tool, Point from, Point to, bool shift = false, bool alt = false)
    {
        ToolContext ctx{drawing, brush, pxScale};
        const PointerInfo info = withMods(shift, alt);
        tool.pointerDown(ctx, from, info);
        tool.pointerMove(ctx, to, info);
        tool.pointerUp(ctx, to, info);
    }
};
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

TEST_CASE("LineTool makes one 2-point stroke from press to release", "[shapes]")
{
    ShapeRig r;
    r.brush.color = Rgba8{200, 0, 0, 255};
    r.brush.width = 6.0f;
    LineTool line;
    r.drag(line, Point{10, 10}, Point{60, 40});
    REQUIRE(r.drawing.strokes().size() == 1);
    const Stroke& s = r.drawing.strokes()[0];
    REQUIRE(s.pts.size() == 2);
    REQUIRE(s.pts[0].x == 10.0f);
    REQUIRE(s.pts[0].y == 10.0f);
    REQUIRE(s.pts[1].x == 60.0f);
    REQUIRE(s.pts[1].y == 40.0f);
    REQUIRE(s.color == Rgba8{200, 0, 0, 255});
    REQUIRE(s.width == 6.0f);
    REQUIRE_FALSE(r.drawing.strokeOpen());
}

TEST_CASE("LineTool Shift snaps the end, Alt draws from the center", "[shapes]")
{
    ShapeRig r;
    LineTool line;
    r.drag(line, Point{0, 0}, Point{50, 3}, true, false);
    const Stroke& a = r.drawing.strokes()[0];
    REQUIRE(a.pts[1].y == 0.0f);
    REQUIRE(a.pts[1].x > 49.0f);

    r.drag(line, Point{100, 100}, Point{130, 100}, false, true);
    const Stroke& b = r.drawing.strokes()[1];
    REQUIRE(b.pts[0].x == 70.0f); // mirrored around the press point
    REQUIRE(b.pts[0].y == 100.0f);
    REQUIRE(b.pts[1].x == 130.0f);
}

TEST_CASE("Shape tools: the release event's modifiers decide the final shape", "[shapes]")
{
    ShapeRig r;
    RectTool rect;
    ToolContext ctx{r.drawing, r.brush, 1.0f};
    rect.pointerDown(ctx, Point{0, 0}, withMods(false, false));
    rect.pointerMove(ctx, Point{40, 10}, withMods(true, false)); // Shift held while dragging
    rect.pointerUp(ctx, Point{40, 10}, withMods(false, false));  // released without it
    const Stroke& s = r.drawing.strokes()[0];
    REQUIRE(s.pts[2].x == 40.0f);
    REQUIRE(s.pts[2].y == 10.0f); // not a square
}

TEST_CASE("RectTool makes one closed 5-point stroke", "[shapes]")
{
    ShapeRig r;
    RectTool rect;
    r.drag(rect, Point{50, 50}, Point{10, 20}); // dragged up and left
    REQUIRE(r.drawing.strokes().size() == 1);
    const Stroke& s = r.drawing.strokes()[0];
    REQUIRE(s.pts.size() == 5);
    REQUIRE(s.pts[0].x == 10.0f);
    REQUIRE(s.pts[0].y == 20.0f);
    REQUIRE(s.pts[2].x == 50.0f);
    REQUIRE(s.pts[2].y == 50.0f);
}

TEST_CASE("RectTool Shift makes a square and Alt grows from the center", "[shapes]")
{
    ShapeRig r;
    RectTool rect;
    r.drag(rect, Point{0, 0}, Point{30, 10}, true, false);
    const Stroke& sq = r.drawing.strokes()[0];
    REQUIRE(sq.pts[2].x == 30.0f);
    REQUIRE(sq.pts[2].y == 30.0f);

    r.drag(rect, Point{100, 100}, Point{110, 105}, false, true);
    const Stroke& c = r.drawing.strokes()[1];
    REQUIRE(c.pts[0].x == 90.0f);
    REQUIRE(c.pts[0].y == 95.0f);
    REQUIRE(c.pts[2].x == 110.0f);
    REQUIRE(c.pts[2].y == 105.0f);
}

TEST_CASE("EllipseTool makes one closed stroke; Shift makes a circle", "[shapes]")
{
    ShapeRig r;
    EllipseTool ellipse;
    r.drag(ellipse, Point{0, 0}, Point{40, 20});
    REQUIRE(r.drawing.strokes()[0].pts.size() == static_cast<size_t>(shape::kEllipseSegments) + 1);

    r.drag(ellipse, Point{0, 0}, Point{40, 20}, true, false);
    const Stroke& c = r.drawing.strokes()[1];
    // A circle: the rightmost and bottom points are the same distance from the center.
    const Point right = c.pts[0], bottom = c.pts[shape::kEllipseSegments / 4];
    const float cx = (right.x + c.pts[shape::kEllipseSegments / 2].x) / 2;
    const float cy = bottom.y - (right.x - cx);
    REQUIRE(near(bottom.x, cx));
    REQUIRE(near(right.y, cy));
}

TEST_CASE("Shape tools: a click or a tiny drag draws nothing", "[shapes]")
{
    ShapeRig r;
    LineTool line;
    RectTool rect;
    EllipseTool ellipse;
    for (Tool* t : {static_cast<Tool*>(&line), static_cast<Tool*>(&rect), static_cast<Tool*>(&ellipse)})
    {
        r.drag(*t, Point{20, 20}, Point{20, 20}); // plain click
        r.drag(*t, Point{20, 20}, Point{22, 22}); // 2 px: under kShapeMinDrag
    }
    REQUIRE(r.drawing.strokes().empty());
    REQUIRE_FALSE(r.drawing.canUndo());
}

TEST_CASE("Shape tools: the minimum drag is in screen units", "[shapes]")
{
    ShapeRig r;
    r.pxScale = 4.0f; // zoomed in: 1 document unit is 4 screen px
    LineTool line;
    r.drag(line, Point{0, 0}, Point{1, 0});
    REQUIRE(r.drawing.strokes().size() == 1);
}

TEST_CASE("Rect and ellipse need both sides, a flat drag draws nothing", "[shapes]")
{
    ShapeRig r;
    RectTool rect;
    EllipseTool ellipse;
    r.drag(rect, Point{0, 0}, Point{80, 0});
    r.drag(ellipse, Point{0, 0}, Point{0, 80});
    REQUIRE(r.drawing.strokes().empty());
}

TEST_CASE("ShapeTool preview follows the drag and is gone after release", "[shapes]")
{
    Drawing drawing;
    Brush brush;
    brush.width = 9.0f;
    ToolContext ctx{drawing, brush, 1.0f};
    RectTool rect;
    const PointerInfo info;
    REQUIRE(rect.preview() == nullptr);

    rect.pointerDown(ctx, Point{0, 0}, info);
    REQUIRE(rect.preview() == nullptr); // nothing yet: no drag
    const unsigned r0 = rect.previewRevision();
    rect.pointerMove(ctx, Point{30, 20}, info);
    REQUIRE(rect.preview() != nullptr);
    REQUIRE(rect.preview()->pts.size() == 5);
    REQUIRE(rect.preview()->width == 9.0f);
    REQUIRE(rect.previewRevision() != r0);
    REQUIRE(drawing.strokes().empty()); // the document is untouched while dragging

    const unsigned r1 = rect.previewRevision();
    rect.pointerMove(ctx, Point{50, 40}, info);
    REQUIRE(rect.previewRevision() != r1);
    REQUIRE(rect.preview()->pts[2].x == 50.0f);

    const unsigned r2 = rect.previewRevision();
    rect.pointerUp(ctx, Point{50, 40}, info);
    REQUIRE(rect.preview() == nullptr);
    REQUIRE(rect.previewRevision() != r2);
    REQUIRE(drawing.strokes().size() == 1);
}

TEST_CASE("ShapeTool moves that stay too small do not bump the preview revision", "[shapes]")
{
    Drawing drawing;
    Brush brush;
    ToolContext ctx{drawing, brush, 1.0f};
    LineTool line;
    const PointerInfo info;
    line.pointerDown(ctx, Point{0, 0}, info);
    const unsigned r = line.previewRevision();
    line.pointerMove(ctx, Point{1, 0}, info);
    REQUIRE(line.previewRevision() == r);
}

TEST_CASE("ShapeTool cancel adds nothing and clears the preview", "[shapes]")
{
    Drawing drawing;
    Brush brush;
    ToolContext ctx{drawing, brush, 1.0f};
    EllipseTool ellipse;
    const PointerInfo info;
    ellipse.pointerDown(ctx, Point{0, 0}, info);
    ellipse.pointerMove(ctx, Point{40, 40}, info);
    REQUIRE(ellipse.preview() != nullptr);
    const unsigned r = ellipse.previewRevision();
    ellipse.cancel(ctx);
    REQUIRE(ellipse.preview() == nullptr);
    REQUIRE(ellipse.previewRevision() != r);
    REQUIRE(drawing.strokes().empty());
    REQUIRE_FALSE(drawing.strokeOpen());
}

TEST_CASE("ShapeTool uses the brush as it was at press time", "[shapes]")
{
    ShapeRig r;
    r.brush.width = 3.0f;
    LineTool line;
    ToolContext ctx{r.drawing, r.brush, 1.0f};
    const PointerInfo info;
    line.pointerDown(ctx, Point{0, 0}, info);
    r.brush.width = 30.0f;
    line.pointerMove(ctx, Point{50, 0}, info);
    line.pointerUp(ctx, Point{50, 0}, info);
    REQUIRE(r.drawing.strokes()[0].width == 3.0f);
}

TEST_CASE("A shape is one undo step", "[shapes]")
{
    ShapeRig r;
    RectTool rect;
    r.drag(rect, Point{0, 0}, Point{30, 30});
    r.drag(rect, Point{5, 5}, Point{50, 50});
    REQUIRE(r.drawing.strokes().size() == 2);
    REQUIRE(r.drawing.undo());
    REQUIRE(r.drawing.strokes().size() == 1);
    REQUIRE(r.drawing.redo());
    REQUIRE(r.drawing.strokes().size() == 2);
}

TEST_CASE("ShapeTool events without a press are ignored", "[shapes]")
{
    Drawing drawing;
    Brush brush;
    ToolContext ctx{drawing, brush, 1.0f};
    LineTool line;
    const PointerInfo info;
    line.pointerMove(ctx, Point{50, 50}, info);
    line.pointerUp(ctx, Point{50, 50}, info);
    line.cancel(ctx);
    REQUIRE(drawing.strokes().empty());
    REQUIRE(line.preview() == nullptr);
}

TEST_CASE("ToolSet has a tool for every id and sums the preview revisions", "[shapes][app]")
{
    ToolSet set;
    REQUIRE(&set.get(ToolId::Line) != &set.get(ToolId::Rect));
    REQUIRE(&set.get(ToolId::Rect) != &set.get(ToolId::Ellipse));
    REQUIRE(&set.get(ToolId::Pen) != &set.get(ToolId::Line));

    Drawing drawing;
    Brush brush;
    ToolContext ctx{drawing, brush, 1.0f};
    const PointerInfo info;
    const unsigned before = set.previewRevision();
    set.get(ToolId::Rect).pointerDown(ctx, Point{0, 0}, info);
    set.get(ToolId::Rect).pointerMove(ctx, Point{30, 30}, info);
    REQUIRE(set.previewRevision() != before);
    set.get(ToolId::Rect).cancel(ctx);
}
