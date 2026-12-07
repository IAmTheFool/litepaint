// Tool interface, PenTool, ToolSet and the tool fields of AppState.
// Headers: core/tools/tool.hpp, pen_tool.hpp, tool_set.hpp, state/app_state.hpp.

namespace
{
// The context the canvas would build: a drawing, a brush and a zoom.
struct ToolRig
{
    Drawing drawing;
    Brush brush;
    float pxScale = 1.0f;
    PenTool pen;
    PointerInfo info;

    ToolContext ctx() { return ToolContext{drawing, brush, pxScale}; }
    void down(Point p) { ToolContext c = ctx(); pen.pointerDown(c, p, info); }
    void move(Point p) { ToolContext c = ctx(); pen.pointerMove(c, p, info); }
    void up(Point p) { ToolContext c = ctx(); pen.pointerUp(c, p, info); }
    void cancel() { ToolContext c = ctx(); pen.cancel(c); }
};
} // namespace

TEST_CASE("PenTool draws one stroke from press, move and release", "[tools]")
{
    ToolRig r;
    r.brush.color = Rgba8{255, 0, 0, 255};
    r.brush.width = 8.0f;
    r.down({10, 10});
    REQUIRE(r.drawing.strokeOpen());
    r.move({20, 30});
    r.up({20, 30});
    REQUIRE_FALSE(r.drawing.strokeOpen());
    REQUIRE(r.drawing.strokes().size() == 1);
    const Stroke& s = r.drawing.strokes()[0];
    REQUIRE(s.pts.size() == 2);
    REQUIRE(s.pts[0].x == 10.0f);
    REQUIRE(s.pts[1].y == 30.0f);
    REQUIRE(s.color == Rgba8{255, 0, 0, 255});
    REQUIRE(s.width == 8.0f);
}

TEST_CASE("PenTool click without moving makes a one-point stroke", "[tools]")
{
    ToolRig r;
    r.down({5, 6});
    r.up({5, 6});
    REQUIRE(r.drawing.strokes().size() == 1);
    REQUIRE(r.drawing.strokes()[0].pts.size() == 1);
}

TEST_CASE("PenTool spacing is in screen units, so it follows the zoom", "[tools]")
{
    ToolRig r;
    r.pxScale = 1.0f; // minimum spacing 1.5 document units
    r.down({0, 0});
    r.move({1, 0}); // too close
    r.move({2, 0}); // far enough
    r.up({2, 0});
    REQUIRE(r.drawing.strokes()[0].pts.size() == 2);

    ToolRig z;
    z.pxScale = 4.0f; // zoomed in: minimum spacing 0.375 document units
    z.down({0, 0});
    z.move({1, 0});
    z.up({1, 0});
    REQUIRE(z.drawing.strokes()[0].pts.size() == 2);
}

TEST_CASE("PenTool uses the brush as it was at press time", "[tools]")
{
    ToolRig r;
    r.brush.width = 2.0f;
    r.down({0, 0});
    r.brush.width = 20.0f;
    r.brush.color = Rgba8{0, 255, 0, 255};
    r.move({10, 10});
    r.up({10, 10});
    REQUIRE(r.drawing.strokes()[0].width == 2.0f);
    REQUIRE(r.drawing.strokes()[0].color == Rgba8{20, 20, 20, 255});
}

TEST_CASE("PenTool cancel keeps the stroke and closes it", "[tools]")
{
    ToolRig r;
    r.down({0, 0});
    r.move({10, 0});
    r.cancel();
    REQUIRE_FALSE(r.drawing.strokeOpen());
    REQUIRE(r.drawing.strokes().size() == 1);
    REQUIRE(r.drawing.strokes()[0].pts.size() == 2);
    REQUIRE(r.drawing.canUndo());
}

TEST_CASE("PenTool adds nothing after Clear in the middle of a stroke", "[tools]")
{
    ToolRig r;
    r.down({0, 0});
    r.drawing.clear();
    r.move({50, 50});
    r.up({50, 50});
    REQUIRE(r.drawing.strokes().empty());
}

