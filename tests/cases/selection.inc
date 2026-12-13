// core/selection/: the mask and the floating selection.
TEST_CASE("Selection mask: rect clips, polygon fills, invert complements", "[selection]")
{
    const IRect canvas{0, 0, 10, 10};
    REQUIRE(SelectionMask::rect(IRect{-5, -5, 3, 3}, canvas).box() == IRect{0, 0, 3, 3});

    const std::array<raster::Vertex, 3> tri{{{1, 1}, {8, 1}, {1, 8}}};
    const SelectionMask m = SelectionMask::polygon(tri, canvas);
    REQUIRE(m.contains(1, 8));
    REQUIRE(m.contains(3, 3));
    REQUIRE_FALSE(m.contains(8, 8));

    const SelectionMask inv = m.inverted(canvas);
    for (int y = 0; y < 10; ++y)
        for (int x = 0; x < 10; ++x)
            REQUIRE(inv.contains(x, y) != m.contains(x, y));
}

TEST_CASE("Floating selection: move, copy, transparency, cancel", "[selection]")
{
    const Rgba8 red{255, 0, 0, 255}, white{255, 255, 255, 255};
    Artwork art(16, 16);
    art.beginEdit();
    art.touch(IRect{1, 1, 3, 3});
    art.pixels().fillRect(IRect{1, 1, 3, 3}, red);
    art.changed(IRect{1, 1, 3, 3});
    art.commitEdit();
    const Bitmap before = art.bitmap();
    const SelectionMask mask = SelectionMask::rect(IRect{0, 0, 4, 4}, art.bitmap().bounds());
    FloatingSelection sel;

    // lift then drop is the identity and records nothing
    const unsigned revision = art.revision();
    REQUIRE(sel.lift(art, mask, white));
    sel.commit(art);
    REQUIRE(art.bitmap() == before);
    REQUIRE(art.revision() == revision);

    // a move in several steps is one undo step
    sel.lift(art, mask, white);
    sel.moveTo(art, 5, 5);
    sel.moveTo(art, 8, 8);
    sel.commit(art);
    REQUIRE(art.bitmap().at(9, 9) == red);
    REQUIRE(art.bitmap().at(1, 1) == white);
    REQUIRE(art.undo());
    REQUIRE(art.bitmap() == before);

    // Ctrl+drag keeps the original
    sel.lift(art, mask, white);
    sel.stamp(art);
    sel.moveTo(art, 8, 8);
    sel.commit(art);
    REQUIRE(art.bitmap().at(1, 1) == red);
    REQUIRE(art.bitmap().at(9, 9) == red);
    art.undo();

    // transparent: white pixels of the selection do not cover
    sel.lift(art, mask, white);
    sel.setTransparent(art, white);
    sel.stamp(art);
    sel.moveTo(art, 0, 1);
    REQUIRE(art.bitmap().at(1, 1) == red);
    sel.cancel(art);
    REQUIRE(art.bitmap() == before);

    // off the picture and back loses nothing
    sel.lift(art, mask, white);
    sel.moveTo(art, -100, -100);
    sel.moveTo(art, 0, 0);
    sel.commit(art);
    REQUIRE(art.bitmap() == before);
}

