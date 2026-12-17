// Box shapes that stay editable until committed: handles, move, commit and drop.
// Headers: core/tools/box_shape_tool.hpp, box_handles.hpp, box_shape_paint.hpp,
// staged_edit.hpp, overlay.hpp. Uses ShapeRig's helpers from shapes.inc.

namespace
{
constexpr Rgba8 kStageInk{20, 20, 20, 255};
constexpr Rgba8 kStageFill{200, 30, 30, 255};

// A 300 x 300 picture and the pieces of a ToolContext, to drive a tool by hand.
struct StageRig
{
    Artwork art{300, 300};
    Brush brush;
    ColorState colors;
    float pxScale = 1.0f;
    bool smooth = false;
    ShapeOptions shapes{ShapeKind::Rectangle, true, false};

    StageRig()
    {
        brush.width = 1.0f;
        colors.color1 = kStageInk;
        colors.color2 = kStageFill;
    }
    ToolContext ctx()
    {
        ToolContext c{art, brush, pxScale, smooth, colors.color1, colors.color2};
        c.shapes = shapes;
        return c;
    }
    const Bitmap& bitmap() const { return art.bitmap(); }

    void down(Tool& t, Point p, bool shift = false, bool alt = false)
    {
        ToolContext c = ctx();
        t.pointerDown(c, p, withMods(shift, alt));
    }
    void move(Tool& t, Point p, bool shift = false, bool alt = false)
    {
        ToolContext c = ctx();
        t.pointerMove(c, p, withMods(shift, alt));
    }
    void up(Tool& t, Point p, bool shift = false, bool alt = false)
    {
        ToolContext c = ctx();
        t.pointerUp(c, p, withMods(shift, alt));
    }
    void hover(Tool& t, Point p, bool shift = false)
    {
        ToolContext c = ctx();
        t.hover(c, p, withMods(shift, false));
    }
    void click(Tool& t, Point p)
    {
        down(t, p);
        up(t, p);
    }
    void dragPath(Tool& t, Point from, Point to, bool shift = false, bool alt = false)
    {
        down(t, from, shift, alt);
        move(t, to, shift, alt);
        up(t, to, shift, alt);
    }
    void finish(Tool& t)
    {
        ToolContext c = ctx();
        t.deactivate(c);
    }
    bool key(Tool& t, ToolKey k)
    {
        ToolContext c = ctx();
        return t.onKey(c, ToolKeyEvent{k, PointerMods{}});
    }
    ToolOverlay overlayOf(Tool& t)
    {
        ToolOverlay o;
        ToolContext c = ctx();
        t.overlay(c, o);
        return o;
    }
};

// What dragging the box [x0,x1) x [y0,y1) straight out and settling it paints.
Bitmap directBox(const ShapeOptions& opts, int x0, int y0, int x1, int y1, bool smooth = false)
{
    StageRig r;
    r.shapes = opts;
    r.smooth = smooth;
    BoxShapeTool tool;
    r.dragPath(tool, Point{static_cast<float>(x0) + 0.5f, static_cast<float>(y0) + 0.5f},
               Point{static_cast<float>(x1) - 0.5f, static_cast<float>(y1) - 0.5f});
    r.finish(tool);
    return r.bitmap();
}

bool hasHandleAt(const ToolOverlay& o, float x, float y)
{
    for (const OverlayItem& it : o.items)
        if (it.kind == OverlayKind::Handle && it.a.x == x && it.a.y == y)
            return true;
    return false;
}
} // namespace

TEST_CASE("ToolOverlay compares item by item and knows its bounds", "[overlay][stage]")
{
    ToolOverlay a, b;
    REQUIRE(a == b);
    REQUIRE_FALSE(a.bounds().has_value());
    a.dashedRect(Point{10, 20}, Point{50, 40});
    a.handle(Point{70, 5});
    REQUIRE_FALSE(a == b);
    b.dashedRect(Point{10, 20}, Point{50, 40});
    b.handle(Point{70, 5});
    REQUIRE(a == b);
    b.items.back().a.x = 71;
    REQUIRE_FALSE(a == b);
    const std::optional<OverlayBounds> found = a.bounds();
    REQUIRE(found.has_value());
    const OverlayBounds box = found.value_or(OverlayBounds{});
    REQUIRE(box.x0 == 10);
    REQUIRE(box.y0 == 5);
    REQUIRE(box.x1 == 70);
    REQUIRE(box.y1 == 40);
}

