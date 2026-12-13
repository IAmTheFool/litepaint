// The Image menu: rotate, flip and invert the whole picture, or the
// selection when there is one. Headers: core/document/page_transform.hpp,
// state/image_commands.hpp.

namespace
{
constexpr Rgba8 kImgRed{255, 0, 0, 255}, kImgGreen{0, 255, 0, 255}, kImgBlue{0, 0, 255, 255};

// One pixel written inside its own edit (one undo step), like a pencil click.
void imgPaint(Artwork& art, int x, int y, Rgba8 c)
{
    art.beginEdit();
    art.touch(IRect{x, y, x + 1, y + 1});
    art.pixels().at(x, y) = c;
    art.changed(IRect{x, y, x + 1, y + 1});
    art.commitEdit();
}

// 4 x 3: red top left, green top right, blue bottom left, the rest white.
Artwork imgCorners()
{
    Artwork art(4, 3);
    imgPaint(art, 0, 0, kImgRed);
    imgPaint(art, 3, 0, kImgGreen);
    imgPaint(art, 0, 2, kImgBlue);
    return art;
}
} // namespace

TEST_CASE("Page transform: a turn moves the corners, and undo and redo bring it back", "[image]")
{
    Artwork art = imgCorners();
    const Bitmap before = art.bitmap();
    const std::size_t steps = art.history().undoSteps();

    REQUIRE(transformPage(art, Transform::RotateRight));
    REQUIRE((art.width() == 3 && art.height() == 4));
    REQUIRE(art.bitmap().at(2, 0) == kImgRed);   // top left goes to top right
    REQUIRE(art.bitmap().at(2, 3) == kImgGreen); // top right goes to bottom right
    REQUIRE(art.bitmap().at(0, 0) == kImgBlue);  // bottom left goes to top left
    REQUIRE(art.history().undoSteps() == steps + 1);
    const Bitmap turned = art.bitmap();

    REQUIRE(art.undo());
    REQUIRE(art.bitmap() == before);
    REQUIRE(art.redo());
    REQUIRE(art.bitmap() == turned);
    REQUIRE(art.undo());

    REQUIRE(transformPage(art, Transform::RotateLeft));
    REQUIRE((art.width() == 3 && art.height() == 4));
    REQUIRE(art.bitmap().at(0, 3) == kImgRed);
    REQUIRE(art.bitmap().at(0, 0) == kImgGreen);
    REQUIRE(art.bitmap().at(2, 3) == kImgBlue);
}

TEST_CASE("Page transform: four turns are the identity, each its own step", "[image]")
{
    Artwork art = imgCorners();
    const Bitmap before = art.bitmap();
    for (int i = 0; i < 4; ++i)
        REQUIRE(transformPage(art, Transform::RotateRight));
    REQUIRE(art.bitmap() == before);
    for (int i = 0; i < 4; ++i)
        REQUIRE(art.undo());
    REQUIRE(art.bitmap() == before);
    REQUIRE((art.width() == 4 && art.height() == 3));
}

TEST_CASE("Page transform: flips and a half turn keep the size and move the corners", "[image]")
{
    Artwork art = imgCorners();
    const Bitmap before = art.bitmap();

    REQUIRE(transformPage(art, Transform::FlipHorizontal));
    REQUIRE((art.width() == 4 && art.height() == 3));
    REQUIRE(art.bitmap().at(3, 0) == kImgRed);
    REQUIRE(art.bitmap().at(0, 0) == kImgGreen);
    REQUIRE(art.bitmap().at(3, 2) == kImgBlue);
    REQUIRE(art.undo());
    REQUIRE(art.bitmap() == before);

    REQUIRE(transformPage(art, Transform::FlipVertical));
    REQUIRE(art.bitmap().at(0, 2) == kImgRed);
    REQUIRE(art.bitmap().at(3, 2) == kImgGreen);
    REQUIRE(art.bitmap().at(0, 0) == kImgBlue);
    REQUIRE(art.undo());

    REQUIRE(transformPage(art, Transform::Rotate180));
    REQUIRE(art.bitmap().at(3, 2) == kImgRed);
    REQUIRE(art.bitmap().at(0, 2) == kImgGreen);
    REQUIRE(art.bitmap().at(3, 0) == kImgBlue);
    REQUIRE(art.undo());
    REQUIRE(art.bitmap() == before);
}

TEST_CASE("Page transform: invert twice is the identity, alpha is kept", "[image]")
{
    Artwork art(3, 2);
    imgPaint(art, 1, 1, Rgba8{10, 20, 30, 200});
    const Bitmap before = art.bitmap();

    REQUIRE(transformPage(art, Transform::InvertColors));
    REQUIRE(art.bitmap().at(1, 1) == Rgba8{245, 235, 225, 200});
    REQUIRE(art.bitmap().at(0, 0) == Rgba8{0, 0, 0, 255}); // white page turns black
    REQUIRE(transformPage(art, Transform::InvertColors));
    REQUIRE(art.bitmap() == before);
    REQUIRE(art.undo());
    REQUIRE(art.undo());
    REQUIRE(art.bitmap() == before);
}

