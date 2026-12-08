// AppState: the file commands that tie io/ to the state.

TEST_CASE("AppState open of a missing file fails and says so", "[app]")
{
    AppState s;
    s.drawing.beginStroke({0, 0}, Rgba8{}, 1.0f);
    s.drawing.endStroke();

    REQUIRE_FALSE(s.openFile("/definitely/not/here/x.litepaint"));
    REQUIRE(s.notice.current() == "Could not open x.litepaint");
    REQUIRE(s.title == "Untitled");
    REQUIRE(s.drawing.strokes().size() == 1); // untouched
}

TEST_CASE("AppState save then open round trip sets the title", "[app]")
{
    const auto path = (std::filesystem::temp_directory_path() / "paint_test_state.litepaint").string();

    AppState a;
    a.drawing.beginStroke({3, 4}, Rgba8{1, 2, 3, 255}, 2.0f);
    a.drawing.endStroke();
    REQUIRE(a.saveFile(path));
    REQUIRE(a.title == "paint_test_state.litepaint");
    REQUIRE(a.notice.current() == "Saved paint_test_state.litepaint");

    AppState b;
    REQUIRE(b.openFile(path));
    REQUIRE(b.title == "paint_test_state.litepaint");
    REQUIRE(b.drawing.strokes().size() == 1);
    std::filesystem::remove(path);
}

TEST_CASE("AppState dropped files", "[app]")
{
    AppState s;
    s.openDropped({}); // text, not files
    REQUIRE_FALSE(s.notice.current().empty());

    s.openDropped({"/nope/a.litepaint", "/nope/b.litepaint"});
    REQUIRE(s.notice.current() == "None of the 2 dropped files could be opened");

    const auto path = (std::filesystem::temp_directory_path() / "paint_test_drop.litepaint").string();
    AppState w;
    w.drawing.beginStroke({0, 0}, Rgba8{}, 1.0f);
    w.drawing.endStroke();
    REQUIRE(w.saveFile(path));
    s.openDropped({"/nope/a.litepaint", path}); // the first that loads wins
    REQUIRE(s.drawing.strokes().size() == 1);
    std::filesystem::remove(path);
}

// ---- unsaved changes ----

namespace
{
void drawOneStroke(AppState& s)
{
    s.drawing.beginStroke({0, 0}, Rgba8{}, 1.0f);
    s.drawing.endStroke();
}
std::string tempLitepaint(const char* name)
{
    return (std::filesystem::temp_directory_path() / name).string();
}
} // namespace

TEST_CASE("AppState starts clean", "[app][dirty]")
{
    AppState s;
    REQUIRE_FALSE(s.dirty());
    REQUIRE_FALSE(s.askingToSave());
}

TEST_CASE("AppState becomes dirty on an edit and clean on save", "[app][dirty]")
{
    const auto path = tempLitepaint("paint_test_dirty_save.litepaint");
    AppState s;
    drawOneStroke(s);
    REQUIRE(s.dirty());
    REQUIRE(s.saveFile(path));
    REQUIRE_FALSE(s.dirty());
    drawOneStroke(s);
    REQUIRE(s.dirty());
    std::filesystem::remove(path);
}

TEST_CASE("AppState is dirty again after an undo past the save point", "[app][dirty]")
{
    const auto path = tempLitepaint("paint_test_dirty_undo.litepaint");
    AppState s;
    drawOneStroke(s);
    REQUIRE(s.saveFile(path));
    REQUIRE_FALSE(s.dirty());
    REQUIRE(s.drawing.undo()); // back to the empty page: different from what was saved
    REQUIRE(s.dirty());
    s.drawing.redo(); // the same picture again; revisions only grow, so it still asks (safe)
    REQUIRE(s.dirty());
    std::filesystem::remove(path);
}

TEST_CASE("AppState clear and every other drawing change make it dirty", "[app][dirty]")
{
    const auto path = tempLitepaint("paint_test_dirty_clear.litepaint");
    AppState s;
    drawOneStroke(s);
    REQUIRE(s.saveFile(path));
    s.drawing.clear();
    REQUIRE(s.dirty());
    std::filesystem::remove(path);
}

TEST_CASE("AppState open leaves the new document clean", "[app][dirty]")
{
    const auto path = tempLitepaint("paint_test_dirty_open.litepaint");
    AppState w;
    drawOneStroke(w);
    REQUIRE(w.saveFile(path));

    AppState s;
    drawOneStroke(s);
    drawOneStroke(s);
    REQUIRE(s.dirty());
    REQUIRE(s.openFile(path));
    REQUIRE_FALSE(s.dirty());
    std::filesystem::remove(path);
}