TEST_CASE("Select tool: drag a box, move it, Esc and Delete", "[selection]")
{
    const Rgba8 red{255, 0, 0, 255}, white{255, 255, 255, 255};
    Artwork art(16, 16);
    art.beginEdit();
    art.touch(IRect{1, 1, 3, 3});
    art.pixels().fillRect(IRect{1, 1, 3, 3}, red);
    art.commitEdit();
    const Bitmap before = art.bitmap();
    Brush brush;
    ToolContext ctx{art, brush, 1.0f};
    SelectTool tool;
    const PointerInfo left{};
    auto drag = [&](Point a, Point b) {
        tool.pointerDown(ctx, a, left);
        tool.pointerUp(ctx, b, left);
    };

    drag({0, 0}, {4, 4});
    REQUIRE_FALSE(tool.hasPending());
    drag({2, 2}, {10, 10});
    REQUIRE(tool.hasPending());
    REQUIRE(art.bitmap().at(9, 9) == red);
    REQUIRE(tool.onKey(ctx, ToolKeyEvent{ToolKey::Escape, PointerMods{}}));
    REQUIRE(art.bitmap() == before);

    drag({0, 0}, {4, 4});
    REQUIRE(tool.onKey(ctx, ToolKeyEvent{ToolKey::Delete, PointerMods{}}));
    REQUIRE(art.bitmap().at(1, 1) == white);
    REQUIRE_FALSE(tool.hasPending());
    REQUIRE(art.undo());
    REQUIRE(art.bitmap() == before);
}

TEST_CASE("Selection commands: invert, crop with undo, transparent", "[selection]")
{
    const Rgba8 red{255, 0, 0, 255}, white{255, 255, 255, 255};
    AppState state;
    Artwork& art = state.artwork;
    const int w = art.width(), h = art.height();
    art.beginEdit();
    art.touch(IRect{1, 1, 3, 3});
    art.pixels().fillRect(IRect{1, 1, 3, 3}, red);
    art.commitEdit();

    selectAll(state);
    REQUIRE(canCrop(state));
    invertSelection(state); // inverted "all" is nothing
    REQUIRE_FALSE(canCrop(state));

    SelectTool& tool = *activeSelection(state);
    ToolContext ctx = state.toolContext();
    tool.pointerDown(ctx, Point{0, 0}, PointerInfo{});
    tool.pointerUp(ctx, Point{4, 4}, PointerInfo{});
    cropToSelection(state);
    REQUIRE(art.width() == 4);
    REQUIRE(art.bitmap().at(1, 1) == red);
    REQUIRE(state.undo());
    REQUIRE((art.width() == w && art.height() == h));
    REQUIRE(state.redo());
    REQUIRE(art.width() == 4);
    state.undo();

    toggleTransparentSelection(state);
    REQUIRE(transparentSelection(state));
    invertSelection(state); // nothing selected: everything
    REQUIRE(state.toolKey(ToolKeyEvent{ToolKey::Delete, PointerMods{}}));
    REQUIRE(art.bitmap().at(1, 1) == white);
}

TEST_CASE("Clipboard: cut, paste, and a paste larger than the page", "[selection]")
{
    struct FakeClipboard final : ClipboardPort
    {
        std::optional<RasterImage> image;
        bool hasImage() override { return image.has_value(); }
        std::optional<RasterImage> getImage() override { return image; }
        ClipboardStore setImage(const RasterImage& in) override
        {
            image = in;
            return ClipboardStore::System;
        }
        std::string getText() override { return {}; }
        void setText(const std::string&) override {}
    };
    const Rgba8 red{255, 0, 0, 255};
    FakeClipboard clipboard;
    AppState state;
    state.ports.useClipboard(&clipboard);
    Artwork& art = state.artwork;
    const int w = art.width(), h = art.height();
    art.beginEdit();
    art.touch(IRect{0, 0, 2, 2});
    art.pixels().fillRect(IRect{0, 0, 2, 2}, red);
    art.commitEdit();
    const Bitmap before = art.bitmap();

    selectAll(state);
    cutSelection(state);
    REQUIRE(art.bitmap().at(0, 0) != red);
    pasteClipboard(state);
    state.finishToolWork();
    REQUIRE(art.bitmap() == before);

    clipboard.image = Bitmap(w + 5, h + 3, red).toImage();
    pasteClipboard(state);
    REQUIRE(state.overlays().isOpen(Overlay::ConfirmEnlarge));
    REQUIRE(art.width() == w); // nothing happens before the answer
    answerEnlarge(state, true);
    state.finishToolWork();
    REQUIRE((art.width() == w + 5 && art.height() == h + 3));
    REQUIRE(state.undo()); // the paste
    REQUIRE(state.undo()); // the enlargement
    REQUIRE(art.bitmap() == before);
}

