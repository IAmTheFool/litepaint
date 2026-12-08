// History: every edit of the document is one undoable command (clear and resize
// included), Erase strokes, and AppState's undo/redo that keep the view in step.

namespace
{
Stroke dot(float x, StrokeMode mode = StrokeMode::Normal)
{
    return Stroke{{Point{x, 0}}, Rgba8{1, 2, 3, 255}, 2.0f, mode};
}
} // namespace

// ---- Clear ----

TEST_CASE("Drawing clear can be undone and redone, and keeps the stroke order", "[history]")
{
    Drawing d;
    for (int i = 0; i < 3; ++i)
        d.addStroke(dot(static_cast<float>(i)));
    d.clear();
    REQUIRE(d.strokes().empty());

    REQUIRE(d.undo());
    REQUIRE(d.strokes().size() == 3);
    for (int i = 0; i < 3; ++i)
        REQUIRE(d.strokes()[static_cast<size_t>(i)].pts[0].x == static_cast<float>(i));

    REQUIRE(d.redo());
    REQUIRE(d.strokes().empty());
    REQUIRE(d.undo());
    REQUIRE(d.strokes().size() == 3);
}

TEST_CASE("Drawing clear on an empty page is not an edit", "[history]")
{
    Drawing d;
    const unsigned rev = d.revision();
    d.clear();
    REQUIRE(d.revision() == rev);
    REQUIRE_FALSE(d.canUndo());
}

TEST_CASE("Drawing clear in the middle of a stroke takes the whole stroke with it", "[history]")
{
    Drawing d;
    d.addStroke(dot(0));
    d.beginStroke({5, 5}, Rgba8{}, 1.0f);
    d.extendStroke({9, 9}, 0.0f);
    d.clear();
    REQUIRE(d.strokes().empty());
    REQUIRE_FALSE(d.strokeOpen());
    REQUIRE_FALSE(d.extendStroke({20, 20}, 0.0f)); // the tool's later moves add nothing

    REQUIRE(d.undo());
    REQUIRE(d.strokes().size() == 2);
    REQUIRE(d.strokes()[1].pts.size() == 2); // the half-drawn stroke came back whole
    REQUIRE(d.undo());                       // and it is its own step beneath the Clear
    REQUIRE(d.strokes().size() == 1);
}

// ---- page size ----

TEST_CASE("Drawing setSize can be undone and redone, and keeps the strokes", "[history]")
{
    Drawing d;
    d.addStroke(dot(1));
    d.setSize(400, 300);
    REQUIRE(d.canUndo());

    REQUIRE(d.undo());
    REQUIRE(d.width() == static_cast<int>(kPageW));
    REQUIRE(d.height() == static_cast<int>(kPageH));
    REQUIRE(d.strokes().size() == 1);

    REQUIRE(d.redo());
    REQUIRE(d.width() == 400);
    REQUIRE(d.height() == 300);
    REQUIRE(d.strokes().size() == 1);
}

TEST_CASE("Drawing setSize to the same size is not an edit", "[history]")
{
    Drawing d;
    d.setSize(static_cast<int>(kPageW), static_cast<int>(kPageH));
    REQUIRE_FALSE(d.canUndo());
}

TEST_CASE("Drawing setSize records its own step even when sizes are clamped", "[history]")
{
    Drawing d;
    d.setSize(100000, 0);
    REQUIRE(d.width() == kMaxPageSize);
    REQUIRE(d.height() == kMinPageSize);
    REQUIRE(d.undo());
    REQUIRE(d.width() == static_cast<int>(kPageW)); // back to the real old size, not a clamped copy
}

// ---- ordering ----

TEST_CASE("Drawing undoes a mix of edits in reverse order", "[history]")
{
    Drawing d;
    d.beginStroke({0, 0}, Rgba8{}, 1.0f); // a live stroke
    d.extendStroke({3, 3}, 0.0f);
    d.endStroke();
    d.addStroke(dot(7));                  // a finished one
    d.setSize(50, 60);
    d.clear();

    REQUIRE(d.undo()); // un-clear
    REQUIRE(d.strokes().size() == 2);
    REQUIRE(d.width() == 50);
    REQUIRE(d.undo()); // un-resize
    REQUIRE(d.width() == static_cast<int>(kPageW));
    REQUIRE(d.undo()); // un-add
    REQUIRE(d.strokes().size() == 1);
    REQUIRE(d.undo()); // un-draw
    REQUIRE(d.strokes().empty());
    REQUIRE_FALSE(d.canUndo());

    for (int i = 0; i < 4; ++i)
        REQUIRE(d.redo());
    REQUIRE(d.strokes().empty()); // the Clear again
    REQUIRE(d.width() == 50);
    REQUIRE_FALSE(d.canRedo());
}

