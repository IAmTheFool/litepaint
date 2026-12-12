// Phase 3: Pencil, Fill with color, Pick color, Magnifier, the Eraser's use of Color 2
// and the color eraser, flood_fill, zoom steps, and the app's handling of tool
// requests. Headers: core/tools/{pencil,fill,picker,magnifier,eraser}_tool.hpp,
// core/raster/flood_fill.hpp, core/viewport/zoom_steps.hpp, state/app_state.hpp.

namespace
{
const Rgba8 kRed{255, 0, 0, 255};
const Rgba8 kBlue{0, 0, 255, 255};
const Rgba8 kGreen{0, 160, 0, 255};

// Paints a one-pixel-wide rectangle outline in `c` directly into the bitmap.
void frame(Bitmap& bm, int x0, int y0, int x1, int y1, Rgba8 c)
{
    for (int x = x0; x <= x1; ++x)
        bm.at(x, y0) = bm.at(x, y1) = c;
    for (int y = y0; y <= y1; ++y)
        bm.at(x0, y) = bm.at(x1, y) = c;
}

int countOf(const Bitmap& bm, Rgba8 c)
{
    int n = 0;
    for (int y = 0; y < bm.height(); ++y)
        for (int x = 0; x < bm.width(); ++x)
            n += bm.at(x, y) == c ? 1 : 0;
    return n;
}

struct Counter
{
    int n = 0;
    void plot(int, int, std::uint8_t) { ++n; }
};
} // namespace

// ---- raster::floodFill ----

TEST_CASE("floodFill reports exactly the pixels of the seed's connected region", "[raster][fill]")
{
    Bitmap bm(20, 20, kPageColor);
    frame(bm, 5, 5, 14, 14, Rgba8{0, 0, 0, 255});
    Counter inside;
    REQUIRE(raster::floodFill(bm, 10, 10, inside) == std::size_t{8} * 8);
    REQUIRE(inside.n == 64);
    Counter outside;
    REQUIRE(raster::floodFill(bm, 0, 0, outside) == 400u - 100u); // all but the 10 x 10 square
}

TEST_CASE("floodFill is 4-connected: it does not leak through a diagonal gap", "[raster][fill]")
{
    Bitmap bm(8, 8, kPageColor);
    for (int i = 0; i < 8; ++i)
        bm.at(i, 7 - i) = Rgba8{0, 0, 0, 255}; // a diagonal wall of single pixels
    Counter c;
    REQUIRE(raster::floodFill(bm, 0, 0, c) == 28u); // the upper-left triangle only
}

TEST_CASE("floodFill follows a one-pixel corridor", "[raster][fill]")
{
    Bitmap bm(30, 9, Rgba8{0, 0, 0, 255});
    for (int x = 0; x < 30; ++x)
        bm.at(x, 4) = kPageColor;
    bm.at(29, 3) = kPageColor;
    bm.at(29, 2) = kPageColor;
    Counter c;
    REQUIRE(raster::floodFill(bm, 0, 4, c) == 32u);
}

TEST_CASE("floodFill outside the picture does nothing, and fills a whole picture", "[raster][fill]")
{
    Bitmap bm(16, 12, kPageColor);
    Counter c;
    REQUIRE(raster::floodFill(bm, -1, 0, c) == 0u);
    REQUIRE(raster::floodFill(bm, 16, 0, c) == 0u);
    REQUIRE(c.n == 0);
    REQUIRE(raster::floodFill(bm, 3, 3, c) == std::size_t{16} * 12);
}

TEST_CASE("floodFill copes with a snake and with a checkerboard", "[raster][fill]")
{
    Bitmap snake(41, 41, Rgba8{0, 0, 0, 255});
    for (int y = 0; y < 41; y += 2)
        for (int x = 0; x < 41; ++x)
            snake.at(x, y) = kPageColor;
    for (int y = 1; y < 41; y += 2)
        snake.at((y / 2) % 2 == 0 ? 40 : 0, y) = kPageColor;
    Counter c;
    REQUIRE(raster::floodFill(snake, 0, 0, c) == 21u * 41u + 20u);

    Bitmap board(10, 10, kPageColor);
    for (int y = 0; y < 10; ++y)
        for (int x = 0; x < 10; ++x)
            if ((x + y) % 2 == 1)
                board.at(x, y) = Rgba8{0, 0, 0, 255};
    Counter one;
    REQUIRE(raster::floodFill(board, 0, 0, one) == 1u); // every neighbor differs
}