TEST_CASE("PenTool can be driven through the Tool interface", "[tools]")
{
    Drawing drawing;
    Brush brush;
    ToolContext ctx{drawing, brush, 1.0f};
    PenTool pen;
    Tool& tool = pen;
    const PointerInfo info;
    tool.pointerDown(ctx, Point{1, 1}, info);
    tool.pointerMove(ctx, Point{9, 9}, info);
    tool.pointerUp(ctx, Point{9, 9}, info);
    REQUIRE(drawing.strokes().size() == 1);
}

TEST_CASE("PointerInfo defaults to a left-button mouse press", "[tools]")
{
    const PointerInfo info;
    REQUIRE(info.button == PointerButton::Left);
    REQUIRE(info.pressure == 0.5f);
    REQUIRE_FALSE(info.mods.shift);
    REQUIRE_FALSE(info.mods.ctrl);
    REQUIRE_FALSE(info.mods.alt);
    REQUIRE(info.pointerId == 1);
}

TEST_CASE("AppState starts with the pen and its tool", "[tools][app]")
{
    AppState state;
    REQUIRE(state.activeTool == ToolId::Pen);
    REQUIRE(&state.currentTool() == &state.tools.get(ToolId::Pen));
}

TEST_CASE("AppState tool draws into the state's drawing with the state's brush", "[tools][app]")
{
    AppState state;
    state.brush.width = 12.0f;
    ToolContext ctx{state.drawing, state.brush, state.viewport.pxScale()};
    const PointerInfo info;
    state.currentTool().pointerDown(ctx, Point{3, 4}, info);
    state.currentTool().pointerUp(ctx, Point{3, 4}, info);
    REQUIRE(state.drawing.strokes().size() == 1);
    REQUIRE(state.drawing.strokes()[0].width == 12.0f);
}

TEST_CASE("EraserTool draws an erase stroke with the brush width", "[tools]")
{
    Drawing drawing;
    Brush brush;
    brush.color = Rgba8{255, 0, 0, 255}; // the pen colour must not matter
    brush.width = 12.0f;
    ToolContext ctx{drawing, brush, 1.0f};
    EraserTool eraser;
    const PointerInfo info;
    eraser.pointerDown(ctx, Point{0, 0}, info);
    eraser.pointerMove(ctx, Point{10, 0}, info);
    eraser.pointerUp(ctx, Point{10, 0}, info);
    REQUIRE(drawing.strokes().size() == 1);
    const Stroke& s = drawing.strokes()[0];
    REQUIRE(s.mode == StrokeMode::Erase);
    REQUIRE(s.color == kPageColor); // what a renderer without real erasing paints it with
    REQUIRE(s.width == 12.0f);
    REQUIRE(s.pts.size() == 2);
    REQUIRE_FALSE(drawing.strokeOpen());
}

TEST_CASE("EraserTool is undoable like any stroke", "[tools]")
{
    Drawing drawing;
    Brush brush;
    ToolContext ctx{drawing, brush, 1.0f};
    EraserTool eraser;
    const PointerInfo info;
    eraser.pointerDown(ctx, Point{1, 1}, info);
    eraser.pointerUp(ctx, Point{1, 1}, info);
    REQUIRE(drawing.canUndo());
    REQUIRE(drawing.undo());
    REQUIRE(drawing.strokes().empty());
}

TEST_CASE("EraserTool inherits the pen's spacing and cancel", "[tools]")
{
    Drawing drawing;
    Brush brush;
    ToolContext ctx{drawing, brush, 1.0f};
    EraserTool eraser;
    const PointerInfo info;
    eraser.pointerDown(ctx, Point{0, 0}, info);
    eraser.pointerMove(ctx, Point{1, 0}, info); // closer than 1.5: dropped
    eraser.pointerMove(ctx, Point{3, 0}, info);
    eraser.cancel(ctx);
    REQUIRE(drawing.strokes()[0].pts.size() == 2);
    REQUIRE_FALSE(drawing.strokeOpen());
}

