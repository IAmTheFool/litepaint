// Variable page size: core/document/page_size.hpp, Drawing size, Viewport
// re-fit, file format v2, and New document in AppState.

// ---- parsePageSize and presets ----

TEST_CASE("parsePageSize accepts whole numbers from 1 to 8192", "[page]")
{
    REQUIRE(parsePageSize("1") == 1);
    REQUIRE(parsePageSize("816") == 816);
    REQUIRE(parsePageSize("8192") == 8192);
    REQUIRE(parsePageSize("  640 ") == 640);
    REQUIRE(parsePageSize("0042") == 42);
}

TEST_CASE("parsePageSize rejects everything else", "[page]")
{
    for (const char* bad : {"", " ", "0", "8193", "99999", "100000", "12a", "-5", "+5", "1e3", "3.5", "1 2", "٣"})
        REQUIRE_FALSE(parsePageSize(bad).has_value());
}

TEST_CASE("The page presets are in range and Letter is the default page", "[page]")
{
    for (const PagePreset& p : kPagePresets)
    {
        REQUIRE(p.width >= kMinPageSize);
        REQUIRE(p.width <= kMaxPageSize);
        REQUIRE(p.height >= kMinPageSize);
        REQUIRE(p.height <= kMaxPageSize);
    }
    REQUIRE(kPagePresets[0].width == static_cast<int>(kPageW));
    REQUIRE(kPagePresets[0].height == static_cast<int>(kPageH));
}

// ---- Drawing size ----

TEST_CASE("Drawing starts with the default page", "[page]")
{
    const Drawing d;
    REQUIRE(d.width() == 816);
    REQUIRE(d.height() == 1056);
}

TEST_CASE("Drawing setSize changes the page, keeps the strokes and bumps the revision", "[page]")
{
    Drawing d;
    d.addStroke(Stroke{{Point{900, 1200}, Point{950, 1250}}, Rgba8{}, 3.0f}); // outside a smaller page
    const unsigned rev = d.revision();
    d.setSize(400, 300);
    REQUIRE(d.width() == 400);
    REQUIRE(d.height() == 300);
    REQUIRE(d.strokes().size() == 1);
    REQUIRE(d.strokes()[0].pts[0].x == 900.0f); // not clipped or moved
    REQUIRE(d.revision() != rev);
}

TEST_CASE("Drawing setSize to the same size does nothing", "[page]")
{
    Drawing d;
    const unsigned rev = d.revision();
    d.setSize(816, 1056);
    REQUIRE(d.revision() == rev);
}

TEST_CASE("Drawing clamps the page size to 1..8192", "[page]")
{
    Drawing d;
    d.setSize(0, -4);
    REQUIRE(d.width() == 1);
    REQUIRE(d.height() == 1);
    d.setSize(100000, 9000);
    REQUIRE(d.width() == 8192);
    REQUIRE(d.height() == 8192);
}

TEST_CASE("Drawing reset gives an empty page of the new size with no history", "[page]")
{
    Drawing d;
    d.addStroke(Stroke{{Point{1, 1}, Point{5, 5}}, Rgba8{}, 3.0f});
    d.undo(); // leaves redo history
    d.addStroke(Stroke{{Point{2, 2}, Point{6, 6}}, Rgba8{}, 3.0f});
    d.reset(1920, 1080);
    REQUIRE(d.strokes().empty());
    REQUIRE_FALSE(d.canUndo());
    REQUIRE_FALSE(d.canRedo());
    REQUIRE(d.width() == 1920);
    REQUIRE(d.height() == 1080);
    REQUIRE_FALSE(d.strokeOpen());
}

TEST_CASE("Drawing setDocument replaces strokes and size together", "[page]")
{
    Drawing d;
    d.setDocument({Stroke{{Point{1, 1}}, Rgba8{}, 2.0f}}, 500, 400);
    REQUIRE(d.strokes().size() == 1);
    REQUIRE(d.width() == 500);
    REQUIRE(d.height() == 400);
}

// ---- Viewport ----

TEST_CASE("Viewport setDocSize fits the new page", "[page][viewport]")
{
    Viewport vp(kPageW, kPageH);
    vp.setViewSize(1000, 700);
    REQUIRE(vp.zoom() < 1.0f); // the Letter page does not fit at 100%
    vp.setDocSize(200, 100);
    REQUIRE(vp.docW() == 200.0f);
    REQUIRE(vp.docH() == 100.0f);
    REQUIRE(vp.zoom() == 1.0f); // a small page shows at 100%
    REQUIRE(vp.scrollX() == 0.0f);
    REQUIRE(vp.scrollY() == 0.0f);

    vp.setDocSize(4000, 3000);
    REQUIRE(near(vp.zoom(), (700 - 2 * kViewMargin) / 3000.0f, 0.0005f)); // height is the tight axis
}

