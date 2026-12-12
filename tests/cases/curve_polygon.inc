// The Curve and Polygon tools, Tool::hover, and what AppState does about a tool's
// pending work (undo, guard, New, Clear, save). Uses StageRig from staged_shapes.inc.

TEST_CASE("Curve: the dragged line is a hard line until it is bent", "[curve][stage]")
{
    StageRig r;
    CurveTool tool;
    r.dragPath(tool, Point{20.5f, 100.5f}, Point{120.5f, 100.5f});
    REQUIRE(tool.hasPending());
    REQUIRE(inkSet(r.bitmap()) == bresenhamSet(Point{20.5f, 100.5f}, Point{120.5f, 100.5f}));
    REQUIRE_FALSE(r.art.canUndo());
}

TEST_CASE("Curve: Shift snaps the line to 45 degrees", "[curve][stage]")
{
    StageRig r;
    CurveTool tool;
    r.dragPath(tool, Point{20.5f, 100.5f}, Point{120.5f, 108.5f}, true);
    const IRect box = inkBox(r.bitmap());
    REQUIRE(box.height() == 1);
    REQUIRE(box.width() == 101);
}

TEST_CASE("Curve: a click makes no line and no edit", "[curve][stage]")
{
    StageRig r;
    CurveTool tool;
    r.click(tool, Point{50.5f, 50.5f});
    REQUIRE_FALSE(tool.hasPending());
    REQUIRE_FALSE(r.art.editOpen());
    REQUIRE(isBlank(r.bitmap()));
}

TEST_CASE("Curve: the first drag bends the line toward the pointer", "[curve][stage]")
{
    StageRig r;
    CurveTool tool;
    r.dragPath(tool, Point{20.5f, 100.5f}, Point{120.5f, 100.5f});
    r.down(tool, Point{70.5f, 40.5f});
    r.move(tool, Point{70.5f, 40.5f});
    // A quadratic curve peaks halfway between the line and its control point: y = 70.5.
    bool nearPeak = false;
    for (int y = 68; y <= 73; ++y)
        nearPeak = nearPeak || r.bitmap().at(70, y) == kStageInk;
    REQUIRE(nearPeak);
    REQUIRE_FALSE(r.bitmap().at(70, 100) == kStageInk); // the straight line is gone
    r.up(tool, Point{70.5f, 40.5f});
    REQUIRE(tool.hasPending()); // one more bend is allowed
    REQUIRE(r.bitmap().at(20, 100) == kStageInk); // the ends stay put
    REQUIRE(r.bitmap().at(120, 100) == kStageInk);
}

TEST_CASE("Curve: the second bend ends it, as one undo step", "[curve][stage]")
{
    StageRig r;
    CurveTool tool;
    r.dragPath(tool, Point{20.5f, 100.5f}, Point{120.5f, 100.5f});
    r.dragPath(tool, Point{70.5f, 40.5f}, Point{70.5f, 40.5f});
    r.dragPath(tool, Point{100.5f, 160.5f}, Point{100.5f, 160.5f});
    REQUIRE_FALSE(tool.hasPending());
    REQUIRE_FALSE(r.art.editOpen());
    REQUIRE(r.art.history().undoSteps() == 1);
    REQUIRE(r.art.undo());
    REQUIRE(isBlank(r.bitmap()));
}

TEST_CASE("Curve: Enter ends it after one bend, Escape drops it", "[curve][stage]")
{
    StageRig r;
    CurveTool tool;
    r.dragPath(tool, Point{20.5f, 100.5f}, Point{120.5f, 100.5f});
    r.dragPath(tool, Point{70.5f, 40.5f}, Point{70.5f, 40.5f});
    const Bitmap bent = r.bitmap();
    REQUIRE(r.key(tool, ToolKey::Enter));
    REQUIRE(r.bitmap() == bent);
    REQUIRE(r.art.history().undoSteps() == 1);

    r.dragPath(tool, Point{20.5f, 200.5f}, Point{120.5f, 200.5f});
    REQUIRE(r.key(tool, ToolKey::Escape));
    REQUIRE(r.bitmap() == bent);
    REQUIRE_FALSE(r.art.editOpen());
}

TEST_CASE("Curve: choosing another tool keeps the curve as it is", "[curve][stage]")
{
    StageRig r;
    CurveTool tool;
    r.dragPath(tool, Point{20.5f, 100.5f}, Point{120.5f, 100.5f});
    r.down(tool, Point{70.5f, 40.5f}); // in the middle of a bend
    r.move(tool, Point{70.5f, 40.5f});
    const Bitmap shown = r.bitmap();
    r.finish(tool);
    REQUIRE(r.bitmap() == shown);
    REQUIRE(r.art.history().undoSteps() == 1);
    REQUIRE_FALSE(tool.hasPending());
}