TEST_CASE("kPageColor is opaque white", "[tools]")
{
    REQUIRE(kPageColor == Rgba8{255, 255, 255, 255});
}

TEST_CASE("AppState picks the tool from activeTool", "[tools][app]")
{
    AppState state;
    Tool* pen = &state.currentTool();
    state.activeTool = ToolId::Eraser;
    REQUIRE(&state.currentTool() == &state.tools.get(ToolId::Eraser));
    REQUIRE(&state.currentTool() != pen);
    state.activeTool = ToolId::Pen;
    REQUIRE(&state.currentTool() == pen);
}

TEST_CASE("AppState: the eraser adds an erase stroke over a pen stroke", "[tools][app]")
{
    AppState state;
    ToolContext ctx{state.drawing, state.brush, 1.0f};
    const PointerInfo info;
    state.currentTool().pointerDown(ctx, Point{0, 0}, info);
    state.currentTool().pointerUp(ctx, Point{0, 0}, info);
    state.activeTool = ToolId::Eraser;
    state.currentTool().pointerDown(ctx, Point{0, 0}, info);
    state.currentTool().pointerUp(ctx, Point{0, 0}, info);
    REQUIRE(state.drawing.strokes().size() == 2);
    REQUIRE(state.drawing.strokes()[0].color == state.brush.color);
    REQUIRE(state.drawing.strokes()[0].mode == StrokeMode::Normal);
    REQUIRE(state.drawing.strokes()[1].mode == StrokeMode::Erase);
    REQUIRE(state.drawing.strokes()[1].color == kPageColor);
}

// ---- Hand tool, tool names and keys (Step 12) ----

TEST_CASE("kAllTools lists every tool once, with a tool for each", "[tools]")
{
    ToolSet set;
    for (size_t i = 0; i < kAllTools.size(); ++i)
        for (size_t j = i + 1; j < kAllTools.size(); ++j)
        {
            REQUIRE(kAllTools[i] != kAllTools[j]);
            REQUIRE(&set.get(kAllTools[i]) != &set.get(kAllTools[j]));
        }
    REQUIRE(kAllTools.size() == kToolCount); // not a literal: a new tool must not break this
}

TEST_CASE("Tool letters are the documented ones and unique", "[tools]")
{
    REQUIRE(toolKey(ToolId::Pen) == 'B');
    REQUIRE(toolKey(ToolId::Eraser) == 'E');
    REQUIRE(toolKey(ToolId::Line) == 'L');
    REQUIRE(toolKey(ToolId::Rect) == 'R');
    REQUIRE(toolKey(ToolId::Ellipse) == 'O');
    REQUIRE(toolKey(ToolId::Hand) == 'H');
    for (size_t i = 0; i < kAllTools.size(); ++i)
        for (size_t j = i + 1; j < kAllTools.size(); ++j)
            REQUIRE(toolKey(kAllTools[i]) != toolKey(kAllTools[j]));
}

TEST_CASE("Every tool has a name", "[tools]")
{
    for (ToolId id : kAllTools)
        REQUIRE(std::string(toolName(id)).size() > 2);
    REQUIRE(std::string(toolName(ToolId::Rect)) == "Rectangle");
}

// ---- the tool registry (core/tools/tool_registry.hpp) ----

TEST_CASE("Tool registry has one row per tool, in ToolId order", "[tools][registry]")
{
    REQUIRE(kToolInfos.size() == kToolCount);
    REQUIRE(kAllTools.size() == kToolCount);
    REQUIRE(kToolCount == static_cast<size_t>(ToolId::Count));
    for (size_t i = 0; i < kToolCount; ++i)
    {
        REQUIRE(static_cast<size_t>(kToolInfos[i].id) == i);
        REQUIRE(kAllTools[i] == kToolInfos[i].id);
        REQUIRE(kToolInfos[i].make != nullptr);
    }
}