TEST_CASE("Selection transforms: rotate, flip, invert, whole page", "[selection]")
{
    const Rgba8 red{255, 0, 0, 255}, cyan{0, 255, 255, 255};
    AppState state;
    state.newDocument(20, 10);
    Artwork& art = state.artwork;
    art.beginEdit();
    art.touch(IRect{2, 2, 3, 3});
    art.pixels().at(2, 2) = red;
    art.commitEdit();
    const Bitmap before = art.bitmap();

    selectAll(state);
    transformSelection(state, Transform::RotateRight);
    REQUIRE((art.width() == 10 && art.height() == 20));
    REQUIRE(art.bitmap().at(7, 2) == red);
    REQUIRE(state.undo());
    REQUIRE(art.bitmap() == before);

    SelectTool& tool = *activeSelection(state);
    ToolContext ctx = state.toolContext();
    tool.deactivate(ctx);
    tool.pointerDown(ctx, Point{2, 2}, PointerInfo{});
    tool.pointerUp(ctx, Point{8, 4}, PointerInfo{});
    transformSelection(state, Transform::RotateRight);
    transformSelection(state, Transform::RotateLeft);
    REQUIRE(art.bitmap() == before);
    transformSelection(state, Transform::FlipHorizontal);
    transformSelection(state, Transform::InvertColors);
    REQUIRE(art.bitmap().at(7, 2) == cyan);
    state.finishToolWork();
    REQUIRE(state.undo()); // one step for the whole session
    REQUIRE(art.bitmap() == before);
}

TEST_CASE("Free-form select: loop, delete, invert, crop", "[selection]")
{
    const Rgba8 red{255, 0, 0, 255}, white{255, 255, 255, 255};
    AppState state;
    state.newDocument(20, 20);
    Artwork& art = state.artwork;
    art.beginEdit();
    art.touch(art.bitmap().bounds());
    art.pixels().fill(red);
    art.changed(art.bitmap().bounds());
    art.commitEdit();
    const Bitmap before = art.bitmap();

    state.selectTool(ToolId::FreeSelect);
    auto loop = [&] {
        SelectTool& tool = *activeSelection(state);
        ToolContext ctx = state.toolContext();
        tool.deactivate(ctx);
        tool.pointerDown(ctx, Point{0, 0}, PointerInfo{});
        tool.pointerMove(ctx, Point{15, 0}, PointerInfo{});
        tool.pointerUp(ctx, Point{0, 15}, PointerInfo{});
    };

    loop();
    REQUIRE(state.toolKey(ToolKeyEvent{ToolKey::Delete, PointerMods{}}));
    REQUIRE(art.bitmap().at(2, 2) == white);
    REQUIRE(art.bitmap().at(14, 14) == red);
    state.undo();

    loop();
    invertSelection(state);
    REQUIRE(state.toolKey(ToolKeyEvent{ToolKey::Delete, PointerMods{}}));
    REQUIRE(art.bitmap().at(2, 2) == red);
    REQUIRE(art.bitmap().at(14, 14) == white);
    state.undo();

    loop();
    cropToSelection(state);
    REQUIRE(art.width() == 16);
    REQUIRE(art.bitmap().at(2, 2) == red);
    REQUIRE(art.bitmap().at(14, 14) == white);
    state.undo();
    REQUIRE(art.bitmap() == before);
}