TEST_CASE("Curve: cancelling a bend goes back to the line before it", "[curve][stage]")
{
    StageRig r;
    CurveTool tool;
    r.dragPath(tool, Point{20.5f, 100.5f}, Point{120.5f, 100.5f});
    const Bitmap line = r.bitmap();
    r.down(tool, Point{70.5f, 40.5f});
    r.move(tool, Point{80.5f, 30.5f});
    ToolContext c = r.ctx();
    tool.cancel(c);
    REQUIRE(r.bitmap() == line);
    REQUIRE(tool.hasPending());
}

TEST_CASE("Curve: smooth edges soften it, a fill option does not matter", "[curve][stage]")
{
    StageRig r;
    r.smooth = true;
    r.shapes = ShapeOptions{ShapeKind::Rectangle, false, true};
    CurveTool tool;
    r.dragPath(tool, Point{20.5f, 100.5f}, Point{120.5f, 100.5f});
    r.dragPath(tool, Point{70.5f, 40.5f}, Point{70.5f, 40.5f});
    r.finish(tool);
    REQUIRE_FALSE(isBlank(r.bitmap()));
    for (int y = 0; y < r.bitmap().height(); ++y)
        for (int x = 0; x < r.bitmap().width(); ++x)
            REQUIRE_FALSE(r.bitmap().at(x, y) == kStageFill);
}

namespace
{
const Point kTriA{50.5f, 50.5f}, kTriB{150.5f, 50.5f}, kTriC{100.5f, 150.5f};

void clickTriangle(StageRig& r, Tool& tool)
{
    r.click(tool, kTriA);
    r.hover(tool, kTriB);
    r.click(tool, kTriB);
    r.hover(tool, kTriC);
    r.click(tool, kTriC);
}
} // namespace

TEST_CASE("Polygon: a double click closes it, filled and outlined, in one undo step", "[polygon][stage]")
{
    StageRig r;
    r.shapes = ShapeOptions{ShapeKind::Rectangle, true, true};
    PolygonTool tool;
    clickTriangle(r, tool);
    REQUIRE(tool.hasPending());
    r.click(tool, kTriC); // the second click of the double click: same pixel, no new corner
    ToolContext c = r.ctx();
    tool.onDoubleClick(c, kTriC, PointerInfo{});
    REQUIRE_FALSE(tool.hasPending());
    REQUIRE(r.art.history().undoSteps() == 1);
    REQUIRE(r.bitmap().at(100, 50) == kStageInk);     // on a side
    REQUIRE(r.bitmap().at(100, 80) == kStageFill);    // inside
    REQUIRE(r.bitmap().at(10, 10) == kPageColor);     // outside
    REQUIRE(r.bitmap().at(100, 140) == kStageFill);   // near the bottom corner, still inside
}

TEST_CASE("Polygon: Enter, a click on the first corner and a double click close it the same way", "[polygon][stage]")
{
    StageRig byEnter;
    PolygonTool a;
    clickTriangle(byEnter, a);
    REQUIRE(byEnter.key(a, ToolKey::Enter));

    StageRig byFirst;
    PolygonTool b;
    clickTriangle(byFirst, b);
    byFirst.click(b, Point{52.5f, 52.0f}); // within a few pixels of the first corner
    REQUIRE_FALSE(b.hasPending());

    StageRig byDouble;
    PolygonTool d;
    clickTriangle(byDouble, d);
    ToolContext c = byDouble.ctx();
    d.onDoubleClick(c, kTriC, PointerInfo{});

    REQUIRE(byEnter.bitmap() == byFirst.bitmap());
    REQUIRE(byEnter.bitmap() == byDouble.bitmap());
    REQUIRE_FALSE(isBlank(byEnter.bitmap()));
    REQUIRE(byEnter.art.history().undoSteps() == 1);
}

TEST_CASE("Polygon: the first side can be dragged out", "[polygon][stage]")
{
    StageRig r;
    PolygonTool tool;
    r.dragPath(tool, kTriA, kTriB);
    r.click(tool, kTriC);
    r.key(tool, ToolKey::Enter);
    StageRig clicked;
    PolygonTool other;
    clickTriangle(clicked, other);
    clicked.key(other, ToolKey::Enter);
    REQUIRE(r.bitmap() == clicked.bitmap());
}

