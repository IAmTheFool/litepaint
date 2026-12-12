// Tool API v2: activate / deactivate, onKey, onDoubleClick, cursor, overlay, and
// AppState::selectTool / toolKey, which drive them.

namespace
{
// Records every lifecycle call, so a test can see what was called and in what order.
class SpyTool final : public Tool
{
public:
    std::vector<std::string>* log = nullptr;
    bool useKeys = false;
    Rgba8 lastColor{};
    float lastScale = 0.0f;

    void pointerDown(ToolContext&, Point, const PointerInfo&) override { note("down"); }
    void pointerMove(ToolContext&, Point, const PointerInfo&) override {}
    void pointerUp(ToolContext&, Point, const PointerInfo&) override { note("up"); }
    void cancel(ToolContext&) override { note("cancel"); }

    void activate(ToolContext& ctx) override
    {
        note("activate");
        lastScale = ctx.pxScale;
    }
    void deactivate(ToolContext& ctx) override
    {
        note("deactivate");
        lastColor = ctx.color;
    }
    bool onKey(ToolContext&, const ToolKeyEvent& e) override
    {
        note(e.key == ToolKey::Escape ? "key-escape" : e.key == ToolKey::Enter ? "key-enter" : "key-other");
        return useKeys;
    }
    void onDoubleClick(ToolContext&, Point p, const PointerInfo&) override
    {
        note("double-click " + std::to_string(static_cast<int>(p.x)) + "," + std::to_string(static_cast<int>(p.y)));
    }
    ToolCursor cursor() const override { return ToolCursor::Arrow; }
    void overlay(const ToolContext&, ToolOverlay& out) const override { out.handle(Point{1, 2}); }

private:
    void note(const std::string& s)
    {
        if (log)
            log->push_back(s);
    }
};

// A state whose Pen slot holds a spy that logs into `log`.
SpyTool& spyOnPen(AppState& state, std::vector<std::string>& log)
{
    auto spy = std::make_unique<SpyTool>();
    SpyTool* raw = spy.get();
    raw->log = &log;
    state.tools.replace(ToolId::Pen, std::move(spy));
    return *raw;
}
} // namespace

TEST_CASE("Tool API v2 has do-nothing defaults for every tool", "[lifecycle][tools]")
{
    AppState state;
    ToolContext ctx = state.toolContext();
    for (ToolId id : kAllTools)
    {
        Tool& t = state.tools.get(id);
        t.activate(ctx);
        t.deactivate(ctx);
        t.onDoubleClick(ctx, Point{5, 5}, PointerInfo{});
        t.hover(ctx, Point{5, 5}, PointerInfo{});
        REQUIRE_FALSE(t.hasPending());
        REQUIRE_FALSE(t.onKey(ctx, ToolKeyEvent{ToolKey::Escape, PointerMods{}}));
        ToolOverlay o;
        t.overlay(ctx, o);
        REQUIRE(o.empty());
    }
    REQUIRE_FALSE(state.artwork.editOpen());
    REQUIRE_FALSE(state.dirty());
}

TEST_CASE("Cursors: the Hand grabs, the drawing tools cross", "[lifecycle][tools]")
{
    ToolSet tools;
    REQUIRE(tools.get(ToolId::Hand).cursor() == ToolCursor::Grab);
    REQUIRE(tools.get(ToolId::Pen).cursor() == ToolCursor::Crosshair);
    REQUIRE(tools.get(ToolId::Eraser).cursor() == ToolCursor::Crosshair);
    REQUIRE(tools.get(ToolId::Shape).cursor() == ToolCursor::Crosshair);
}

TEST_CASE("selectTool deactivates the old tool, then activates the new one", "[lifecycle][app]")
{
    AppState state;
    std::vector<std::string> log;
    spyOnPen(state, log);
    state.selectTool(ToolId::Eraser);
    REQUIRE(state.activeTool == ToolId::Eraser);
    REQUIRE(log == std::vector<std::string>{"deactivate"});
    state.selectTool(ToolId::Pen);
    REQUIRE(state.activeTool == ToolId::Pen);
    REQUIRE(log == std::vector<std::string>{"deactivate", "activate"});
}