TEST_CASE("A box shape stays editable after the release, with eight handles", "[stage][box]")
{
    StageRig r;
    BoxShapeTool tool;
    r.dragPath(tool, Point{20.5f, 20.5f}, Point{79.5f, 59.5f});
    REQUIRE(tool.hasPending());
    REQUIRE(r.art.editOpen());
    REQUIRE_FALSE(r.art.canUndo()); // not a step yet
    REQUIRE_FALSE(isBlank(r.bitmap()));

    const ToolOverlay o = r.overlayOf(tool);
    REQUIRE(o.items.size() == 9);
    REQUIRE(o.items[0].kind == OverlayKind::DashedRect);
    REQUIRE(o.items[0].a.x == 20);
    REQUIRE(o.items[0].a.y == 20);
    REQUIRE(o.items[0].b.x == 80);
    REQUIRE(o.items[0].b.y == 60);
    for (const auto& [x, y] : std::vector<std::pair<float, float>>{{20.0f, 20.0f}, {50.0f, 20.0f}, {80.0f, 20.0f}, {20.0f, 40.0f}, {80.0f, 40.0f}, {20.0f, 60.0f}, {50.0f, 60.0f}, {80.0f, 60.0f}})
        REQUIRE(hasHandleAt(o, x, y));
}

TEST_CASE("Settling a box shape is one undo step, and the handles go away", "[stage][box]")
{
    StageRig r;
    BoxShapeTool tool;
    r.dragPath(tool, Point{20.5f, 20.5f}, Point{79.5f, 59.5f});
    r.finish(tool);
    REQUIRE_FALSE(tool.hasPending());
    REQUIRE(r.overlayOf(tool).empty());
    REQUIRE_FALSE(r.art.editOpen());
    REQUIRE(r.art.history().undoSteps() == 1);
    REQUIRE(r.art.undo());
    REQUIRE(isBlank(r.bitmap()));
}

TEST_CASE("A press away from the shape settles it and starts the next one", "[stage][box]")
{
    StageRig r;
    BoxShapeTool tool;
    r.dragPath(tool, Point{20.5f, 20.5f}, Point{79.5f, 59.5f});
    const Bitmap first = r.bitmap();
    r.dragPath(tool, Point{150.5f, 150.5f}, Point{219.5f, 199.5f});
    REQUIRE(r.art.history().undoSteps() == 1); // the first is a step, the second is still editable
    REQUIRE(tool.hasPending());
    r.finish(tool);
    REQUIRE(r.art.history().undoSteps() == 2);
    REQUIRE(r.art.undo());
    REQUIRE(r.bitmap() == first);
}

TEST_CASE("A click away from the shape settles it and draws nothing more", "[stage][box]")
{
    StageRig r;
    BoxShapeTool tool;
    r.dragPath(tool, Point{20.5f, 20.5f}, Point{79.5f, 59.5f});
    r.click(tool, Point{200.5f, 200.5f});
    REQUIRE_FALSE(tool.hasPending());
    REQUIRE_FALSE(r.art.editOpen());
    REQUIRE(r.art.history().undoSteps() == 1);
}

TEST_CASE("Dragging a side handle gives exactly the shape drawn there from the start", "[stage][box]")
{
    for (const bool smooth : {false, true})
        for (const ShapeKind kind : {ShapeKind::Rectangle, ShapeKind::Oval, ShapeKind::FivePointStar, ShapeKind::Heart})
        {
            StageRig r;
            r.smooth = smooth;
            r.shapes = ShapeOptions{kind, true, true};
            BoxShapeTool tool;
            r.dragPath(tool, Point{20.5f, 20.5f}, Point{79.5f, 59.5f});
            r.dragPath(tool, Point{80.0f, 40.0f}, Point{100.0f, 40.0f}); // the right handle, 20 pixels out
            r.finish(tool);
            REQUIRE(r.bitmap() == directBox(r.shapes, 20, 20, 100, 60, smooth));
        }
}

TEST_CASE("Dragging a corner handle moves two sides", "[stage][box]")
{
    StageRig r;
    BoxShapeTool tool;
    r.dragPath(tool, Point{20.5f, 20.5f}, Point{79.5f, 59.5f});
    r.dragPath(tool, Point{20.0f, 20.0f}, Point{10.0f, 5.0f}); // the top left handle
    r.finish(tool);
    REQUIRE(r.bitmap() == directBox(r.shapes, 10, 5, 80, 60));
}