TEST_CASE("Polygon: a rubber band follows the pointer and leaves no ghost", "[polygon][stage]")
{
    StageRig r;
    PolygonTool tool;
    r.click(tool, kTriA);
    r.hover(tool, Point{150.5f, 50.5f});
    const Bitmap there = r.bitmap();
    REQUIRE(r.bitmap().at(100, 50) == kStageInk);
    r.hover(tool, Point{50.5f, 150.5f});
    REQUIRE_FALSE(r.bitmap().at(100, 50) == kStageInk);
    REQUIRE(r.bitmap().at(50, 100) == kStageInk);
    r.hover(tool, Point{150.5f, 50.5f});
    REQUIRE(r.bitmap() == there);
    REQUIRE(r.art.history().undoSteps() == 0); // nothing is a step yet
}

TEST_CASE("Polygon: Shift snaps the side being placed", "[polygon][stage]")
{
    StageRig r;
    PolygonTool tool;
    r.click(tool, kTriA);
    r.hover(tool, Point{150.5f, 58.5f}, true);
    const IRect box = inkBox(r.bitmap());
    REQUIRE(box.height() == 1);
    REQUIRE(box.width() == 101);
}

TEST_CASE("Polygon: Escape drops everything, Backspace takes one corner back", "[polygon][stage]")
{
    StageRig r;
    PolygonTool tool;
    REQUIRE_FALSE(r.key(tool, ToolKey::Escape));
    clickTriangle(r, tool);
    REQUIRE(r.key(tool, ToolKey::Escape));
    REQUIRE(isBlank(r.bitmap()));
    REQUIRE_FALSE(r.art.editOpen());
    REQUIRE_FALSE(tool.hasPending());

    clickTriangle(r, tool);
    REQUIRE(r.key(tool, ToolKey::Backspace));
    REQUIRE(r.key(tool, ToolKey::Enter)); // two corners left: an open line
    REQUIRE(inkSet(r.bitmap()) == bresenhamSet(kTriA, kTriB));
    REQUIRE(r.art.history().undoSteps() == 1);
}

TEST_CASE("Polygon: choosing another tool closes it (an open line when it has two corners)", "[polygon][stage]")
{
    StageRig three;
    PolygonTool a;
    clickTriangle(three, a);
    three.finish(a);
    StageRig closed;
    PolygonTool b;
    clickTriangle(closed, b);
    closed.key(b, ToolKey::Enter);
    REQUIRE(three.bitmap() == closed.bitmap());

    StageRig two;
    PolygonTool c;
    two.click(c, kTriA);
    two.click(c, kTriB);
    two.finish(c);
    REQUIRE(inkSet(two.bitmap()) == bresenhamSet(kTriA, kTriB));
    REQUIRE_FALSE(two.art.editOpen());
}

TEST_CASE("Polygon: a handle marks the first corner once it can be closed on", "[polygon][stage]")
{
    StageRig r;
    PolygonTool tool;
    r.click(tool, kTriA);
    r.click(tool, kTriB);
    REQUIRE(r.overlayOf(tool).empty());
    r.click(tool, kTriC);
    const ToolOverlay o = r.overlayOf(tool);
    REQUIRE(o.items.size() == 1);
    REQUIRE(hasHandleAt(o, 50.5f, 50.5f));
}

TEST_CASE("Polygon: outline only, fill only, and smooth edges", "[polygon][stage]")
{
    StageRig outlined;
    PolygonTool a;
    clickTriangle(outlined, a);
    outlined.key(a, ToolKey::Enter);
    REQUIRE(outlined.bitmap().at(100, 80) == kPageColor); // hollow

    StageRig filled;
    filled.shapes = ShapeOptions{ShapeKind::Rectangle, false, true};
    PolygonTool b;
    clickTriangle(filled, b);
    filled.key(b, ToolKey::Enter);
    REQUIRE(filled.bitmap().at(100, 80) == kStageFill);
    REQUIRE(filled.bitmap().at(100, 50) == kStageFill); // its edge is in the fill color

    StageRig soft;
    soft.smooth = true;
    PolygonTool c;
    clickTriangle(soft, c);
    soft.key(c, ToolKey::Enter);
    REQUIRE_FALSE(soft.bitmap() == outlined.bitmap());
}

TEST_CASE("Polygon: a replaced picture ends it quietly", "[polygon][stage]")
{
    StageRig r;
    PolygonTool tool;
    r.click(tool, kTriA);
    r.click(tool, kTriB);
    r.art.setBitmap(Bitmap(80, 80, kPageColor));
    REQUIRE_FALSE(tool.hasPending());
    r.hover(tool, Point{40.5f, 40.5f});
    r.finish(tool);
    REQUIRE(isBlank(r.bitmap()));
    REQUIRE_FALSE(r.art.editOpen());
}

