// Tool interface, PenTool, EraserTool, ToolSet and the tool fields of AppState.
// Headers: core/tools/tool.hpp, freehand_tool.hpp, pen_tool.hpp, eraser_tool.hpp,
// tool_set.hpp, state/app_state.hpp. (The shape tools are in shapes.inc.)

namespace
{
// The context the canvas would build: an artwork, a brush and a zoom, and one tool.
struct ToolRig
{
    Artwork art{200, 200};
    Brush brush;
    ColorState colors;
    float pxScale = 1.0f;
    bool smooth = false;
    ToolSet tools;
    Tool* tool;
    PointerInfo info;

    explicit ToolRig(ToolId id = ToolId::Pen) : tool(&tools.get(id)) {}
    ToolContext ctx()
    {
        return ToolContext{art, brush, pxScale, smooth, colorFor(colors, info.button), otherColorFor(colors, info.button)};
    }
    void down(Point p) { ToolContext c = ctx(); tool->pointerDown(c, p, info); }
    void move(Point p) { ToolContext c = ctx(); tool->pointerMove(c, p, info); }
    void up(Point p) { ToolContext c = ctx(); tool->pointerUp(c, p, info); }
    void cancel() { ToolContext c = ctx(); tool->cancel(c); }
    Rgba8 at(int x, int y) const { return art.bitmap().at(x, y); }
    bool inked(int x, int y) const { return !(at(x, y) == kPageColor); }
};
} // namespace

// ---- PenTool ----

TEST_CASE("PenTool draws one stroke, one undo step, from press, move and release", "[tools][pen]")
{
    ToolRig r;
    r.colors.color1 = Rgba8{255, 0, 0, 255};
    r.brush.width = 6.0f;
    r.down({10, 10});
    REQUIRE(r.art.editOpen());
    r.move({40, 30});
    r.up({40, 30});
    REQUIRE_FALSE(r.art.editOpen());
    REQUIRE(r.art.history().undoSteps() == 1);
    REQUIRE(r.at(10, 10) == Rgba8{255, 0, 0, 255});
    REQUIRE(r.at(25, 20) == Rgba8{255, 0, 0, 255}); // halfway along the line
    REQUIRE(r.at(40, 30) == Rgba8{255, 0, 0, 255}); // the stroke runs on to the last point
    REQUIRE_FALSE(r.inked(10, 40));

    REQUIRE(r.art.undo());
    REQUIRE(isBlank(r.art.bitmap()));
}

TEST_CASE("PenTool paints a round line as wide as the brush", "[tools][pen]")
{
    ToolRig r;
    r.brush.width = 9.0f;
    r.down({20.5f, 50.5f});
    r.move({80.5f, 50.5f});
    r.up({80.5f, 50.5f});
    for (int y = 46; y <= 54; ++y)
        REQUIRE(r.inked(50, y)); // 9 rows through the middle
    REQUIRE_FALSE(r.inked(50, 44));
    REQUIRE_FALSE(r.inked(50, 56));
    REQUIRE(r.inked(17, 50)); // the round cap reaches 4 before the first point
    REQUIRE_FALSE(r.inked(14, 50));
}

TEST_CASE("PenTool click without moving leaves a dot of the brush width", "[tools][pen]")
{
    ToolRig r;
    r.brush.width = 7.0f;
    r.down({50.5f, 50.5f});
    r.up({50.5f, 50.5f});
    REQUIRE(r.art.history().undoSteps() == 1);
    REQUIRE(r.at(50, 50) == Rgba8{20, 20, 20, 255});
    REQUIRE(r.inked(47, 50));
    REQUIRE(r.inked(53, 50));
    REQUIRE_FALSE(r.inked(45, 50));
    const int n = inkedPixels(r.art.bitmap());
    REQUIRE(n >= 30);
    REQUIRE(n <= 56); // about pi * 3.5^2 = 38, plus the soft edge
}

