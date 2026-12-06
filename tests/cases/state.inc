// The parts AppState is made of, each used alone: DocumentSession, PendingAction,
// UiState, ToolState. (AppState itself is covered in app_state.inc.)

namespace
{
void addDot(DocumentSession& d, float x = 0)
{
    d.drawing.addStroke(Stroke{{Point{x, 0}}, Rgba8{}, 1.0f});
}
std::string stateTempFile(const char* name)
{
    return (std::filesystem::temp_directory_path() / name).string();
}
} // namespace

// ---- DocumentSession ----

TEST_CASE("DocumentSession starts clean and Untitled", "[state][dirty]")
{
    DocumentSession d;
    REQUIRE(d.title == "Untitled");
    REQUIRE(d.currentPath.empty());
    REQUIRE_FALSE(d.dirty());
}

TEST_CASE("DocumentSession is dirty after an edit until markSaved", "[state][dirty]")
{
    DocumentSession d;
    addDot(d);
    REQUIRE(d.dirty());
    d.markSaved();
    REQUIRE_FALSE(d.dirty());
    d.drawing.clear();
    REQUIRE(d.dirty());
}

TEST_CASE("DocumentSession resetDocument gives a clean, nameless page of the size", "[state]")
{
    DocumentSession d;
    addDot(d);
    d.title = "x.litepaint";
    d.currentPath = "/somewhere/x.litepaint";
    d.resetDocument(300, 200);
    REQUIRE(d.drawing.strokes().empty());
    REQUIRE(d.drawing.width() == 300);
    REQUIRE(d.drawing.height() == 200);
    REQUIRE_FALSE(d.drawing.canUndo());
    REQUIRE(d.title == "Untitled");
    REQUIRE(d.currentPath.empty());
    REQUIRE_FALSE(d.dirty());
}

TEST_CASE("DocumentSession saveTo and loadFrom round trip, and name the document", "[state][path]")
{
    const std::string path = stateTempFile("paint_test_session_roundtrip.litepaint");
    DocumentSession a;
    addDot(a, 4);
    a.drawing.setSize(250, 150);
    REQUIRE(a.saveTo(path));
    REQUIRE(a.currentPath == path);
    REQUIRE(a.title == "paint_test_session_roundtrip.litepaint");
    REQUIRE_FALSE(a.dirty());

    DocumentSession b;
    addDot(b, 99);
    REQUIRE(b.loadFrom(path));
    REQUIRE(b.drawing.strokes().size() == 1);
    REQUIRE(b.drawing.strokes()[0].pts[0].x == 4.0f);
    REQUIRE(b.drawing.width() == 250);
    REQUIRE(b.currentPath == path);
    REQUIRE(b.title == a.title);
    REQUIRE_FALSE(b.dirty());
    REQUIRE_FALSE(b.drawing.canUndo()); // a loaded document starts a fresh history
    std::filesystem::remove(path);
}

TEST_CASE("DocumentSession: a failed load or save changes nothing", "[state][path]")
{
    DocumentSession d;
    addDot(d, 7);
    d.title = "keep.litepaint";
    d.currentPath = "/keep/keep.litepaint";
    const unsigned saved = d.savedRevision;

    REQUIRE_FALSE(d.loadFrom(stateTempFile("paint_test_session_missing_file.litepaint")));
    REQUIRE_FALSE(d.saveTo((std::filesystem::temp_directory_path() / "paint_no_such_dir_xyz" / "f.litepaint").string()));

    REQUIRE(d.drawing.strokes().size() == 1);
    REQUIRE(d.title == "keep.litepaint");
    REQUIRE(d.currentPath == "/keep/keep.litepaint");
    REQUIRE(d.savedRevision == saved);
    REQUIRE(d.dirty());
}

// ---- PendingAction ----

TEST_CASE("PendingAction runs the action at once when nothing needs asking", "[state][dirty]")
{
    PendingAction p;
    int ran = 0;
    p.request(false, [&ran] { ++ran; });
    REQUIRE(ran == 1);
    REQUIRE_FALSE(p.waiting());
}

TEST_CASE("PendingAction holds the action until proceed, then runs it once", "[state][dirty]")
{
    PendingAction p;
    int ran = 0;
    p.request(true, [&ran] { ++ran; });
    REQUIRE(ran == 0);
    REQUIRE(p.waiting());
    p.proceed();
    REQUIRE(ran == 1);
    REQUIRE_FALSE(p.waiting());
    p.proceed(); // nothing left: harmless
    REQUIRE(ran == 1);
}