// ---- what AppState does about pending work ----

namespace
{
// A state with the Shape tool selected and a rectangle staged on it.
void stageRectOn(AppState& s)
{
    s.selectTool(ToolId::Shape);
    ToolContext c = s.toolContext();
    Tool& t = s.currentTool();
    t.pointerDown(c, Point{20.5f, 20.5f}, PointerInfo{});
    t.pointerMove(c, Point{79.5f, 59.5f}, PointerInfo{});
    t.pointerUp(c, Point{79.5f, 59.5f}, PointerInfo{});
}
} // namespace

TEST_CASE("AppState: Undo first drops what the tool still holds", "[stage][app]")
{
    AppState s;
    drawOneStroke(s);
    const Bitmap withDot = s.artwork.bitmap();
    stageRectOn(s);
    REQUIRE(s.currentTool().hasPending());
    REQUIRE_FALSE(s.artwork.canUndo());
    REQUIRE(s.canUndo());
    REQUIRE_FALSE(s.canRedo());
    REQUIRE(s.undo());
    REQUIRE(s.artwork.bitmap() == withDot);
    REQUIRE_FALSE(s.currentTool().hasPending());
    REQUIRE(s.canUndo()); // the stroke is still there to undo
    REQUIRE(s.undo());
    REQUIRE(isBlank(s.artwork.bitmap()));
}

TEST_CASE("AppState: leaving the tool settles the shape", "[stage][app]")
{
    AppState s;
    stageRectOn(s);
    s.selectTool(ToolId::Pen);
    REQUIRE_FALSE(s.artwork.editOpen());
    REQUIRE(s.artwork.history().undoSteps() == 1);
}

TEST_CASE("AppState: asking to save counts a shape still being edited", "[stage][app]")
{
    AppState s;
    stageRectOn(s);
    bool ran = false;
    s.guard([&ran] { ran = true; });
    REQUIRE_FALSE(ran);
    REQUIRE(s.askingToSave());
    REQUIRE_FALSE(s.currentTool().hasPending());
    REQUIRE(s.artwork.history().undoSteps() == 1);
    s.cancelPending();
}

TEST_CASE("AppState: a new document settles the tool first and the tool leaves it alone", "[stage][app]")
{
    AppState s;
    stageRectOn(s);
    REQUIRE(s.newDocument(120, 90));
    REQUIRE_FALSE(s.currentTool().hasPending());
    ToolContext c = s.toolContext();
    s.currentTool().pointerMove(c, Point{50.5f, 50.5f}, PointerInfo{});
    s.currentTool().pointerUp(c, Point{50.5f, 50.5f}, PointerInfo{});
    REQUIRE(isBlank(s.artwork.bitmap()));
    REQUIRE_FALSE(s.artwork.editOpen());
}

TEST_CASE("AppState: Clear Canvas settles the shape, then clears as its own step", "[stage][app]")
{
    AppState s;
    stageRectOn(s);
    s.clearCanvas();
    REQUIRE(isBlank(s.artwork.bitmap()));
    REQUIRE(s.artwork.history().undoSteps() == 2);
    REQUIRE(s.undo()); // the clear
    REQUIRE_FALSE(isBlank(s.artwork.bitmap())); // the shape was kept
}

TEST_CASE("AppState: saving writes the finished shape and leaves the document clean", "[stage][app]")
{
    AppState s;
    s.ports.useImageCodec(&testCodec());
    stageRectOn(s);
    const std::string path = tempPath("litepaint_staged_save.png");
    REQUIRE(s.saveFile(path));
    REQUIRE_FALSE(s.currentTool().hasPending());
    REQUIRE(s.artwork.history().undoSteps() == 1);
    REQUIRE_FALSE(s.dirty());
    std::filesystem::remove(path);
}

TEST_CASE("The new tools have letters, names and a place in the toolbox", "[stage][registry]")
{
    REQUIRE(toolKey(ToolId::Curve) == 'U');
    REQUIRE(toolKey(ToolId::Polygon) == 'G');
    REQUIRE(std::string(toolName(ToolId::Curve)) == "Curve");
    REQUIRE(std::string(toolName(ToolId::Polygon)) == "Polygon");
    AppState s;
    s.selectTool(ToolId::Curve);
    REQUIRE(s.activeTool == ToolId::Curve);
    s.selectTool(ToolId::Polygon);
    REQUIRE(s.previousTool == ToolId::Curve);
    REQUIRE(s.currentTool().usesColor());
}