TEST_CASE("Dragging a handle past the opposite side flips the box", "[stage][box]")
{
    StageRig r;
    r.shapes = ShapeOptions{ShapeKind::Oval, true, true};
    BoxShapeTool tool;
    r.dragPath(tool, Point{20.5f, 20.5f}, Point{79.5f, 59.5f});
    r.dragPath(tool, Point{20.0f, 40.0f}, Point{120.0f, 40.0f}); // the left handle, over the right side
    r.finish(tool);
    REQUIRE(r.bitmap() == directBox(r.shapes, 80, 20, 120, 60));
}

TEST_CASE("A handle does not jump to the pointer when it is taken off center", "[stage][box]")
{
    StageRig r;
    BoxShapeTool tool;
    r.dragPath(tool, Point{20.5f, 20.5f}, Point{79.5f, 59.5f});
    r.dragPath(tool, Point{82.0f, 41.0f}, Point{102.0f, 41.0f}); // 2 pixels beside the handle, moved 20
    r.finish(tool);
    REQUIRE(r.bitmap() == directBox(r.shapes, 20, 20, 100, 60));
}

TEST_CASE("A shape never shrinks below one pixel", "[stage][box]")
{
    StageRig r;
    BoxShapeTool tool;
    r.dragPath(tool, Point{20.5f, 20.5f}, Point{79.5f, 59.5f});
    r.dragPath(tool, Point{80.0f, 40.0f}, Point{20.0f, 40.0f}); // right handle onto the left side
    const ToolOverlay o = r.overlayOf(tool);
    REQUIRE(o.items[0].b.x - o.items[0].a.x == 1);
    REQUIRE(tool.hasPending());
}

TEST_CASE("Dragging inside the shape moves it, and leaves no ghost behind", "[stage][box]")
{
    StageRig r;
    r.shapes = ShapeOptions{ShapeKind::Rectangle, true, true};
    // Something to draw over, so the restore is seen.
    r.art.beginEdit();
    paintRect(r.art, IRect{0, 30, 300, 50}, Rgba8{0, 120, 255, 255});
    r.art.commitEdit();
    const Bitmap under = r.bitmap();

    BoxShapeTool tool;
    r.dragPath(tool, Point{20.5f, 20.5f}, Point{79.5f, 59.5f});
    r.dragPath(tool, Point{50.0f, 40.0f}, Point{60.0f, 50.0f}); // inside, away from every handle
    r.finish(tool);

    StageRig direct;
    direct.shapes = r.shapes;
    direct.art.beginEdit();
    paintRect(direct.art, IRect{0, 30, 300, 50}, Rgba8{0, 120, 255, 255});
    direct.art.commitEdit();
    BoxShapeTool other;
    direct.dragPath(other, Point{30.5f, 30.5f}, Point{89.5f, 69.5f});
    direct.finish(other);
    REQUIRE(r.bitmap() == direct.bitmap());
    REQUIRE_FALSE(r.bitmap() == under);
    REQUIRE(r.art.history().undoSteps() == 2);
}

TEST_CASE("The handle reach is in screen units: zoomed in, it is smaller", "[stage][box]")
{
    // Press 5 document units left of the top left handle.
    StageRig near;
    near.pxScale = 1.0f; // 5 units = 5 screen units: inside the reach of 6
    BoxShapeTool a;
    near.dragPath(a, Point{20.5f, 20.5f}, Point{79.5f, 59.5f});
    near.dragPath(a, Point{15.0f, 20.0f}, Point{25.0f, 20.0f});
    REQUIRE(a.hasPending()); // it was the handle: the same shape, resized
    REQUIRE(near.overlayOf(a).items[0].a.x == 30); // the handle (at 20) went 10 to the right

    StageRig far;
    far.pxScale = 4.0f; // 5 units = 20 screen units: out of reach
    BoxShapeTool b;
    far.dragPath(b, Point{20.5f, 20.5f}, Point{79.5f, 59.5f});
    far.dragPath(b, Point{15.0f, 20.0f}, Point{25.0f, 20.0f});
    // A press outside settled the first shape; the flat drag after it made no new one.
    REQUIRE(far.art.history().undoSteps() == 1);
    REQUIRE_FALSE(b.hasPending());
}