TEST_CASE("Viewport setDocSize resets a scrolled view", "[page][viewport]")
{
    Viewport vp(4000, 4000);
    vp.setViewSize(500, 500);
    vp.zoomAboutCenter(2.0f);
    vp.beginPan(100, 100);
    vp.dragTo(0, 0);
    vp.endDrag();
    REQUIRE(vp.scrollX() > 0.0f);
    vp.setDocSize(5000, 5000);
    REQUIRE(vp.scrollX() == 0.0f);
    REQUIRE(vp.scrollY() == 0.0f);
}

TEST_CASE("Viewport setDocSize to the same size keeps the user's zoom", "[page][viewport]")
{
    Viewport vp(kPageW, kPageH);
    vp.setViewSize(1000, 700);
    vp.zoomAboutCenter(2.0f);
    const float z = vp.zoom();
    const unsigned rev = vp.revision();
    vp.setDocSize(kPageW, kPageH);
    REQUIRE(vp.zoom() == z);
    REQUIRE(vp.revision() == rev);
}

TEST_CASE("Viewport maps the page corner to document 0,0 for a non-default page", "[page][viewport]")
{
    Viewport vp(1920, 1080);
    vp.setViewSize(5000, 5000);
    const ViewGeometry g = vp.geometry();
    const Point p = vp.toDoc(g.offX + kViewMargin, g.offY + kViewMargin);
    REQUIRE(near(p.x, 0.0f));
    REQUIRE(near(p.y, 0.0f));
    const Point q = vp.toDoc(g.offX + kViewMargin + 1920 * vp.pxScale(), g.offY + kViewMargin + 1080 * vp.pxScale());
    REQUIRE(near(q.x, 1920.0f, 0.01f));
    REQUIRE(near(q.y, 1080.0f, 0.01f));
}

// ---- file format v2 ----

TEST_CASE("litepaint writes the current version with the page size", "[page][io]")
{
    Drawing d;
    d.setSize(1920, 1080);
    std::stringstream ss;
    litepaint::write(ss, d);
    std::string magic;
    int w = 0, h = 0;
    ss >> magic >> w >> h;
    REQUIRE(magic == "LITEPAINT3");
    REQUIRE(w == 1920);
    REQUIRE(h == 1080);
}

TEST_CASE("litepaint v2 round trip keeps the page size and the strokes", "[page][io]")
{
    Drawing a;
    a.setSize(1920, 1080);
    a.addStroke(Stroke{{Point{10, 10}, Point{1900, 1000}}, Rgba8{1, 2, 3, 100}, 5.0f});
    std::stringstream ss;
    litepaint::write(ss, a);
    Drawing b;
    REQUIRE(litepaint::read(ss, b));
    REQUIRE(b.width() == 1920);
    REQUIRE(b.height() == 1080);
    REQUIRE(b.strokes().size() == 1);
    REQUIRE(b.strokes()[0].pts[1].x == 1900.0f);
    REQUIRE(b.strokes()[0].color == Rgba8{1, 2, 3, 100});
}

TEST_CASE("litepaint still reads version 1 files as the default page", "[page][io]")
{
    std::istringstream v1("LITEPAINT1\n1\n10 20 30 255 4 2\n1 2\n3 4\n");
    Drawing d;
    d.setSize(2000, 2000); // whatever was open before must not leak into the loaded file
    REQUIRE(litepaint::read(v1, d));
    REQUIRE(d.width() == 816);
    REQUIRE(d.height() == 1056);
    REQUIRE(d.strokes().size() == 1);
    REQUIRE(d.strokes()[0].color == Rgba8{10, 20, 30, 255});
}

TEST_CASE("litepaint v2 rejects a bad page size and leaves the drawing alone", "[page][io]")
{
    Drawing d;
    d.addStroke(Stroke{{Point{1, 1}, Point{2, 2}}, Rgba8{}, 1.0f});
    const unsigned rev = d.revision();
    for (const char* bad : {"LITEPAINT2\n0 100\n0\n", "LITEPAINT2\n100 0\n0\n", "LITEPAINT2\n8193 100\n0\n",
                            "LITEPAINT2\n-5 100\n0\n", "LITEPAINT2\nabc 100\n0\n", "LITEPAINT2\n100\n", "LITEPAINT2\n"})
    {
        std::istringstream in(bad);
        REQUIRE_FALSE(litepaint::read(in, d));
    }
    REQUIRE(d.revision() == rev);
    REQUIRE(d.strokes().size() == 1);
    REQUIRE(d.width() == 816);
}

TEST_CASE("litepaint v2 rejects a truncated stroke list", "[page][io]")
{
    Drawing d;
    std::istringstream in("LITEPAINT2\n640 480\n1\n1 2 3 255 4 3\n1 1\n");
    REQUIRE_FALSE(litepaint::read(in, d));
    REQUIRE(d.width() == 816); // untouched
}