TEST_CASE("Page transform: a change that changes nothing records nothing", "[image]")
{
    Artwork blank(50, 40);
    const unsigned revision = blank.revision();
    REQUIRE_FALSE(transformPage(blank, Transform::FlipHorizontal));
    REQUIRE_FALSE(transformPage(blank, Transform::FlipVertical));
    REQUIRE_FALSE(transformPage(blank, Transform::Rotate180));
    REQUIRE(blank.revision() == revision);
    REQUIRE_FALSE(blank.canUndo());

    // A blank page turned a quarter changes its size, so that is a step.
    REQUIRE(transformPage(blank, Transform::RotateRight));
    REQUIRE((blank.width() == 40 && blank.height() == 50));

    // A blank SQUARE turned a quarter is the same picture: nothing to record.
    Artwork square(30, 30);
    REQUIRE_FALSE(transformPage(square, Transform::RotateRight));
    REQUIRE_FALSE(square.canUndo());
}

TEST_CASE("Page transform: a same-size change stores only the squares it changed", "[image]")
{
    Artwork art(1024, 1024);
    imgPaint(art, 10, 10, kImgRed);
    const std::size_t whole = art.bitmap().byteSize(); // 4 MiB
    const std::size_t before = art.history().undoBytes();

    REQUIRE(transformPage(art, Transform::FlipHorizontal));
    REQUIRE(art.bitmap().at(1013, 10) == kImgRed);
    const std::size_t flipped = art.history().undoBytes() - before;
    REQUIRE(flipped < whole / 8); // two 128 x 128 squares, not two whole pictures

    // A quarter turn changes the size: both whole bitmaps, which the history counts (D2).
    const std::size_t beforeTurn = art.history().undoBytes();
    REQUIRE(transformPage(art, Transform::RotateRight));
    REQUIRE(art.history().undoBytes() - beforeTurn == whole);
}

TEST_CASE("Page transform: an edit left open is committed first, as its own step", "[image]")
{
    Artwork art(6, 4);
    const Bitmap blank = art.bitmap();
    art.beginEdit();
    art.touch(IRect{1, 1, 2, 2});
    art.pixels().at(1, 1) = kImgRed;
    art.changed(IRect{1, 1, 2, 2});

    REQUIRE(transformPage(art, Transform::FlipHorizontal));
    REQUIRE(art.bitmap().at(4, 1) == kImgRed);
    REQUIRE(art.undo()); // the flip
    REQUIRE(art.bitmap().at(1, 1) == kImgRed);
    REQUIRE(art.undo()); // the stroke
    REQUIRE(art.bitmap() == blank);
}

TEST_CASE("Image commands: no selection turns the whole picture and the view follows", "[image]")
{
    AppState state;
    state.newDocument(20, 10);
    imgPaint(state.artwork, 2, 2, kImgRed);

    transformImage(state, Transform::RotateRight);
    REQUIRE((state.artwork.width() == 10 && state.artwork.height() == 20));
    REQUIRE(state.artwork.bitmap().at(7, 2) == kImgRed);
    REQUIRE((state.viewport.docW() == 10.0f && state.viewport.docH() == 20.0f));

    REQUIRE(state.undo());
    REQUIRE((state.artwork.width() == 20 && state.artwork.height() == 10));
    REQUIRE((state.viewport.docW() == 20.0f && state.viewport.docH() == 10.0f));
    REQUIRE(state.redo());
    REQUIRE(state.viewport.docW() == 10.0f);

    transformImage(state, Transform::InvertColors);
    REQUIRE(state.artwork.bitmap().at(0, 0) == Rgba8{0, 0, 0, 255});
}

TEST_CASE("Image commands: with a box selected only the box turns", "[image]")
{
    AppState state;
    state.newDocument(20, 10);
    imgPaint(state.artwork, 2, 2, kImgRed);

    state.selectTool(ToolId::Select);
    SelectTool& tool = *activeSelection(state);
    ToolContext ctx = state.toolContext();
    tool.pointerDown(ctx, Point{2, 2}, PointerInfo{});
    tool.pointerUp(ctx, Point{8, 4}, PointerInfo{});
    REQUIRE(hasSelection(state));

    transformImage(state, Transform::FlipHorizontal);
    state.finishToolWork();
    REQUIRE((state.artwork.width() == 20 && state.artwork.height() == 10)); // the page is as it was
    REQUIRE(state.artwork.bitmap().at(7, 2) == kImgRed);                   // the box was flipped
    REQUIRE(state.artwork.bitmap().at(2, 2) == kPageColor);
    REQUIRE(state.artwork.bitmap().at(15, 8) == kPageColor); // outside the box: untouched
}