TEST_CASE("Tool registry: names are unique, keys are distinct capital letters", "[tools][registry]")
{
    for (size_t i = 0; i < kToolCount; ++i)
    {
        REQUIRE(std::string(kToolInfos[i].name).size() > 2);
        REQUIRE(kToolInfos[i].key >= 'A');
        REQUIRE(kToolInfos[i].key <= 'Z');
        for (size_t j = i + 1; j < kToolCount; ++j)
        {
            REQUIRE(std::string(kToolInfos[i].name) != std::string(kToolInfos[j].name));
            REQUIRE(kToolInfos[i].key != kToolInfos[j].key);
        }
    }
}

TEST_CASE("toolName and toolKey read the registry and say nothing for a non-tool", "[tools][registry]")
{
    for (const ToolInfo& info : kToolInfos)
    {
        REQUIRE(std::string(toolName(info.id)) == info.name);
        REQUIRE(toolKey(info.id) == info.key);
    }
    REQUIRE(std::string(toolName(ToolId::Count)) == "");
    REQUIRE(toolKey(ToolId::Count) == '\0');
}

TEST_CASE("ToolSet makes each tool with its row's factory", "[tools][registry]")
{
    ToolSet set;
    for (const ToolInfo& info : kToolInfos)
    {
        const std::unique_ptr<Tool> expected = info.make();
        REQUIRE(typeid(set.get(info.id)) == typeid(*expected));
    }
}

TEST_CASE("ToolSet keeps one instance per tool, even when it is moved", "[tools][registry]")
{
    ToolSet set;
    std::array<Tool*, kToolCount> before{};
    for (ToolId id : kAllTools)
    {
        before[static_cast<size_t>(id)] = &set.get(id);
        REQUIRE(&set.get(id) == before[static_cast<size_t>(id)]); // the same object each time
    }
    ToolSet moved = std::move(set);
    for (ToolId id : kAllTools)
        REQUIRE(&moved.get(id) == before[static_cast<size_t>(id)]); // a Tool& stays valid
}

TEST_CASE("ToolSet gives the pen for a value that is not a tool", "[tools][registry]")
{
    ToolSet set;
    REQUIRE(&set.get(ToolId::Count) == &set.get(ToolId::Pen));
}

TEST_CASE("ToolSet previewRevision follows a gesture even after another tool is selected", "[tools][registry]")
{
    ToolState t;
    Drawing drawing;
    Brush brush;
    ToolContext ctx{drawing, brush, 1.0f};
    const PointerInfo info;

    t.activeTool = ToolId::Rect;
    Tool& rect = t.currentTool(); // what the canvas keeps as the gesture's tool
    rect.pointerDown(ctx, {0, 0}, info);
    t.activeTool = ToolId::Pen; // the user presses a tool letter in the middle of the drag

    const unsigned before = t.tools.previewRevision();
    rect.pointerMove(ctx, {20, 20}, info);
    REQUIRE(t.tools.previewRevision() != before); // so the preview keeps repainting
    rect.cancel(ctx);
}

TEST_CASE("Only the Hand tool pans the view", "[tools]")
{
    ToolSet set;
    for (ToolId id : kAllTools)
        REQUIRE(set.get(id).pansView() == (id == ToolId::Hand));
}

TEST_CASE("The Hand tool paints nothing and is not a color the user drew with", "[tools]")
{
    Drawing drawing;
    Brush brush;
    ToolContext ctx{drawing, brush, 1.0f};
    HandTool hand;
    const PointerInfo info;
    hand.pointerDown(ctx, Point{1, 1}, info);
    hand.pointerMove(ctx, Point{50, 50}, info);
    hand.pointerUp(ctx, Point{50, 50}, info);
    hand.cancel(ctx);
    REQUIRE(drawing.strokes().empty());
    REQUIRE_FALSE(drawing.canUndo());
    REQUIRE(hand.preview() == nullptr);
    REQUIRE_FALSE(hand.usesColor());
}

TEST_CASE("AppState can select the Hand tool", "[tools][app]")
{
    AppState state;
    state.activeTool = ToolId::Hand;
    REQUIRE(state.currentTool().pansView());
    state.activeTool = ToolId::Pen;
    REQUIRE_FALSE(state.currentTool().pansView());
}