// ---- FillTool ----

TEST_CASE("FillTool fills a closed shape with Color 1 and stops at its border", "[tools][fill]")
{
    ToolRig r(ToolId::Fill);
    r.colors.color1 = kRed;
    frame(const_cast<Bitmap&>(r.art.bitmap()), 50, 50, 99, 99, Rgba8{0, 0, 0, 255});
    r.down({70.5f, 70.5f});
    r.up({70.5f, 70.5f});
    REQUIRE(countOf(r.art.bitmap(), kRed) == 48 * 48);
    REQUIRE(r.at(51, 51) == kRed);
    REQUIRE(r.at(98, 98) == kRed);
    REQUIRE(r.at(50, 60) == Rgba8{0, 0, 0, 255}); // the border is untouched
    REQUIRE(r.at(10, 10) == kPageColor);           // outside is untouched
}

TEST_CASE("FillTool is one undo step and undo and redo are exact", "[tools][fill]")
{
    ToolRig r(ToolId::Fill);
    r.colors.color1 = kBlue;
    r.down({5.0f, 5.0f});
    r.up({5.0f, 5.0f});
    REQUIRE(r.art.history().undoSteps() == 1);
    REQUIRE(countOf(r.art.bitmap(), kBlue) == 200 * 200);
    REQUIRE(r.art.undo());
    REQUIRE(countOf(r.art.bitmap(), kPageColor) == 200 * 200);
    REQUIRE(r.art.redo());
    REQUIRE(countOf(r.art.bitmap(), kBlue) == 200 * 200);
}

TEST_CASE("FillTool: the right button fills with Color 2", "[tools][fill]")
{
    ToolRig r(ToolId::Fill);
    r.colors.color1 = kRed;
    r.colors.color2 = kGreen;
    r.info.button = PointerButton::Right;
    r.down({5.0f, 5.0f});
    REQUIRE(r.at(100, 100) == kGreen);
}

TEST_CASE("FillTool does nothing, and records nothing, when the color is already there", "[tools][fill]")
{
    ToolRig r(ToolId::Fill);
    r.colors.color1 = kPageColor; // filling white with white
    const unsigned rev = r.art.revision();
    r.down({5.0f, 5.0f});
    r.up({5.0f, 5.0f});
    REQUIRE(r.art.history().undoSteps() == 0);
    REQUIRE(r.art.revision() == rev);
    REQUIRE_FALSE(r.art.editOpen());
}

TEST_CASE("FillTool ignores a click outside the picture and keeps the redo steps", "[tools][fill]")
{
    ToolRig r(ToolId::Fill);
    r.colors.color1 = kRed;
    r.down({5.0f, 5.0f});
    r.up({5.0f, 5.0f});
    REQUIRE(r.art.undo());
    REQUIRE(r.art.canRedo());
    r.down({-4.0f, 10.0f});
    r.down({500.0f, 10.0f});
    REQUIRE(r.art.canRedo());
}

TEST_CASE("FillTool ignores the brush's opacity and size", "[tools][fill]")
{
    ToolRig r(ToolId::Fill);
    r.colors.color1 = kRed;
    r.brush.opacity = 0.2f;
    r.brush.width = 50.0f;
    r.down({5.0f, 5.0f});
    REQUIRE(r.at(0, 0) == kRed);
    REQUIRE(r.at(199, 199) == kRed);
}

TEST_CASE("FillTool leaves a different color alone: exact match only", "[tools][fill]")
{
    ToolRig r(ToolId::Fill);
    r.colors.color1 = kRed;
    Bitmap& bm = const_cast<Bitmap&>(r.art.bitmap());
    bm.at(100, 100) = Rgba8{254, 255, 255, 255}; // nearly white, not white
    r.down({5.0f, 5.0f});
    REQUIRE(r.at(100, 100) == Rgba8{254, 255, 255, 255});
    REQUIRE(r.at(101, 100) == kRed);
}

// ---- PencilTool ----