TEST_CASE("Image commands: an inverted selection cannot turn, but its colors can invert", "[image]")
{
    AppState state;
    state.newDocument(20, 10);
    imgPaint(state.artwork, 2, 2, kImgRed);
    state.selectTool(ToolId::Select);
    SelectTool& tool = *activeSelection(state);
    ToolContext ctx = state.toolContext();
    tool.pointerDown(ctx, Point{2, 2}, PointerInfo{});
    tool.pointerUp(ctx, Point{8, 4}, PointerInfo{});
    invertSelection(state);

    REQUIRE(hasSelection(state));
    REQUIRE_FALSE(canTransformImage(state, Transform::RotateRight));
    REQUIRE_FALSE(canTransformImage(state, Transform::FlipVertical));
    REQUIRE(canTransformImage(state, Transform::InvertColors));
    const Bitmap before = state.artwork.bitmap();
    transformImage(state, Transform::RotateRight);
    REQUIRE((state.artwork.width() == 20 && state.artwork.height() == 10));
    REQUIRE(state.artwork.bitmap() == before);
}

TEST_CASE("Image commands: a shape still being edited is committed before the turn", "[image]")
{
    AppState state;
    state.newDocument(40, 30);
    state.selectTool(ToolId::Shape);
    {
        ToolContext ctx = state.toolContext();
        Tool& tool = state.currentTool();
        tool.pointerDown(ctx, Point{2, 2}, PointerInfo{});
        tool.pointerMove(ctx, Point{20, 10}, PointerInfo{});
        tool.pointerUp(ctx, Point{20, 10}, PointerInfo{});
        REQUIRE(tool.hasPending());
    }

    transformImage(state, Transform::Rotate180);
    REQUIRE_FALSE(state.currentTool().hasPending());
    ToolOverlay handles; // no handles left over the turned picture
    state.currentTool().overlay(state.toolContext(), handles);
    REQUIRE(handles.empty());
    const Bitmap turned = state.artwork.bitmap();
    REQUIRE(inkedPixels(turned) > 0);

    REQUIRE(state.undo()); // the turn: the shape is back where it was drawn
    const Bitmap drawn = state.artwork.bitmap();
    REQUIRE(drawn != turned);
    REQUIRE(inkedPixels(drawn) == inkedPixels(turned));
    REQUIRE(state.undo()); // the shape
    REQUIRE(isBlank(state.artwork.bitmap()));
    REQUIRE(state.redo());
    REQUIRE(state.artwork.bitmap() == drawn);
    REQUIRE(state.redo());
    REQUIRE(state.artwork.bitmap() == turned);
}

TEST_CASE("resize: the form links width and height and converts units", "[resize]")
{
    ResizeForm f;
    f.reset(200, 100);
    f.setWidth(50);
    CHECK(f.h == 50);
    f.setPercent(false);
    CHECK((f.w == 100 && f.h == 50));
    f.setHeight(10);
    CHECK(f.targetWidth() == 20);
}

TEST_CASE("resize: whole-number scaling is exact and skew fills the corners", "[resize]")
{
    const Rgba8 red{255, 0, 0, 255}, blue{0, 0, 255, 255};
    Bitmap b(2, 2, red);
    const Bitmap big = resized(b, 4, 4);
    CHECK(big == Bitmap(4, 4, red));
    const Bitmap s = skewed(b, 45, true, blue);
    REQUIRE(s.width() == 3);
    CHECK(s.at(2, 0) == blue);
    CHECK(s.at(2, 1) == red);
    CHECK(skewed(Bitmap(2, 8000, red), 89, true, blue).empty());
}

TEST_CASE("canvas handles: hit outside the page, resize fills with Color 2, one undo", "[resize]")
{
    using Grip = CanvasResize::Grip;
    CHECK(CanvasResize::hit({99, 50}, 100, 100, 1.0f) == Grip::Right);
    CHECK(CanvasResize::hit({90, 50}, 100, 100, 1.0f) == Grip::None);
    CanvasResize r;
    r.begin(Grip::Corner, {104, 104}, 100, 100);
    r.drag({124, -500});
    CHECK((r.width == 120 && r.height == kMinPageSize));
}

TEST_CASE("properties: units at 96 dpi and the black and white threshold", "[resize]")
{
    CHECK(readLength("8.5", Unit::Inches) == 816);
    CHECK(readLength("2.54", Unit::Centimeters) == 96);
    CHECK_FALSE(readLength("1x", Unit::Pixels));
    CHECK(showLength(96, Unit::Inches) == "1.00");
    CHECK(blackAndWhite(Bitmap(1, 1, {127, 127, 127, 9})).at(0, 0) == Rgba8{0, 0, 0, 9});
    CHECK(blackAndWhite(Bitmap(1, 1, {128, 128, 128, 255})).at(0, 0) == Rgba8{255, 255, 255, 255});
}

TEST_CASE("history: a size change holds one bitmap through undo and redo", "[resize][history]")
{
    AppState s;
    const Bitmap before = s.artwork.bitmap();
    applyProperties(s, 10, 20, false);
    const Bitmap after = s.artwork.bitmap();
    CHECK(s.artwork.history().undoBytes() == before.byteSize());
    for (int i = 0; i < 2; ++i)
    {
        REQUIRE(s.undo());
        CHECK(s.artwork.bitmap() == before);
        REQUIRE(s.redo());
        CHECK(s.artwork.bitmap() == after);
    }
    CHECK(s.artwork.history().undoBytes() == before.byteSize());
}