TEST_CASE("Drawing: any new edit discards the redo history", "[history]")
{
    Drawing d;
    d.addStroke(dot(1));
    d.addStroke(dot(2));
    d.undo();
    REQUIRE(d.canRedo());
    d.setSize(10, 10);
    REQUIRE_FALSE(d.canRedo());

    d.undo();
    REQUIRE(d.canRedo());
    d.clear();
    REQUIRE_FALSE(d.canRedo());
}

TEST_CASE("Drawing: a stroke that is still open is not undoable and blocks redo", "[history]")
{
    Drawing d;
    d.addStroke(dot(1));
    d.undo();
    d.beginStroke({0, 0}, Rgba8{}, 1.0f);
    REQUIRE_FALSE(d.canUndo());
    REQUIRE_FALSE(d.canRedo());
    d.endStroke();
    REQUIRE(d.canUndo());
    REQUIRE_FALSE(d.canRedo()); // beginning a stroke already discarded the redo step
}

TEST_CASE("Drawing endStroke without an open stroke records nothing", "[history]")
{
    Drawing d;
    d.endStroke();
    d.endStroke();
    REQUIRE_FALSE(d.canUndo());
    d.addStroke(dot(1));
    d.endStroke(); // pen tool's pointerUp after a Clear or an addStroke
    REQUIRE(d.undo());
    REQUIRE_FALSE(d.canUndo()); // still exactly one step
}

TEST_CASE("Drawing revision changes on clear, resize, undo and redo", "[history]")
{
    Drawing d;
    d.addStroke(dot(1));
    unsigned r = d.revision();
    d.setSize(20, 20);
    REQUIRE(d.revision() != r);
    r = d.revision();
    d.clear();
    REQUIRE(d.revision() != r);
    r = d.revision();
    d.undo();
    REQUIRE(d.revision() != r);
    r = d.revision();
    d.redo();
    REQUIRE(d.revision() != r);
}

// ---- replacing the whole document ----

TEST_CASE("Drawing setStrokes and setDocument start a fresh history", "[history]")
{
    Drawing d;
    d.addStroke(dot(1));
    d.clear();
    d.undo(); // leaves redo history
    d.setStrokes({dot(5), dot(6)});
    REQUIRE_FALSE(d.canUndo());
    REQUIRE_FALSE(d.canRedo());

    d.addStroke(dot(7));
    d.setDocument({dot(9)}, 100, 100);
    REQUIRE_FALSE(d.canUndo());
    REQUIRE_FALSE(d.canRedo());
    REQUIRE(d.strokes().size() == 1);
}

TEST_CASE("Drawing replacing the document while a stroke is open closes it", "[history]")
{
    Drawing d;
    d.beginStroke({0, 0}, Rgba8{}, 1.0f);
    d.setDocument({}, 10, 10);
    REQUIRE_FALSE(d.strokeOpen());
    REQUIRE_FALSE(d.canUndo());
    REQUIRE(d.strokes().empty());
}

// ---- the limit ----

TEST_CASE("History keeps at most kMaxSteps undo steps and drops the oldest", "[history]")
{
    History h;
    Page page;
    page.width = page.height = 10;
    for (std::size_t i = 0; i < History::kMaxSteps + 25; ++i)
        h.execute(page, std::make_unique<AddStrokeCommand>(dot(static_cast<float>(i))));
    REQUIRE(h.undoSteps() == History::kMaxSteps);
    REQUIRE(page.strokes.size() == History::kMaxSteps + 25);

    std::size_t undone = 0;
    while (h.undo(page))
        ++undone;
    REQUIRE(undone == History::kMaxSteps);
    REQUIRE(page.strokes.size() == 25);             // the dropped steps stay on the page
    REQUIRE(page.strokes.back().pts[0].x == 24.0f); // and they are the OLDEST strokes
}

TEST_CASE("Drawing keeps working past the history limit", "[history]")
{
    Drawing d;
    for (std::size_t i = 0; i < History::kMaxSteps + 5; ++i)
        d.addStroke(dot(static_cast<float>(i)));
    std::size_t undone = 0;
    while (d.undo())
        ++undone;
    REQUIRE(undone == History::kMaxSteps);
    REQUIRE(d.strokes().size() == 5);
}

// ---- value semantics ----