TEST_CASE("AppState failed open or save does not change the dirty state", "[app][dirty]")
{
    AppState s;
    drawOneStroke(s);
    REQUIRE_FALSE(s.openFile("/definitely/not/here/x.litepaint"));
    REQUIRE(s.dirty()); // the work is still unsaved
    REQUIRE_FALSE(s.saveFile("/definitely/not/here/x.litepaint"));
    REQUIRE(s.dirty());
}

TEST_CASE("AppState guard runs the action at once when there is nothing to lose", "[app][dirty]")
{
    AppState s;
    int ran = 0;
    s.guard([&ran] { ++ran; });
    REQUIRE(ran == 1);
    REQUIRE_FALSE(s.askingToSave());
}

TEST_CASE("AppState guard waits for the answer when dirty", "[app][dirty]")
{
    AppState s;
    drawOneStroke(s);
    int ran = 0;
    s.guard([&ran] { ++ran; });
    REQUIRE(ran == 0);
    REQUIRE(s.askingToSave());
    s.proceed(); // Don't save
    REQUIRE(ran == 1);
    REQUIRE_FALSE(s.askingToSave());
    s.proceed(); // nothing waits any more: no second run
    REQUIRE(ran == 1);
}

TEST_CASE("AppState cancel drops the waiting action and keeps the work", "[app][dirty]")
{
    AppState s;
    drawOneStroke(s);
    int ran = 0;
    s.guard([&ran] { ++ran; });
    s.cancelPending();
    REQUIRE_FALSE(s.askingToSave());
    s.proceed();
    REQUIRE(ran == 0);
    REQUIRE(s.dirty());
    REQUIRE(s.drawing.strokes().size() == 1);
}

TEST_CASE("AppState the newest guarded action replaces one still waiting", "[app][dirty]")
{
    AppState s;
    drawOneStroke(s);
    std::string log;
    s.guard([&log] { log += "open;"; });
    s.guard([&log] { log += "close;"; }); // e.g. the window close arrives while asking about an open
    s.proceed();
    REQUIRE(log == "close;");
}

TEST_CASE("AppState save then proceed runs the waiting action", "[app][dirty]")
{
    const auto path = tempLitepaint("paint_test_guard_save.litepaint");
    AppState s;
    drawOneStroke(s);
    bool closed = false;
    s.guard([&closed] { closed = true; });
    REQUIRE_FALSE(closed);
    REQUIRE(s.saveFile(path)); // the dialog's Save
    s.proceed();
    REQUIRE(closed);
    REQUIRE_FALSE(s.dirty());

    bool again = false;
    s.guard([&again] { again = true; }); // clean now: no question
    REQUIRE(again);
    std::filesystem::remove(path);
}

TEST_CASE("AppState dropped files are guarded", "[app][dirty]")
{
    const auto path = tempLitepaint("paint_test_guard_drop.litepaint");
    AppState w;
    drawOneStroke(w);
    drawOneStroke(w);
    REQUIRE(w.saveFile(path));

    AppState clean;
    openDroppedGuarded(clean, {path});
    REQUIRE(clean.drawing.strokes().size() == 2); // nothing to lose: opened at once
    REQUIRE_FALSE(clean.dirty());

    AppState s;
    drawOneStroke(s);
    openDroppedGuarded(s, {path});
    REQUIRE(s.askingToSave());
    REQUIRE(s.drawing.strokes().size() == 1); // not opened yet
    s.cancelPending();
    REQUIRE(s.drawing.strokes().size() == 1);

    openDroppedGuarded(s, {path});
    s.proceed(); // Don't save
    REQUIRE(s.drawing.strokes().size() == 2);
    REQUIRE_FALSE(s.dirty());
    std::filesystem::remove(path);
}

// ---- status bar (Step 11) ----

TEST_CASE("AppState has no hover until the pointer is over the canvas", "[app][status]")
{
    AppState s;
    REQUIRE_FALSE(s.hoverValid());
    REQUIRE(cursorText(s).empty());
}