TEST_CASE("Escape drops the shape, Enter settles it", "[stage][box]")
{
    StageRig r;
    BoxShapeTool tool;
    REQUIRE_FALSE(r.key(tool, ToolKey::Escape)); // nothing to drop
    r.dragPath(tool, Point{20.5f, 20.5f}, Point{79.5f, 59.5f});
    const unsigned rev = r.art.revision();
    REQUIRE(rev != 0);
    REQUIRE(r.key(tool, ToolKey::Escape));
    REQUIRE(isBlank(r.bitmap()));
    REQUIRE_FALSE(r.art.editOpen());
    REQUIRE_FALSE(r.art.canUndo());
    REQUIRE_FALSE(tool.hasPending());

    r.dragPath(tool, Point{20.5f, 20.5f}, Point{79.5f, 59.5f});
    REQUIRE(r.key(tool, ToolKey::Enter));
    REQUIRE_FALSE(tool.hasPending());
    REQUIRE(r.art.history().undoSteps() == 1);
}

TEST_CASE("Cancelling a handle drag puts the shape back where it was", "[stage][box]")
{
    StageRig r;
    BoxShapeTool tool;
    r.dragPath(tool, Point{20.5f, 20.5f}, Point{79.5f, 59.5f});
    const Bitmap before = r.bitmap();
    r.down(tool, Point{80.0f, 40.0f});
    r.move(tool, Point{150.0f, 40.0f});
    REQUIRE_FALSE(r.bitmap() == before);
    ToolContext c = r.ctx();
    tool.cancel(c);
    REQUIRE(r.bitmap() == before);
    REQUIRE(tool.hasPending());
}

TEST_CASE("A click or a tiny drag is not a shape and not an edit", "[stage][box]")
{
    StageRig r;
    BoxShapeTool tool;
    r.click(tool, Point{50.5f, 50.5f});
    REQUIRE_FALSE(tool.hasPending());
    REQUIRE_FALSE(r.art.editOpen());
    REQUIRE(isBlank(r.bitmap()));
    r.dragPath(tool, Point{50.5f, 50.5f}, Point{52.5f, 52.5f}); // under the minimum drag
    REQUIRE_FALSE(r.art.editOpen());
    REQUIRE_FALSE(r.art.canUndo());
}

TEST_CASE("A shape whose picture was replaced does nothing more", "[stage][box]")
{
    StageRig r;
    BoxShapeTool tool;
    r.dragPath(tool, Point{20.5f, 20.5f}, Point{79.5f, 59.5f});
    r.art.setBitmap(Bitmap(120, 120, kPageColor)); // New or Open under the tool
    REQUIRE_FALSE(tool.hasPending());
    REQUIRE(r.overlayOf(tool).empty());
    r.move(tool, Point{100.5f, 100.5f});
    r.up(tool, Point{100.5f, 100.5f});
    r.finish(tool);
    REQUIRE(isBlank(r.bitmap()));
    REQUIRE_FALSE(r.art.editOpen());
    // And it is ready for a new shape on the new picture.
    r.dragPath(tool, Point{10.5f, 10.5f}, Point{60.5f, 60.5f});
    r.finish(tool);
    REQUIRE_FALSE(isBlank(r.bitmap()));
}

TEST_CASE("Clear in the middle of editing a shape keeps the tool out of the way", "[stage][box]")
{
    StageRig r;
    BoxShapeTool tool;
    r.dragPath(tool, Point{20.5f, 20.5f}, Point{79.5f, 59.5f});
    r.art.clear(); // commits the shape, then clears
    REQUIRE(isBlank(r.bitmap()));
    r.move(tool, Point{100.5f, 100.5f});
    r.up(tool, Point{100.5f, 100.5f});
    REQUIRE(isBlank(r.bitmap()));
    REQUIRE_FALSE(r.art.editOpen());
}

TEST_CASE("A translucent box shape is one coat while it is adjusted", "[stage][box]")
{
    StageRig r;
    r.brush.setOpacity(0.5f);
    r.brush.width = 3.0f;
    BoxShapeTool tool;
    r.dragPath(tool, Point{20.5f, 20.5f}, Point{79.5f, 59.5f});
    for (int i = 0; i < 5; ++i)
        r.dragPath(tool, Point{80.0f, 40.0f}, Point{80.0f, 40.0f}); // taken and put back
    r.finish(tool);
    StageRig once;
    once.brush = r.brush;
    BoxShapeTool other;
    once.dragPath(other, Point{20.5f, 20.5f}, Point{79.5f, 59.5f});
    once.finish(other);
    REQUIRE(r.bitmap() == once.bitmap());
}