TEST_CASE("Drawing owns its history, so it moves but does not copy", "[history]")
{
    static_assert(!std::is_copy_constructible_v<Drawing>);
    static_assert(std::is_nothrow_move_constructible_v<Drawing>);

    Drawing a;
    a.addStroke(dot(1));
    Drawing b = std::move(a);
    REQUIRE(b.strokes().size() == 1);
    REQUIRE(b.undo()); // the history went with it
    REQUIRE(b.strokes().empty());
}

// ---- Erase strokes ----

TEST_CASE("A stroke is a normal stroke unless it says otherwise", "[history][erase]")
{
    Drawing d;
    d.beginStroke({0, 0}, Rgba8{}, 1.0f);
    d.endStroke();
    d.addStroke(Stroke{{Point{1, 1}}, Rgba8{}, 1.0f});
    REQUIRE(d.strokes()[0].mode == StrokeMode::Normal);
    REQUIRE(d.strokes()[1].mode == StrokeMode::Normal);
}

TEST_CASE("An erase stroke keeps its mode through draw, undo and redo", "[history][erase]")
{
    Drawing d;
    d.beginStroke({0, 0}, kPageColor, 8.0f, StrokeMode::Erase);
    d.extendStroke({4, 4}, 0.0f);
    d.endStroke();
    REQUIRE(d.strokes()[0].mode == StrokeMode::Erase);
    d.undo();
    d.redo();
    REQUIRE(d.strokes().size() == 1);
    REQUIRE(d.strokes()[0].mode == StrokeMode::Erase);
    REQUIRE(d.strokes()[0].pts.size() == 2);
    d.clear();
    d.undo();
    REQUIRE(d.strokes()[0].mode == StrokeMode::Erase);
}

TEST_CASE("The StrokeMode numbers are the file format's", "[history][erase]")
{
    REQUIRE(static_cast<int>(StrokeMode::Normal) == 0);
    REQUIRE(static_cast<int>(StrokeMode::Erase) == 1);
}

// ---- AppState keeps the view in step with undo and redo ----

TEST_CASE("AppState undo and redo re-sync the viewport after a resize", "[history][app]")
{
    AppState s;
    s.drawing.setSize(300, 200);
    s.syncViewportToDrawing();
    REQUIRE(s.viewport.docW() == 300.0f);

    REQUIRE(s.undo());
    REQUIRE(s.drawing.width() == static_cast<int>(kPageW));
    REQUIRE(s.viewport.docW() == kPageW); // the view follows the page back
    REQUIRE(s.viewport.docH() == kPageH);

    REQUIRE(s.redo());
    REQUIRE(s.viewport.docW() == 300.0f);
    REQUIRE(s.viewport.docH() == 200.0f);
}

TEST_CASE("AppState undo and redo say whether they did anything", "[history][app]")
{
    AppState s;
    REQUIRE_FALSE(s.undo());
    REQUIRE_FALSE(s.redo());
    s.drawing.addStroke(dot(1));
    REQUIRE(s.undo());
    REQUIRE(s.redo());
}

TEST_CASE("AppState: undoing Clear makes the document differ from the saved one again", "[history][app]")
{
    AppState s;
    s.drawing.addStroke(dot(1));
    s.markSaved();
    REQUIRE_FALSE(s.dirty());
    s.drawing.clear();
    REQUIRE(s.dirty());
    s.undo();
    REQUIRE(s.dirty()); // revisions only grow: it asks once too often, never too rarely
}

TEST_CASE("AppState: Open and New start a fresh history", "[history][app]")
{
    const auto path = (std::filesystem::temp_directory_path() / "paint_test_history_open.litepaint").string();
    AppState a;
    a.drawing.addStroke(dot(1));
    a.drawing.addStroke(dot(2));
    REQUIRE(a.saveFile(path));

    AppState b;
    b.drawing.addStroke(dot(9));
    REQUIRE(b.openFile(path));
    REQUIRE(b.drawing.strokes().size() == 2);
    REQUIRE_FALSE(b.drawing.canUndo()); // the loaded strokes are the starting point, not steps
    REQUIRE_FALSE(b.undo());
    REQUIRE(b.drawing.strokes().size() == 2);

    b.drawing.clear();
    REQUIRE(b.undo()); // but edits made after opening undo normally
    REQUIRE(b.drawing.strokes().size() == 2);

    b.newDocument(100, 100);
    REQUIRE_FALSE(b.drawing.canUndo());
    REQUIRE_FALSE(b.drawing.canRedo());
    std::filesystem::remove(path);
}