TEST_CASE("AppState hover reports the document point under the pointer", "[app][status]")
{
    AppState s;
    s.viewport.setViewSize(2000, 2000);
    const ViewGeometry g = s.viewport.geometry();
    // the page's top left corner, then 10.5 / 20.9 document units into it
    s.setHover(g.offX + kViewMargin, g.offY + kViewMargin);
    REQUIRE(s.hoverValid());
    REQUIRE(near(s.hoverDoc().x, 0.0f, 0.001f));
    REQUIRE(cursorText(s) == "0, 0");
    s.setHover(g.offX + kViewMargin + 10.5f * s.viewport.pxScale(), g.offY + kViewMargin + 20.9f * s.viewport.pxScale());
    REQUIRE(cursorText(s) == "10, 20"); // the pixel under the pointer: rounded down
}

TEST_CASE("AppState hover outside the page shows negative or past-the-edge numbers", "[app][status]")
{
    AppState s;
    s.viewport.setViewSize(2000, 2000);
    const ViewGeometry g = s.viewport.geometry();
    s.setHover(g.offX + kViewMargin - 5.0f * s.viewport.pxScale(), g.offY + kViewMargin - 0.5f * s.viewport.pxScale());
    REQUIRE(cursorText(s) == "-5, -1"); // floor, so -0.5 is the pixel above row 0
    s.setHover(g.offX + kViewMargin + 900.0f * s.viewport.pxScale(), g.offY + kViewMargin);
    REQUIRE(cursorText(s).rfind("900, ", 0) == 0); // past the 816 wide page
}

TEST_CASE("AppState clearHover removes the position", "[app][status]")
{
    AppState s;
    s.setHover(100, 100);
    REQUIRE_FALSE(cursorText(s).empty());
    s.clearHover();
    REQUIRE_FALSE(s.hoverValid());
    REQUIRE(cursorText(s).empty());
}

TEST_CASE("AppState hover position follows a zoom under a still pointer", "[app][status]")
{
    AppState s;
    s.viewport.setViewSize(1000, 800);
    s.setHover(300, 300);
    const std::string before = cursorText(s);
    s.viewport.zoomAboutCenter(s.viewport.zoom() * 2.0f);
    const std::string after = cursorText(s);
    REQUIRE(after != before); // the same screen spot is a different document point now
    const Point p = s.viewport.toDoc(300, 300);
    REQUIRE(after == std::to_string(static_cast<long>(std::floor(p.x))) + ", " +
                         std::to_string(static_cast<long>(std::floor(p.y))));
}

TEST_CASE("AppState hover changes no revision, so it never repaints the canvas", "[app][status]")
{
    AppState s;
    const unsigned d = s.drawing.revision(), v = s.viewport.revision(), p = s.tools.previewRevision();
    for (int i = 0; i < 20; ++i)
        s.setHover(static_cast<float>(i * 7), static_cast<float>(i * 3));
    s.clearHover();
    REQUIRE(s.drawing.revision() == d);
    REQUIRE(s.viewport.revision() == v);
    REQUIRE(s.tools.previewRevision() == p);
    REQUIRE_FALSE(s.dirty());
}

TEST_CASE("AppState zoomText is a rounded percentage", "[app][status]")
{
    AppState s;
    s.viewport.setViewSize(2000, 2000);
    s.viewport.zoomAboutCenter(1.0f);
    REQUIRE(zoomText(s.viewport) == "100%");
    s.viewport.zoomAboutCenter(0.5f);
    REQUIRE(zoomText(s.viewport) == "50%");
    s.viewport.zoomAboutCenter(2.0f);
    REQUIRE(zoomText(s.viewport) == "200%");
    s.viewport.zoomAboutCenter(0.756f);
    REQUIRE(zoomText(s.viewport) == "76%");
}

TEST_CASE("AppState statusText describes the document", "[app][status]")
{
    AppState s;
    s.viewport.setViewSize(2000, 2000);
    s.viewport.zoomAboutCenter(1.0f);
    REQUIRE(statusText(s) == "Untitled  -  816 x 1056 px  -  100%  -  0 strokes");
    drawOneStroke(s);
    REQUIRE(statusText(s) == "* Untitled  -  816 x 1056 px  -  100%  -  1 stroke");
    drawOneStroke(s);
    REQUIRE(statusText(s) == "* Untitled  -  816 x 1056 px  -  100%  -  2 strokes");
}

