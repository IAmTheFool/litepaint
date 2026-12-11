// The parts AppState is made of, each used alone: DocumentSession, PendingAction,
// UiState, ToolState. (AppState itself is covered in app_state.inc.)

namespace
{
void addDot(DocumentSession& d, float x = 0)
{
    drawDot(d.artwork, x + 5.5f, 5.5f, 3.0f);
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
    d.artwork.clear();
    REQUIRE(d.dirty());
}

TEST_CASE("DocumentSession resetDocument gives a clean, nameless page of the size", "[state]")
{
    DocumentSession d;
    addDot(d);
    d.title = "x.png";
    d.currentPath = "/somewhere/x.png";
    d.resetDocument(300, 200);
    REQUIRE(isBlank(d.artwork.bitmap()));
    REQUIRE(d.artwork.width() == 300);
    REQUIRE(d.artwork.height() == 200);
    REQUIRE_FALSE(d.artwork.canUndo());
    REQUIRE(d.title == "Untitled");
    REQUIRE(d.currentPath.empty());
    REQUIRE_FALSE(d.dirty());
}

TEST_CASE("DocumentSession saveTo and loadFrom round trip, and name the document", "[state][path]")
{
    const std::string path = stateTempFile("paint_test_session_roundtrip.png");
    DocumentSession a;
    a.artwork.reset(250, 150);
    addDot(a, 4);
    std::string error;
    REQUIRE(a.saveTo(path, testCodec(), error));
    REQUIRE(a.currentPath == path);
    REQUIRE(a.title == "paint_test_session_roundtrip.png");
    REQUIRE_FALSE(a.dirty());

    DocumentSession b;
    addDot(b, 99);
    REQUIRE(b.loadFrom(path, testCodec(), error));
    REQUIRE(dotCount(b.artwork.bitmap()) == 1);
    REQUIRE(b.artwork.bitmap() == a.artwork.bitmap());
    REQUIRE(b.artwork.width() == 250);
    REQUIRE(b.currentPath == path);
    REQUIRE(b.title == a.title);
    REQUIRE_FALSE(b.dirty());
    REQUIRE_FALSE(b.artwork.canUndo()); // a loaded document starts a fresh history
    std::filesystem::remove(path);
}

TEST_CASE("DocumentSession: a failed load or save changes nothing", "[state][path]")
{
    DocumentSession d;
    addDot(d, 7);
    d.title = "keep.png";
    d.currentPath = "/keep/keep.png";
    const unsigned saved = d.savedRevision;

    std::string error;
    REQUIRE_FALSE(d.loadFrom(stateTempFile("paint_test_session_missing_file.png"), testCodec(), error));
    REQUIRE(error == "The file cannot be read");
    REQUIRE_FALSE(d.saveTo((std::filesystem::temp_directory_path() / "paint_no_such_dir_xyz" / "f.png").string(), testCodec(), error));
    REQUIRE(error == "The file cannot be written");

    REQUIRE(dotCount(d.artwork.bitmap()) == 1);
    REQUIRE(d.title == "keep.png");
    REQUIRE(d.currentPath == "/keep/keep.png");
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
    s.ports.useImageCodec(&testCodec());
    DocumentSession& doc = s;
    UiState& ui = s;
    addDot(doc);
    ui.setHover(1, 1);
    REQUIRE(s.dirty());
    REQUIRE(s.hoverValid());
    REQUIRE(&s.artwork == &doc.artwork);
}

TEST_CASE("AppState file operations tell the user and re-fit the view, the session does not", "[state][app]")
{
    const std::string path = stateTempFile("paint_test_state_compose.png");
    AppState a;
    a.ports.useImageCodec(&testCodec());
    a.artwork.reset(400, 300);
    REQUIRE(a.saveFile(path));
    REQUIRE(a.notice.current() == "Saved paint_test_state_compose.png");

    AppState b;
    b.ports.useImageCodec(&testCodec());
    REQUIRE(b.openFile(path));
    REQUIRE(b.viewport.docW() == 400.0f); // the view follows the loaded page
    REQUIRE(b.notice.current() == "Opened paint_test_state_compose.png");

    DocumentSession plain;                // the session alone: no view, no notice to set
    std::string error;
    REQUIRE(plain.loadFrom(path, testCodec(), error));
    REQUIRE(plain.artwork.width() == 400);
    std::filesystem::remove(path);
}

TEST_CASE("Notice shows text until it expires", "[notice]")
{
    Notice n;
    REQUIRE(n.current().empty());
    n.set("hello", std::chrono::seconds(60));
    REQUIRE(n.current() == "hello");
    n.set("gone", std::chrono::seconds(0));
    REQUIRE(n.current().empty());
}