TEST_CASE("PencilTool leaves one pixel for a click, in Color 1", "[tools][pencil]")
{
    ToolRig r(ToolId::Pencil);
    r.colors.color1 = kRed;
    r.down({20.5f, 30.5f});
    r.up({20.5f, 30.5f});
    REQUIRE(countOf(r.art.bitmap(), kRed) == 1);
    REQUIRE(r.at(20, 30) == kRed);
    REQUIRE(r.art.history().undoSteps() == 1);
}

TEST_CASE("PencilTool draws a 1 px Bresenham line, whatever the brush says", "[tools][pencil]")
{
    ToolRig r(ToolId::Pencil);
    r.colors.color1 = kRed;
    r.brush.width = 30.0f;
    r.brush.opacity = 0.3f;
    r.smooth = true;
    r.down({10.5f, 10.5f});
    r.move({50.5f, 10.5f});
    r.up({50.5f, 10.5f});
    REQUIRE(countOf(r.art.bitmap(), kRed) == 41); // exactly the pixels of the line, all opaque red
    for (int x = 10; x <= 50; ++x)
        REQUIRE(r.at(x, 10) == kRed);
    REQUIRE(r.at(30, 11) == kPageColor);
}

TEST_CASE("PencilTool has no gaps when the pointer jumps, and is aliased", "[tools][pencil]")
{
    ToolRig r(ToolId::Pencil);
    r.colors.color1 = kBlue;
    r.down({10.5f, 10.5f});
    r.move({60.5f, 35.5f}); // a long diagonal-ish jump
    r.up({60.5f, 35.5f});
    int ink = 0;
    for (int y = 0; y < 200; ++y)
        for (int x = 0; x < 200; ++x)
            if (r.at(x, y) != kPageColor)
            {
                REQUIRE(r.at(x, y) == kBlue); // no blended edge pixels
                ++ink;
            }
    REQUIRE(ink == 51); // one pixel per column of the longer axis
}

TEST_CASE("PencilTool: the right button draws with Color 2", "[tools][pencil]")
{
    ToolRig r(ToolId::Pencil);
    r.colors.color1 = kRed;
    r.colors.color2 = kGreen;
    r.info.button = PointerButton::Right;
    r.down({5.5f, 5.5f});
    r.up({5.5f, 5.5f});
    REQUIRE(r.at(5, 5) == kGreen);
}

TEST_CASE("PencilTool with Shift at the press draws a straight line snapped to 45 degrees", "[tools][pencil]")
{
    ToolRig r(ToolId::Pencil);
    r.colors.color1 = kRed;
    r.info.mods.shift = true;
    r.down({20.5f, 20.5f});
    r.move({90.5f, 27.5f}); // nearly horizontal
    r.move({80.5f, 22.5f}); // the line follows the pointer; the earlier one is taken off
    r.up({80.5f, 22.5f});
    REQUIRE(countOf(r.art.bitmap(), kRed) == 61); // x from 20 to 80 on row 20
    for (int x = 20; x <= 80; ++x)
        REQUIRE(r.at(x, 20) == kRed);
    REQUIRE(r.at(90, 20) == kPageColor);
    REQUIRE(r.art.history().undoSteps() == 1);
}

TEST_CASE("PencilTool snaps a Shift line to the diagonal", "[tools][pencil]")
{
    ToolRig r(ToolId::Pencil);
    r.colors.color1 = kRed;
    r.info.mods.shift = true;
    r.down({10.5f, 10.5f});
    r.up({40.5f, 38.5f});
    for (int i = 0; i <= 29; ++i)
        REQUIRE(r.at(10 + i, 10 + i) == kRed);
}

TEST_CASE("PencilTool: a cancelled gesture keeps what it drew, a new press never leaves an edit open", "[tools][pencil]")
{
    ToolRig r(ToolId::Pencil);
    r.colors.color1 = kRed;
    r.down({10.5f, 10.5f});
    r.move({20.5f, 10.5f});
    r.cancel();
    REQUIRE_FALSE(r.art.editOpen());
    REQUIRE(r.at(15, 10) == kRed);
    r.down({10.5f, 50.5f});
    r.down({10.5f, 60.5f}); // a press without a release in between
    r.up({10.5f, 60.5f});
    REQUIRE_FALSE(r.art.editOpen());
}

// ---- EraserTool: Color 2 and the color eraser ----