TEST_CASE("Selection handles: stretch, shrink and grow back, Shift", "[selection]")
{
    REQUIRE(stretched(IRect{0, 0, 10, 5}, Handle{1, 1}, Point{20, 6}, true) == IRect{0, 0, 20, 10});
    REQUIRE(stretched(IRect{5, 5, 10, 10}, Handle{-1, 0}, Point{30, 0}, false) == IRect{9, 5, 10, 10});

    const Rgba8 red{255, 0, 0, 255};
    Artwork art(64, 64);
    art.beginEdit();
    art.touch(IRect{8, 8, 16, 16});
    art.pixels().fillRect(IRect{8, 8, 16, 16}, red);
    art.changed(IRect{8, 8, 16, 16});
    art.commitEdit();
    const Bitmap before = art.bitmap();
    Brush brush;
    ToolContext ctx{art, brush, 1.0f};
    SelectTool tool;
    auto drag = [&](Point a, Point b) {
        tool.pointerDown(ctx, a, PointerInfo{});
        tool.pointerUp(ctx, b, PointerInfo{});
    };

    drag({8, 8}, {16, 16});
    drag({16, 16}, {32, 32});
    REQUIRE(art.bitmap().at(30, 30) == red);
    drag({32, 32}, {9, 9});
    drag({9, 9}, {16, 16});
    REQUIRE(art.bitmap() == before);
}

TEST_CASE("Selection context menu: only for selection tools, rows act", "[selection]")
{
    AppState state;
    openSelectionMenu(state, 10, 10, 800, 600);
    REQUIRE_FALSE(state.overlays().isOpen(Overlay::Popup));

    state.selectTool(ToolId::Select);
    openSelectionMenu(state, 790, 590, 800, 600);
    REQUIRE(state.popup().items.size() == 13);
    REQUIRE(state.popup().x == 800 - kMenuWidth);
    REQUIRE_FALSE(state.popup().items[0].enabled()); // Cut: nothing selected
    state.runContextItem(4);                         // Select All
    REQUIRE_FALSE(state.overlays().isOpen(Overlay::Popup));
    REQUIRE(hasSelection(state));
}

TEST_CASE("Paste from a file and a bad path", "[selection]")
{
    AppState state;
    const Bitmap before = state.artwork.bitmap();
    pasteFromFile(state, "no-such-file.png");
    REQUIRE(state.artwork.bitmap() == before);
    state.selectTool(ToolId::Select);
    REQUIRE_FALSE(copySelectionToFile(state, "unused.png")); // nothing selected
}

TEST_CASE("Marching ants change the overlay", "[selection]")
{
    AppState state;
    selectAll(state);
    SelectTool& tool = *activeSelection(state);
    const ToolContext ctx = state.toolContext();
    ToolOverlay first, second;
    tool.overlay(ctx, first);
    tool.march();
    tool.overlay(ctx, second);
    REQUIRE_FALSE(first == second);
}

TEST_CASE("Stretch resampling golden, keep-size paste, status size", "[selection]")
{
    const Rgba8 a{255, 0, 0, 255}, b{0, 255, 0, 255}, c{0, 0, 255, 255}, d{0, 0, 0, 255};
    Artwork art(8, 8);
    Bitmap src(2, 2, a);
    src.at(1, 0) = b;
    src.at(0, 1) = c;
    src.at(1, 1) = d;
    FloatingSelection sel;
    sel.paste(art, src, 0, 0);
    sel.resize(art, IRect{0, 0, 3, 3});
    const Rgba8 golden[3][3] = {{a, a, b}, {a, a, b}, {c, c, d}};
    for (int y = 0; y < 3; ++y)
        for (int x = 0; x < 3; ++x)
            REQUIRE(art.bitmap().at(x, y) == golden[y][x]);

    AppState state;
    state.newDocument(10, 10);
    pasteImage(state, Bitmap(20, 4, a));
    answerEnlarge(state, false);
    REQUIRE(state.artwork.width() == 10);
    tickSelection(state);
    REQUIRE(selectionText(state) == "20 x 4px");
    state.finishToolWork();
    tickSelection(state);
    REQUIRE(selectionText(state).empty());
}