TEST_CASE("AppState statusText follows a new document and the title", "[app][status]")
{
    AppState s;
    s.viewport.setViewSize(2000, 2000);
    s.newDocument(300, 200);
    REQUIRE(statusText(s).find("300 x 200 px") != std::string::npos);
    REQUIRE(statusText(s).find("100%") != std::string::npos); // a small page fits at 100%
    REQUIRE(statusText(s).rfind("Untitled", 0) == 0);
    REQUIRE(statusText(s).find("*") == std::string::npos);
}

TEST_CASE("AppState statusText does not contain the cursor position", "[app][status]")
{
    AppState s;
    s.setHover(250, 250);
    REQUIRE(statusText(s).find(cursorText(s)) == std::string::npos);
}

// ---- remembered path (Step 12) ----

TEST_CASE("AppState has no current path until the first save or open", "[app][path]")
{
    AppState s;
    REQUIRE(s.currentPath.empty());
    REQUIRE_FALSE(s.saveToCurrent()); // nothing to save to: the caller must ask
}

TEST_CASE("AppState remembers the path of a successful save", "[app][path]")
{
    const auto path = tempLitepaint("paint_test_path_save.litepaint");
    AppState s;
    drawOneStroke(s);
    REQUIRE(s.saveFile(path));
    REQUIRE(s.currentPath == path);
    std::filesystem::remove(path);
}

TEST_CASE("AppState saveToCurrent writes to the remembered path without asking", "[app][path]")
{
    const auto path = tempLitepaint("paint_test_path_current.litepaint");
    AppState s;
    drawOneStroke(s);
    REQUIRE(s.saveFile(path));
    drawOneStroke(s);
    REQUIRE(s.dirty());
    REQUIRE(s.saveToCurrent());
    REQUIRE_FALSE(s.dirty());
    AppState t;
    REQUIRE(t.openFile(path));
    REQUIRE(t.drawing.strokes().size() == 2); // the second save reached the same file
    std::filesystem::remove(path);
}

TEST_CASE("AppState remembers the path of a successful open", "[app][path]")
{
    const auto path = tempLitepaint("paint_test_path_open.litepaint");
    AppState w;
    drawOneStroke(w);
    REQUIRE(w.saveFile(path));
    AppState s;
    REQUIRE(s.openFile(path));
    REQUIRE(s.currentPath == path);
    drawOneStroke(s);
    REQUIRE(s.saveToCurrent()); // Ctrl+S after Open saves back into the opened file
    AppState t;
    REQUIRE(t.openFile(path));
    REQUIRE(t.drawing.strokes().size() == 2);
    std::filesystem::remove(path);
}

TEST_CASE("AppState a failed save or open keeps the old path", "[app][path]")
{
    const auto path = tempLitepaint("paint_test_path_keep.litepaint");
    AppState s;
    drawOneStroke(s);
    REQUIRE(s.saveFile(path));
    REQUIRE_FALSE(s.saveFile("/definitely/not/here/x.litepaint"));
    REQUIRE(s.currentPath == path);
    REQUIRE_FALSE(s.openFile("/definitely/not/here/x.litepaint"));
    REQUIRE(s.currentPath == path);
    std::filesystem::remove(path);
}

TEST_CASE("AppState Save As to a new path changes the remembered path", "[app][path]")
{
    const auto a = tempLitepaint("paint_test_path_a.litepaint");
    const auto b = tempLitepaint("paint_test_path_b.litepaint");
    AppState s;
    drawOneStroke(s);
    REQUIRE(s.saveFile(a));
    REQUIRE(s.saveFile(b)); // what Save As does
    REQUIRE(s.currentPath == b);
    REQUIRE(s.title == "paint_test_path_b.litepaint");
    std::filesystem::remove(a);
    std::filesystem::remove(b);
}

TEST_CASE("AppState a new document has no path, so Save asks where", "[app][path]")
{
    const auto path = tempLitepaint("paint_test_path_new.litepaint");
    AppState s;
    drawOneStroke(s);
    REQUIRE(s.saveFile(path));
    s.newDocument(640, 480);
    REQUIRE(s.currentPath.empty());
    REQUIRE_FALSE(s.saveToCurrent()); // it must not overwrite the earlier file
    std::filesystem::remove(path);
}

TEST_CASE("AppState a dropped file sets the remembered path too", "[app][path]")
{
    const auto path = tempLitepaint("paint_test_path_drop.litepaint");
    AppState w;
    drawOneStroke(w);
    REQUIRE(w.saveFile(path));
    AppState s;
    openDroppedGuarded(s, {path});
    REQUIRE(s.currentPath == path);
    std::filesystem::remove(path);
}