TEST_CASE("PenTool: a one pixel brush on a pixel center is one hard pixel", "[tools][pen]")
{
    ToolRig r;
    r.brush.width = 1.0f;
    r.down({30.5f, 30.5f});
    r.up({30.5f, 30.5f});
    REQUIRE(inkedPixels(r.art.bitmap()) == 1);
    REQUIRE(r.at(30, 30) == Rgba8{20, 20, 20, 255});
}

TEST_CASE("PenTool edges are anti-aliased: soft pixels between ink and page", "[tools][pen]")
{
    ToolRig r;
    r.colors.color1 = Rgba8{0, 0, 0, 255};
    r.brush.width = 10.0f;
    r.down({20, 20});
    r.move({100, 60});
    r.up({100, 60});
    bool soft = false;
    for (int y = 0; y < 200; ++y)
        for (int x = 0; x < 200; ++x)
            soft = soft || (r.at(x, y).r > 0 && r.at(x, y).r < 255);
    REQUIRE(soft);
}

TEST_CASE("PenTool spacing is in screen units, so it follows the zoom", "[tools][pen]")
{
    // Zoom 1: a move of 1 is closer than 1.5 and dropped, so the stroke ends where it began.
    ToolRig r;
    r.brush.width = 1.0f;
    r.down({50.5f, 50.5f});
    r.move({51.5f, 50.5f});
    r.up({51.5f, 50.5f});
    REQUIRE_FALSE(r.inked(51, 50));
    ToolRig far;
    far.brush.width = 1.0f;
    far.down({50.5f, 50.5f});
    far.move({52.5f, 50.5f}); // 2 is far enough
    far.up({52.5f, 50.5f});
    REQUIRE(far.inked(52, 50));

    ToolRig z; // zoomed in: the same 1 document unit is 4 screen units
    z.pxScale = 4.0f;
    z.brush.width = 1.0f;
    z.down({50.5f, 50.5f});
    z.move({51.5f, 50.5f});
    z.up({51.5f, 50.5f});
    REQUIRE(z.inked(51, 50));
}

TEST_CASE("PenTool uses the brush as it was at press time", "[tools][pen]")
{
    ToolRig r;
    r.brush.width = 2.0f;
    r.down({20.5f, 50.5f});
    r.brush.width = 30.0f;
    r.colors.color1 = Rgba8{0, 255, 0, 255};
    r.move({100.5f, 50.5f});
    r.up({100.5f, 50.5f});
    REQUIRE(r.at(60, 50) == Rgba8{20, 20, 20, 255});
    REQUIRE_FALSE(r.inked(60, 55));
}

TEST_CASE("PenTool: a translucent stroke is not darker where it crosses itself", "[tools][pen]")
{
    ToolRig r;
    r.colors.color1 = Rgba8{0, 0, 0, 255};
    r.brush.width = 9.0f;
    r.brush.opacity = 0.5f;
    // Out, back over the same line, and across it: every overlap.
    r.down({20.5f, 50.5f});
    r.move({120.5f, 50.5f});
    r.move({20.5f, 50.5f});
    r.move({70.5f, 10.5f});
    r.move({70.5f, 90.5f});
    r.up({70.5f, 90.5f});
    const Rgba8 coat = raster::over(kPageColor, Rgba8{0, 0, 0, 128});
    REQUIRE(r.at(40, 50) == coat);  // where the line went out and came back
    REQUIRE(r.at(70, 30) == coat);  // the vertical part
    REQUIRE(r.at(70, 50) == coat);  // where it crosses the horizontal one
    REQUIRE(r.at(100, 50) == coat);
}

TEST_CASE("PenTool cancel keeps the stroke and closes the edit", "[tools][pen]")
{
    ToolRig r;
    r.brush.width = 3.0f;
    r.down({20.5f, 20.5f});
    r.move({60.5f, 20.5f});
    r.cancel();
    REQUIRE_FALSE(r.art.editOpen());
    REQUIRE(r.inked(40, 20));
    REQUIRE(r.inked(60, 20));
    REQUIRE(r.art.canUndo());
}