TEST_CASE("EraserTool paints Color 2, not always white", "[tools][eraser]")
{
    ToolRig r(ToolId::Eraser);
    r.colors.color2 = kBlue;
    r.brush.width = 9.0f;
    r.down({50.5f, 50.5f});
    r.up({50.5f, 50.5f});
    REQUIRE(r.at(50, 50) == kBlue);
    REQUIRE(r.at(46, 50) == kBlue);
}

TEST_CASE("The color eraser (right button) replaces only Color 1 with Color 2", "[tools][eraser]")
{
    ToolRig r(ToolId::Eraser);
    r.colors.color1 = kRed;
    r.colors.color2 = kBlue;
    Bitmap& bm = const_cast<Bitmap&>(r.art.bitmap());
    for (int x = 40; x < 60; ++x)
        for (int y = 40; y < 60; ++y)
            bm.at(x, y) = (x < 50) ? kRed : kGreen; // left half is Color 1, right half another color
    r.info.button = PointerButton::Right;
    r.brush.width = 40.0f;
    r.down({50.5f, 50.5f});
    r.up({50.5f, 50.5f});
    REQUIRE(r.at(45, 50) == kBlue);  // was Color 1: replaced by Color 2
    REQUIRE(r.at(55, 50) == kGreen); // another color: untouched
    REQUIRE(r.at(30, 50) == kPageColor); // the page is not Color 1: untouched
    REQUIRE(countOf(r.art.bitmap(), kRed) == 0);
}

TEST_CASE("The color eraser is one undo step and does nothing when the two colors are equal", "[tools][eraser]")
{
    ToolRig r(ToolId::Eraser);
    r.colors.color1 = kRed;
    r.colors.color2 = kBlue;
    const_cast<Bitmap&>(r.art.bitmap()).at(10, 10) = kRed;
    r.info.button = PointerButton::Right;
    r.brush.width = 5.0f;
    r.down({10.5f, 10.5f});
    r.move({30.5f, 10.5f});
    r.up({30.5f, 10.5f});
    REQUIRE(r.art.history().undoSteps() == 1);
    REQUIRE(r.at(10, 10) == kBlue);
    REQUIRE(r.art.undo());
    REQUIRE(r.at(10, 10) == kRed);

    ToolRig same(ToolId::Eraser);
    same.colors.color1 = same.colors.color2 = kRed;
    same.info.button = PointerButton::Right;
    same.down({10.5f, 10.5f});
    same.up({10.5f, 10.5f});
    REQUIRE(same.art.history().undoSteps() == 0);
}

TEST_CASE("The color eraser stays hard-edged even with smoothing on", "[tools][eraser]")
{
    ToolRig r(ToolId::Eraser);
    r.colors.color1 = kRed;
    r.colors.color2 = kBlue;
    r.smooth = true;
    Bitmap& bm = const_cast<Bitmap&>(r.art.bitmap());
    for (int x = 0; x < 100; ++x)
        for (int y = 0; y < 100; ++y)
            bm.at(x, y) = kRed;
    r.info.button = PointerButton::Right;
    r.brush.width = 20.0f;
    r.down({50.5f, 50.5f});
    r.up({50.5f, 50.5f});
    for (int x = 30; x < 70; ++x)
        for (int y = 30; y < 70; ++y)
            REQUIRE((r.at(x, y) == kRed || r.at(x, y) == kBlue)); // never a blend of the two
}

// ---- PickerTool and MagnifierTool (the requests they leave) ----