TEST_CASE("PendingAction cancel drops the action", "[state][dirty]")
{
    PendingAction p;
    int ran = 0;
    p.request(true, [&ran] { ++ran; });
    p.cancel();
    REQUIRE_FALSE(p.waiting());
    p.proceed();
    REQUIRE(ran == 0);
}

TEST_CASE("PendingAction: the newest request replaces one that is waiting", "[state][dirty]")
{
    PendingAction p;
    int first = 0, second = 0;
    p.request(true, [&first] { ++first; });
    p.request(true, [&second] { ++second; });
    p.proceed();
    REQUIRE(first == 0);
    REQUIRE(second == 1);
}

TEST_CASE("PendingAction: the action may ask again while it runs", "[state][dirty]")
{
    PendingAction p;
    int ran = 0;
    p.request(true, [&] {
        ++ran;
        p.request(true, [&ran] { ran += 10; });
    });
    p.proceed();
    REQUIRE(ran == 1);
    REQUIRE(p.waiting()); // the new question is waiting, not lost
    p.proceed();
    REQUIRE(ran == 11);
}

// ---- UiState ----

TEST_CASE("UiState counts how often each dialog was opened", "[state]")
{
    UiState u;
    REQUIRE_FALSE(u.overlays().isOpen(Overlay::ColorPicker));
    REQUIRE_FALSE(u.overlays().isOpen(Overlay::NewDialog));
    u.openOverlay(Overlay::ColorPicker);
    u.openOverlay(Overlay::ColorPicker);
    REQUIRE(u.overlays().isOpen(Overlay::ColorPicker));
    REQUIRE(u.overlays().openings(Overlay::ColorPicker) == 2);
    u.closeOverlay(Overlay::ColorPicker);
    REQUIRE_FALSE(u.overlays().isOpen(Overlay::ColorPicker));
    REQUIRE(u.overlays().openings(Overlay::ColorPicker) == 2); // closing does not count
    u.openOverlay(Overlay::NewDialog);
    REQUIRE(u.overlays().isOpen(Overlay::NewDialog));
    REQUIRE(u.overlays().openings(Overlay::NewDialog) == 1);
    u.closeOverlay(Overlay::NewDialog);
    REQUIRE_FALSE(u.overlays().isOpen(Overlay::NewDialog));
}

TEST_CASE("UiState remembers the hover position until it is cleared", "[state][status]")
{
    UiState u;
    REQUIRE_FALSE(u.hoverValid());
    u.setHover(12.5f, 30.0f);
    REQUIRE(u.hoverValid());
    REQUIRE(u.hoverX() == 12.5f);
    REQUIRE(u.hoverY() == 30.0f);
    u.clearHover();
    REQUIRE_FALSE(u.hoverValid());
}

// ---- ToolState ----

TEST_CASE("ToolState starts on the pen and currentTool follows activeTool", "[state][tools]")
{
    ToolState t;
    REQUIRE(t.activeTool == ToolId::Pen);
    REQUIRE(&t.currentTool() == &t.tools.get(ToolId::Pen));
    t.activeTool = ToolId::Eraser;
    REQUIRE(&t.currentTool() == &t.tools.get(ToolId::Eraser));
}

// ---- how they fit together ----

TEST_CASE("AppState is the document, tool and ui parts side by side", "[state]")
{
    static_assert(std::is_base_of_v<DocumentSession, AppState>);
    static_assert(std::is_base_of_v<ToolState, AppState>);
    static_assert(std::is_base_of_v<UiState, AppState>);

    // The parts do not know AppState: they build and work without it (see above).
    AppState s;
    DocumentSession& doc = s;
    UiState& ui = s;
    addDot(doc);
    ui.setHover(1, 1);
    REQUIRE(s.dirty());
    REQUIRE(s.hoverValid());
    REQUIRE(&s.drawing == &doc.drawing);
}

TEST_CASE("AppState file operations tell the user and re-fit the view, the session does not", "[state][app]")
{
    const std::string path = stateTempFile("paint_test_state_compose.litepaint");
    AppState a;
    a.drawing.setSize(400, 300);
    REQUIRE(a.saveFile(path));
    REQUIRE(a.notice.current() == "Saved paint_test_state_compose.litepaint");

    AppState b;
    REQUIRE(b.openFile(path));
    REQUIRE(b.viewport.docW() == 400.0f); // the view follows the loaded page
    REQUIRE(b.notice.current() == "Opened paint_test_state_compose.litepaint");

    DocumentSession plain;                // the session alone: no view, no notice to set
    REQUIRE(plain.loadFrom(path));
    REQUIRE(plain.drawing.width() == 400);
    std::filesystem::remove(path);
}