TEST_CASE("PenTool adds nothing after Clear in the middle of a stroke", "[tools][pen]")
{
    ToolRig r;
    r.down({20, 20});
    r.art.clear();
    r.move({90, 90});
    r.move({150, 40});
    r.up({150, 40});
    REQUIRE(isBlank(r.art.bitmap()));
    REQUIRE_FALSE(r.art.editOpen());
}

TEST_CASE("PenTool adds nothing after a new document in the middle of a stroke", "[tools][pen]")
{
    ToolRig r;
    r.down({20, 20});
    r.art.reset(200, 200);
    r.move({90, 90});
    r.up({90, 90});
    REQUIRE(isBlank(r.art.bitmap()));
    REQUIRE_FALSE(r.art.canUndo());
}

TEST_CASE("PenTool: a second press starts a second step", "[tools][pen]")
{
    ToolRig r;
    r.down({20, 20});
    r.up({20, 20});
    r.down({60, 60});
    r.up({60, 60});
    REQUIRE(r.art.history().undoSteps() == 2);
}

TEST_CASE("PenTool: a press that never got its release is closed by the next press", "[tools][pen]")
{
    ToolRig r;
    r.down({20, 20});
    r.down({60, 60}); // the OS lost the release
    r.up({60, 60});
    REQUIRE(r.art.history().undoSteps() == 2);
    REQUIRE_FALSE(r.art.editOpen());
}

TEST_CASE("PenTool follows the smooth path through the points it is given", "[tools][pen]")
{
    // Three points make a corner of less than 60 degrees: a curve, so the stroke does not pass
    // through the middle point exactly but stays near it.
    ToolRig r;
    r.brush.width = 3.0f;
    r.down({20.5f, 100.5f});
    r.move({60.5f, 60.5f});
    r.move({100.5f, 100.5f});
    r.up({100.5f, 100.5f});
    REQUIRE(r.inked(20, 100));
    REQUIRE(r.inked(100, 100));
    bool nearMiddle = false;
    for (int dy = -3; dy <= 3; ++dy)
        nearMiddle = nearMiddle || r.inked(60, 60 + dy);
    REQUIRE(nearMiddle);
}