TEST_CASE("PickerTool asks for the pixel under the pointer as Color 1 or Color 2", "[tools][picker]")
{
    Artwork art(50, 50);
    const_cast<Bitmap&>(art.bitmap()).at(10, 12) = kRed;
    const_cast<Bitmap&>(art.bitmap()).at(20, 22) = kGreen;
    Brush brush;
    ToolRequests req;
    ToolContext ctx{art, brush, 1.0f};
    ctx.requests = &req;
    PickerTool picker;
    PointerInfo left;
    picker.pointerDown(ctx, Point{10.5f, 12.5f}, left);
    if (!req.pickColor)
    {
        FAIL("left click made no pickColor request");
        return;
    }
    const auto primaryPick = *req.pickColor;
    REQUIRE(primaryPick.slot == ColorSlot::Primary);
    REQUIRE(primaryPick.color == kRed);
    REQUIRE_FALSE(req.backToPreviousTool); // not until the button is released

    req = ToolRequests{};
    PointerInfo right;
    right.button = PointerButton::Right;
    picker.pointerDown(ctx, Point{20.5f, 22.5f}, right);
    picker.pointerUp(ctx, Point{20.5f, 22.5f}, right);
    if (!req.pickColor)
    {
        FAIL("right click made no pickColor request");
        return;
    }
    const auto secondaryPick = *req.pickColor;
    REQUIRE(secondaryPick.slot == ColorSlot::Secondary);
    REQUIRE(secondaryPick.color == kGreen);
    REQUIRE(req.backToPreviousTool);
    REQUIRE(art.history().undoSteps() == 0); // never changes pixels
}

TEST_CASE("PickerTool ignores clicks outside the picture and other buttons", "[tools][picker]")
{
    Artwork art(50, 50);
    Brush brush;
    ToolRequests req;
    ToolContext ctx{art, brush, 1.0f};
    ctx.requests = &req;
    PickerTool picker;
    picker.pointerDown(ctx, Point{-3.0f, 5.0f}, PointerInfo{});
    picker.pointerDown(ctx, Point{50.0f, 5.0f}, PointerInfo{});
    PointerInfo middle;
    middle.button = PointerButton::Middle;
    picker.pointerDown(ctx, Point{5.0f, 5.0f}, middle);
    picker.pointerUp(ctx, Point{5.0f, 5.0f}, middle);
    REQUIRE_FALSE(req.pickColor.has_value());
    REQUIRE_FALSE(req.backToPreviousTool);
    ToolContext bare{art, brush, 1.0f}; // no requests: nothing happens, nothing crashes
    picker.pointerDown(bare, Point{5.0f, 5.0f}, PointerInfo{});
}

TEST_CASE("MagnifierTool asks to zoom in on a left click and out on a right click", "[tools][magnifier]")
{
    Artwork art(50, 50);
    Brush brush;
    ToolRequests req;
    ToolContext ctx{art, brush, 1.0f};
    ctx.requests = &req;
    MagnifierTool mag;
    mag.pointerDown(ctx, Point{12.0f, 34.0f}, PointerInfo{});
    if (!req.zoom)
    {
        FAIL("left click made no zoom request");
        return;
    }
    const auto zoomInReq = *req.zoom;
    REQUIRE(zoomInReq.zoomIn);
    REQUIRE(zoomInReq.at.x == 12.0f);
    PointerInfo right;
    right.button = PointerButton::Right;
    mag.pointerDown(ctx, Point{1.0f, 2.0f}, right);
    if (!req.zoom)
    {
        FAIL("right click made no zoom request");
        return;
    }
    const auto zoomOutReq = *req.zoom;
    REQUIRE_FALSE(zoomOutReq.zoomIn);
    REQUIRE_FALSE(mag.usesColor());
}

// ---- zoom steps and the viewport ----

TEST_CASE("nextMagnifierZoom steps through Paint's levels and stops at the ends", "[viewport][magnifier]")
{
    REQUIRE(nextMagnifierZoom(1.0f, true) == 2.0f);
    REQUIRE(nextMagnifierZoom(1.0f, false) == 0.5f);
    REQUIRE(nextMagnifierZoom(0.73f, true) == 1.0f);  // between steps: the next one in that direction
    REQUIRE(nextMagnifierZoom(0.73f, false) == 0.5f);
    REQUIRE(nextMagnifierZoom(1.0001f, true) == 2.0f); // a step to within rounding counts as that step
    REQUIRE(nextMagnifierZoom(32.0f, true) == 32.0f);
    REQUIRE(nextMagnifierZoom(0.125f, false) == 0.125f);
    REQUIRE(nextMagnifierZoom(0.05f, false) == 0.125f);
    for (const float s : kMagnifierSteps)
    {
        REQUIRE(s >= kMinZoom);
        REQUIRE(s <= kMaxZoom);
    }
}