TEST_CASE("selectTool with the active tool, or a non-tool, does nothing", "[lifecycle][app]")
{
    AppState state;
    std::vector<std::string> log;
    spyOnPen(state, log);
    state.selectTool(ToolId::Pen);
    state.selectTool(ToolId::Count);
    REQUIRE(log.empty());
    REQUIRE(state.activeTool == ToolId::Pen);
}

TEST_CASE("deactivate and activate get the live context", "[lifecycle][app]")
{
    AppState state;
    std::vector<std::string> log;
    SpyTool& spy = spyOnPen(state, log);
    state.colors.color1 = Rgba8{9, 8, 7, 255};
    state.selectTool(ToolId::Line);
    REQUIRE(spy.lastColor == Rgba8{9, 8, 7, 255});
    state.selectTool(ToolId::Pen);
    REQUIRE(spy.lastScale == state.viewport.pxScale());
}

TEST_CASE("toolKey reaches the active tool and reports whether it was used", "[lifecycle][app]")
{
    AppState state;
    std::vector<std::string> log;
    SpyTool& spy = spyOnPen(state, log);
    REQUIRE_FALSE(state.toolKey(ToolKeyEvent{ToolKey::Escape, PointerMods{}}));
    spy.useKeys = true;
    REQUIRE(state.toolKey(ToolKeyEvent{ToolKey::Enter, PointerMods{}}));
    REQUIRE(log == std::vector<std::string>{"key-escape", "key-enter"});

    state.selectTool(ToolId::Eraser); // a tool without key handling
    REQUIRE_FALSE(state.toolKey(ToolKeyEvent{ToolKey::Enter, PointerMods{}}));
    REQUIRE(log.size() == 3); // only "deactivate" was added: the spy no longer gets keys
}

TEST_CASE("A tool can use a double click and describe an overlay", "[lifecycle][tools]")
{
    AppState state;
    std::vector<std::string> log;
    SpyTool& spy = spyOnPen(state, log);
    ToolContext ctx = state.toolContext();
    spy.onDoubleClick(ctx, Point{12.7f, 30.2f}, PointerInfo{});
    REQUIRE(log == std::vector<std::string>{"double-click 12,30"});
    ToolOverlay o;
    spy.overlay(ctx, o);
    REQUIRE(o.items.size() == 1);
    REQUIRE(o.items[0].kind == OverlayKind::Handle);
    REQUIRE(o.items[0].a.x == 1.0f);
}

TEST_CASE("ToolOverlay collects dashed rectangles, lines and handles", "[lifecycle][tools]")
{
    ToolOverlay o;
    REQUIRE(o.empty());
    o.dashedRect({1, 2}, {30, 40});
    o.line({0, 0}, {5, 5});
    o.handle({7, 8});
    REQUIRE(o.items.size() == 3);
    REQUIRE(o.items[0].kind == OverlayKind::DashedRect);
    REQUIRE(o.items[0].b.y == 40.0f);
    REQUIRE(o.items[1].kind == OverlayKind::Line);
    REQUIRE(o.items[2].kind == OverlayKind::Handle);
    REQUIRE(o.items[2].a.x == 7.0f);
    REQUIRE_FALSE(o.empty());
}

TEST_CASE("ToolSet::replace swaps one tool and ignores a bad slot or a null tool", "[lifecycle][tools]")
{
    ToolSet tools;
    Tool* before = &tools.get(ToolId::Pen);
    tools.replace(ToolId::Pen, nullptr);
    REQUIRE(&tools.get(ToolId::Pen) == before);
    tools.replace(ToolId::Count, std::make_unique<SpyTool>());
    REQUIRE(&tools.get(ToolId::Pen) == before);
    tools.replace(ToolId::Pen, std::make_unique<SpyTool>());
    REQUIRE(&tools.get(ToolId::Pen) != before);
    REQUIRE(tools.get(ToolId::Pen).cursor() == ToolCursor::Arrow);
}

TEST_CASE("The wheelZooms setting starts off and is a plain view setting", "[wheel][app]")
{
    AppState state;
    REQUIRE_FALSE(state.wheelZooms);
    state.wheelZooms = true;
    REQUIRE_FALSE(state.dirty()); // not part of the document
}