TEST_CASE("litepaint file on disk keeps the page size", "[page][io]")
{
    const auto path = (std::filesystem::temp_directory_path() / "paint_test_page_size.litepaint").string();
    Drawing a;
    a.reset(1024, 768);
    a.addStroke(Stroke{{Point{5, 5}, Point{50, 60}}, Rgba8{}, 2.0f});
    REQUIRE(litepaint::save(a, path));
    Drawing b;
    REQUIRE(litepaint::load(b, path));
    REQUIRE(b.width() == 1024);
    REQUIRE(b.height() == 768);
    std::filesystem::remove(path);
}

// ---- AppState ----

TEST_CASE("AppState newDocument makes an empty clean page of the chosen size", "[page][app]")
{
    AppState s;
    drawOneStroke(s);
    REQUIRE(s.dirty());
    s.newDocument(1920, 1080);
    REQUIRE(s.drawing.strokes().empty());
    REQUIRE_FALSE(s.drawing.canUndo());
    REQUIRE(s.drawing.width() == 1920);
    REQUIRE(s.drawing.height() == 1080);
    REQUIRE_FALSE(s.dirty());
    REQUIRE(s.title == "Untitled");
    REQUIRE(s.viewport.docW() == 1920.0f);
    REQUIRE(s.viewport.docH() == 1080.0f);
}

TEST_CASE("AppState newDocument re-fits the view to the new page", "[page][app]")
{
    AppState s;
    s.viewport.setViewSize(1000, 700);
    const float letterZoom = s.viewport.zoom();
    s.newDocument(300, 200);
    REQUIRE(s.viewport.zoom() == 1.0f);
    s.newDocument(816, 1056);
    REQUIRE(near(s.viewport.zoom(), letterZoom, 0.0001f));
}

TEST_CASE("AppState open updates the page size and the view", "[page][app]")
{
    const auto path = (std::filesystem::temp_directory_path() / "paint_test_open_size.litepaint").string();
    AppState w;
    w.newDocument(640, 480);
    drawOneStroke(w);
    REQUIRE(w.saveFile(path));

    AppState s;
    REQUIRE(s.openFile(path));
    REQUIRE(s.drawing.width() == 640);
    REQUIRE(s.drawing.height() == 480);
    REQUIRE(s.viewport.docW() == 640.0f);
    REQUIRE(s.viewport.docH() == 480.0f);
    REQUIRE_FALSE(s.dirty());
    std::filesystem::remove(path);
}

TEST_CASE("AppState a failed open leaves the page size alone", "[page][app]")
{
    AppState s;
    s.newDocument(640, 480);
    REQUIRE_FALSE(s.openFile("/definitely/not/here/x.litepaint"));
    REQUIRE(s.drawing.width() == 640);
    REQUIRE(s.viewport.docW() == 640.0f);
}

TEST_CASE("AppState New goes through the unsaved-changes question first", "[page][app]")
{
    AppState s;
    drawOneStroke(s);
    s.guard([&s] { s.openOverlay(Overlay::NewDialog); }); // what the New... button does
    REQUIRE(s.askingToSave());
    REQUIRE_FALSE(s.overlays().isOpen(Overlay::NewDialog));
    s.cancelPending();
    REQUIRE_FALSE(s.overlays().isOpen(Overlay::NewDialog));

    s.guard([&s] { s.openOverlay(Overlay::NewDialog); });
    s.proceed(); // Don't save
    REQUIRE(s.overlays().isOpen(Overlay::NewDialog));

    AppState clean;
    clean.guard([&clean] { clean.openOverlay(Overlay::NewDialog); });
    REQUIRE(clean.overlays().isOpen(Overlay::NewDialog)); // nothing to lose: straight to the size dialog
}

TEST_CASE("AppState opens and closes the New dialog and counts the openings", "[page][app]")
{
    AppState s;
    REQUIRE_FALSE(s.overlays().isOpen(Overlay::NewDialog));
    const unsigned n = s.overlays().openings(Overlay::NewDialog);
    s.openOverlay(Overlay::NewDialog);
    REQUIRE(s.overlays().isOpen(Overlay::NewDialog));
    REQUIRE(s.overlays().openings(Overlay::NewDialog) != n);
    s.closeOverlay(Overlay::NewDialog);
    REQUIRE_FALSE(s.overlays().isOpen(Overlay::NewDialog));
}

TEST_CASE("Strokes drawn on one page size survive a resize and stay saveable", "[page][app]")
{
    const auto path = (std::filesystem::temp_directory_path() / "paint_test_resize.litepaint").string();
    AppState s;
    drawOneStroke(s);
    s.drawing.setSize(100, 100);
    s.syncViewportToDrawing();
    REQUIRE(s.drawing.strokes().size() == 1);
    REQUIRE(s.dirty()); // the size change is a change
    REQUIRE(s.saveFile(path));
    AppState t;
    REQUIRE(t.openFile(path));
    REQUIRE(t.drawing.width() == 100);
    REQUIRE(t.drawing.strokes().size() == 1);
    std::filesystem::remove(path);
}