TEST_CASE("PenTool can be driven through the Tool interface", "[tools][pen]")
{
    Artwork art(100, 100);
    Brush brush;
    ToolContext ctx{art, brush, 1.0f};
    PenTool pen;
    Tool& tool = pen;
    const PointerInfo info;
    tool.pointerDown(ctx, Point{10, 10}, info);
    tool.pointerMove(ctx, Point{50, 50}, info);
    tool.pointerUp(ctx, Point{50, 50}, info);
    REQUIRE(art.canUndo());
    REQUIRE_FALSE(isBlank(art.bitmap()));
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

TEST_CASE("AppState tool draws into the state's artwork with the state's brush", "[tools][app]")
{
    AppState state;
    state.brush.width = 12.0f;
    state.colors.color1 = Rgba8{200, 0, 0, 255};
    ToolContext ctx = state.toolContext();
    const PointerInfo info;
    state.currentTool().pointerDown(ctx, Point{50.5f, 60.5f}, info);
    state.currentTool().pointerUp(ctx, Point{50.5f, 60.5f}, info);
    REQUIRE(state.artwork.bitmap().at(50, 60) == Rgba8{200, 0, 0, 255});
    REQUIRE(state.artwork.bitmap().at(55, 60) == Rgba8{200, 0, 0, 255});
    REQUIRE(state.dirty());
}

TEST_CASE("AppState: the smoothing flag starts off", "[tools][app]")
{
    AppState state;
    REQUIRE_FALSE(state.smoothEdges);
}

// ---- EraserTool ----

TEST_CASE("EraserTool paints the page color over ink, whatever the pen color or opacity", "[tools][eraser]")
{
    ToolRig r(ToolId::Pen);
    r.colors.color1 = Rgba8{255, 0, 0, 255};
    r.brush.width = 20.0f;
    r.down({50.5f, 50.5f});
    r.move({100.5f, 50.5f});
    r.up({100.5f, 50.5f});
    REQUIRE(r.inked(70, 50));

    ToolRig e(ToolId::Eraser);
    e.art = std::move(r.art);
    e.colors.color1 = Rgba8{0, 0, 255, 255}; // the pen color must not matter
    e.brush.opacity = 0.3f;                 // neither must the opacity
    e.brush.width = 12.0f;
    e.down({60.5f, 50.5f});
    e.move({90.5f, 50.5f});
    e.up({90.5f, 50.5f});
    REQUIRE(e.at(75, 50) == kPageColor);  // fully white, not 30% white
    REQUIRE(e.at(75, 52) == kPageColor);
    REQUIRE(e.inked(75, 58));             // 8 away: outside the eraser, still red
    REQUIRE(e.at(75, 58) == Rgba8{255, 0, 0, 255});
    REQUIRE(e.art.history().undoSteps() == 2);
}

TEST_CASE("EraserTool is undoable like any stroke", "[tools][eraser]")
{
    ToolRig r(ToolId::Eraser);
    r.down({10.5f, 10.5f});
    r.up({10.5f, 10.5f});
    REQUIRE_FALSE(r.art.canUndo()); // white on white is no edit

    ToolRig pen(ToolId::Pen);
    pen.brush.width = 30.0f;
    pen.down({50.5f, 50.5f});
    pen.up({50.5f, 50.5f});
    const Bitmap inked = pen.art.bitmap();
    ToolRig e(ToolId::Eraser);
    e.art = std::move(pen.art);
    e.brush.width = 34.0f; // the pen's edge is soft: an eraser of the same size leaves a faint rim
    e.down({50.5f, 50.5f});
    e.up({50.5f, 50.5f});
    REQUIRE(isBlank(e.art.bitmap()));
    REQUIRE(e.art.undo());
    REQUIRE(e.art.bitmap() == inked);
}

TEST_CASE("EraserTool has hard edges unless smoothing is on", "[tools][eraser]")
{
    auto soft = [](bool smooth)
    {
        ToolRig r(ToolId::Eraser);
        r.art.setBitmap(Bitmap(200, 200, Rgba8{0, 0, 0, 255})); // black page: gray means a soft edge
        r.smooth = smooth;
        r.brush.width = 13.0f;
        r.down({30.3f, 40.2f});
        r.move({150.7f, 120.9f});
        r.up({150.7f, 120.9f});
        int gray = 0, white = 0;
        for (int y = 0; y < 200; ++y)
            for (int x = 0; x < 200; ++x)
            {
                const std::uint8_t v = r.at(x, y).r;
                gray += (v > 0 && v < 255) ? 1 : 0;
                white += v == 255 ? 1 : 0;
            }
        REQUIRE(white > 500);
        return gray;
    };
    REQUIRE(soft(false) == 0);
    REQUIRE(soft(true) > 20);
}

TEST_CASE("EraserTool's hard line is a round stamp pressed along a Bresenham line", "[tools][eraser]")
{
    ToolRig r(ToolId::Eraser);
    r.art.setBitmap(Bitmap(200, 200, Rgba8{0, 0, 0, 255}));
    r.brush.width = 5.0f;
    r.down({20.5f, 20.5f});
    r.move({80.5f, 20.5f});
    r.up({80.5f, 20.5f});
    int erased = 0;
    for (int y = 0; y < 200; ++y)
        for (int x = 0; x < 200; ++x)
            erased += r.at(x, y) == kPageColor ? 1 : 0;
    // The line has 61 steps (x = 20..80). The round size-5 stamp has rows of 3, 5, 5, 5 and 3
    // pixels, so the line covers 63 + 65 + 65 + 65 + 63 pixels.
    REQUIRE(erased == 63 + 3 * 65 + 63);
}

TEST_CASE("EraserTool inherits the pen's spacing and cancel", "[tools][eraser]")
{
    ToolRig r(ToolId::Eraser);
    r.art.setBitmap(Bitmap(200, 200, Rgba8{0, 0, 0, 255}));
    r.brush.width = 1.0f;
    r.down({20.5f, 20.5f});
    r.move({21.5f, 20.5f}); // closer than 1.5: dropped
    r.move({23.5f, 20.5f});
    r.cancel();
    REQUIRE_FALSE(r.art.editOpen());
    REQUIRE(r.at(20, 20) == kPageColor);
    REQUIRE(r.at(21, 20) == kPageColor); // the line from 20 to 23 passes through it
    REQUIRE(r.at(23, 20) == kPageColor);
    REQUIRE_FALSE(r.at(24, 20) == kPageColor);
    REQUIRE(r.art.canUndo());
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

TEST_CASE("AppState: the eraser takes a pen stroke off the page", "[tools][app]")
{
    AppState state;
    state.brush.width = 10.0f;
    ToolContext ctx{state.artwork, state.brush, 1.0f};
    const PointerInfo info;
    state.currentTool().pointerDown(ctx, Point{50.5f, 50.5f}, info);
    state.currentTool().pointerUp(ctx, Point{50.5f, 50.5f}, info);
    REQUIRE(state.artwork.bitmap().at(50, 50) == state.colors.color1);
    state.activeTool = ToolId::Eraser;
    state.brush.width = 14.0f; // a little wider than the pen's soft edge
    state.currentTool().pointerDown(ctx, Point{50.5f, 50.5f}, info);
    state.currentTool().pointerUp(ctx, Point{50.5f, 50.5f}, info);
    REQUIRE(isBlank(state.artwork.bitmap()));
    REQUIRE(state.artwork.history().undoSteps() == 2);
}

TEST_CASE("The eraser is not a color the user drew with", "[tools]")
{
    EraserTool e;
    PenTool p;
    REQUIRE_FALSE(e.usesColor());
    REQUIRE(p.usesColor());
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
    REQUIRE(toolKey(ToolId::Shape) == 'R');
    REQUIRE(toolKey(ToolId::Hand) == 'H');
    for (size_t i = 0; i < kAllTools.size(); ++i)
        for (size_t j = i + 1; j < kAllTools.size(); ++j)
            REQUIRE(toolKey(kAllTools[i]) != toolKey(kAllTools[j]));
}

TEST_CASE("Every tool has a name", "[tools]")
{
    for (ToolId id : kAllTools)
        REQUIRE(std::string(toolName(id)).size() > 2);
    REQUIRE(std::string(toolName(ToolId::Shape)) == "Shapes");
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

TEST_CASE("A gesture goes on with the tool that started it, even after another is selected", "[tools][registry]")
{
    ToolState t;
    Artwork art(200, 200);
    Brush brush;
    ToolContext ctx{art, brush, 1.0f};
    const PointerInfo info;

    t.activeTool = ToolId::Shape;
    Tool& rect = t.currentTool(); // what the canvas keeps as the gesture's tool
    rect.pointerDown(ctx, {20, 20}, info);
    t.activeTool = ToolId::Pen; // the user presses a tool letter in the middle of the drag
    rect.pointerMove(ctx, {120, 90}, info);
    REQUIRE(art.editOpen());
    REQUIRE_FALSE(isBlank(art.bitmap())); // the shape is on the picture, so it repaints by itself
    rect.pointerUp(ctx, {120, 90}, info);
    REQUIRE(rect.hasPending()); // still editable: its handles are showing
    rect.deactivate(ctx);
    REQUIRE(art.history().undoSteps() == 1);
}

TEST_CASE("Only the Hand tool pans the view", "[tools]")
{
    ToolSet set;
    for (ToolId id : kAllTools)
        REQUIRE(set.get(id).pansView() == (id == ToolId::Hand));
}

TEST_CASE("The Hand tool paints nothing and is not a color the user drew with", "[tools]")
{
    Artwork art(100, 100);
    Brush brush;
    ToolContext ctx{art, brush, 1.0f};
    HandTool hand;
    const PointerInfo info;
    hand.pointerDown(ctx, Point{1, 1}, info);
    hand.pointerMove(ctx, Point{50, 50}, info);
    hand.pointerUp(ctx, Point{50, 50}, info);
    hand.cancel(ctx);
    REQUIRE(isBlank(art.bitmap()));
    REQUIRE_FALSE(art.canUndo());
    REQUIRE_FALSE(art.editOpen());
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
