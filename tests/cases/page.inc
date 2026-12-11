// Variable page size: core/document/page_size.hpp, the Artwork's size, Viewport
// re-fit, and New document in AppState.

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

// ---- the Artwork's size ----

TEST_CASE("The new picture is the default page, white", "[page]")
{
    const Artwork a;
    REQUIRE(a.width() == 816);
    REQUIRE(a.height() == 1056);
    REQUIRE(isBlank(a.bitmap()));
}

TEST_CASE("Artwork reset sets the size, clamped to 1..8192", "[page]")
{
    Artwork a;
    a.reset(1920, 1080);
    REQUIRE(a.width() == 1920);
    REQUIRE(a.height() == 1080);
    a.reset(0, -4);
    REQUIRE(a.width() == 1);
    REQUIRE(a.height() == 1);
    a.reset(100000, 9000);
    REQUIRE(a.width() == 8192);
    REQUIRE(a.height() == 8192);
}

TEST_CASE("The biggest picture is 8192 x 8192, 268 MB of pixels", "[page]")
{
    REQUIRE(kMaxPageSize == 8192);
    REQUIRE(static_cast<std::size_t>(kMaxPageSize) * kMaxPageSize * sizeof(Rgba8) == 268'435'456u);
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

// ---- AppState ----

TEST_CASE("AppState newDocument makes an empty clean page of the chosen size", "[page][app]")
{
    AppState s;
    s.ports.useImageCodec(&testCodec());
    drawOneStroke(s);
    REQUIRE(s.dirty());
    s.newDocument(1920, 1080);
    REQUIRE(isBlank(s.artwork.bitmap()));
    REQUIRE_FALSE(s.artwork.canUndo());
    REQUIRE(s.artwork.width() == 1920);
    REQUIRE(s.artwork.height() == 1080);
    REQUIRE_FALSE(s.dirty());
    REQUIRE(s.title == "Untitled");
    REQUIRE(s.viewport.docW() == 1920.0f);
    REQUIRE(s.viewport.docH() == 1080.0f);
}

TEST_CASE("AppState newDocument re-fits the view to the new page", "[page][app]")
{
    AppState s;
    s.ports.useImageCodec(&testCodec());
    s.viewport.setViewSize(1000, 700);
    const float letterZoom = s.viewport.zoom();
    s.newDocument(300, 200);
    REQUIRE(s.viewport.zoom() == 1.0f);
    s.newDocument(816, 1056);
    REQUIRE(near(s.viewport.zoom(), letterZoom, 0.0001f));
}

TEST_CASE("AppState open updates the page size and the view", "[page][app]")
{
    const std::string path = tempPath("paint_test_open_size.png");
    FakeCodec codec;
    AppState w;
    w.ports.useImageCodec(&testCodec());
    w.ports.useImageCodec(&codec);
    w.newDocument(640, 480);
    drawOneStroke(w);
    REQUIRE(w.saveFile(path));

    AppState s;

    s.ports.useImageCodec(&testCodec());
    s.ports.useImageCodec(&codec);
    REQUIRE(s.openFile(path));
    REQUIRE(s.artwork.width() == 640);
    REQUIRE(s.artwork.height() == 480);
    REQUIRE(s.viewport.docW() == 640.0f);
    REQUIRE(s.viewport.docH() == 480.0f);
    REQUIRE_FALSE(s.dirty());
    std::filesystem::remove(path);
}

TEST_CASE("AppState a failed open leaves the page size alone", "[page][app]")
{
    AppState s;
    s.ports.useImageCodec(&testCodec());
    s.newDocument(640, 480);
    REQUIRE_FALSE(s.openFile("/definitely/not/here/x.png"));
    REQUIRE(s.artwork.width() == 640);
    REQUIRE(s.viewport.docW() == 640.0f);
}

TEST_CASE("AppState New goes through the unsaved-changes question first", "[page][app]")
{
    AppState s;
    s.ports.useImageCodec(&testCodec());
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

    clean.ports.useImageCodec(&testCodec());
    clean.guard([&clean] { clean.openOverlay(Overlay::NewDialog); });
    REQUIRE(clean.overlays().isOpen(Overlay::NewDialog)); // nothing to lose: straight to the size dialog
}

TEST_CASE("AppState opens and closes the New dialog and counts the openings", "[page][app]")
{
    AppState s;
    s.ports.useImageCodec(&testCodec());
    REQUIRE_FALSE(s.overlays().isOpen(Overlay::NewDialog));
    const unsigned n = s.overlays().openings(Overlay::NewDialog);
    s.openOverlay(Overlay::NewDialog);
    REQUIRE(s.overlays().isOpen(Overlay::NewDialog));
    REQUIRE(s.overlays().openings(Overlay::NewDialog) != n);
    s.closeOverlay(Overlay::NewDialog);
    REQUIRE_FALSE(s.overlays().isOpen(Overlay::NewDialog));
}