TEST_CASE("Viewport::toLocal is the inverse of toDoc", "[viewport]")
{
    Viewport vp{800.0f, 600.0f};
    vp.setViewSize(500.0f, 400.0f);
    vp.zoomAbout(2.0f, 100.0f, 80.0f);
    for (const Point p : {Point{0, 0}, Point{123.5f, 77.25f}, Point{799, 599}})
    {
        const Point l = vp.toLocal(p);
        const Point back = vp.toDoc(l.x, l.y);
        REQUIRE(near(back.x, p.x, 0.001f));
        REQUIRE(near(back.y, p.y, 0.001f));
    }
}

// ---- AppState carrying out the requests ----

TEST_CASE("AppState: Pick color sets the color, activates the slot and goes back to the previous tool", "[tools][app][picker]")
{
    AppState state;
    const_cast<Bitmap&>(state.artwork.bitmap()).at(7, 8) = kGreen;
    state.selectTool(ToolId::Eraser);
    state.selectTool(ToolId::Picker);
    REQUIRE(state.previousTool == ToolId::Eraser);

    ToolContext ctx = state.toolContext(PointerButton::Left);
    const PointerInfo info;
    state.currentTool().pointerDown(ctx, Point{7.5f, 8.5f}, info);
    state.applyToolRequests();
    REQUIRE(state.colors.color1 == kGreen);
    REQUIRE(state.activeTool == ToolId::Picker); // still picking until the release
    state.currentTool().pointerUp(ctx, Point{7.5f, 8.5f}, info);
    state.applyToolRequests();
    REQUIRE(state.activeTool == ToolId::Eraser);

    state.selectTool(ToolId::Picker);
    ToolContext rctx = state.toolContext(PointerButton::Right);
    PointerInfo right;
    right.button = PointerButton::Right;
    state.currentTool().pointerDown(rctx, Point{7.5f, 8.5f}, right);
    state.applyToolRequests();
    REQUIRE(state.colors.color2 == kGreen);
    REQUIRE(state.colors.active == ColorSlot::Secondary);
}

TEST_CASE("AppState: a request is carried out once", "[tools][app]")
{
    AppState state;
    state.selectTool(ToolId::Magnifier);
    state.viewport.setViewSize(600.0f, 400.0f);
    ToolContext ctx = state.toolContext();
    state.currentTool().pointerDown(ctx, Point{100.0f, 100.0f}, PointerInfo{});
    state.applyToolRequests();
    const float z = state.viewport.zoom();
    state.applyToolRequests(); // nothing new was asked
    REQUIRE(state.viewport.zoom() == z);
}

TEST_CASE("AppState: the Magnifier zooms in about the clicked point and out again", "[tools][app][magnifier]")
{
    AppState state;
    state.viewport.setViewSize(600.0f, 400.0f);
    state.viewport.zoomAbout(1.0f, 0.0f, 0.0f);
    state.selectTool(ToolId::Magnifier);
    const Point target{300.0f, 200.0f};
    const Point before = state.viewport.toLocal(target);

    ToolContext ctx = state.toolContext(PointerButton::Left);
    state.currentTool().pointerDown(ctx, target, PointerInfo{});
    state.applyToolRequests();
    REQUIRE(state.viewport.zoom() == 2.0f);
    const Point after = state.viewport.toLocal(target);
    REQUIRE(near(after.x, before.x, 1.0f)); // the point stays under the pointer
    REQUIRE(near(after.y, before.y, 1.0f));

    PointerInfo right;
    right.button = PointerButton::Right;
    ToolContext rctx = state.toolContext(PointerButton::Right);
    state.currentTool().pointerDown(rctx, target, right);
    state.applyToolRequests();
    REQUIRE(state.viewport.zoom() == 1.0f);
}

TEST_CASE("The new tools are in the table with distinct letters", "[tools]")
{
    REQUIRE(toolKey(ToolId::Pencil) == 'P');
    REQUIRE(toolKey(ToolId::Fill) == 'F');
    REQUIRE(toolKey(ToolId::Picker) == 'I');
    REQUIRE(toolKey(ToolId::Magnifier) == 'M');
    REQUIRE(std::string(toolName(ToolId::Fill)) == "Fill with color");
    REQUIRE_FALSE(ToolSet().get(ToolId::Picker).usesColor());
    REQUIRE_FALSE(ToolSet().get(ToolId::Magnifier).usesColor());
}
