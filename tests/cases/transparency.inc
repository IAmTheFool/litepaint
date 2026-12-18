// Transparency (Phase 9 step 1): erasing to transparent, the "transparent background" switch,
// fills and picks on transparent pixels, New transparent, PNG alpha on open, flattening on save.
// Headers: core/raster/blend.hpp, core/document/painter.hpp, core/tools/eraser_tool.hpp,
// core/color/color_state.hpp, state/app_state.hpp, io/image_file.hpp.

namespace
{
const Rgba8 kClear{0, 0, 0, 0};
const Rgba8 kInk{200, 30, 30, 255};

// An AppState with a small page and the tool at hand, driven through the real tool context.
struct TransRig
{
    AppState state;
    PointerInfo info;
    TransRig() { state.newDocument(40, 40); }
    const Bitmap& bm() { return state.artwork.bitmap(); }
    void put(IRect r, Rgba8 c) { Bitmap b = bm(); b.fillRect(r, c); state.artwork.setBitmap(std::move(b)); }
    void put(int x, int y, Rgba8 c) { Bitmap b = bm(); b.at(x, y) = c; state.artwork.setBitmap(std::move(b)); }
    void drag(ToolId id, Point a, Point b)
    {
        state.activeTool = id;
        Tool& t = state.tools.get(id);
        ToolContext c = state.toolContext(info.button);
        t.pointerDown(c, a, info);
        t.pointerMove(c, b, info);
        t.pointerUp(c, b, info);
        state.applyToolRequests();
    }
};
} // namespace

TEST_CASE("raster::erased takes alpha away and ends in the one transparent pixel", "[transparency][raster]")
{
    REQUIRE(raster::erased(kInk, 0) == kInk);
    REQUIRE(raster::erased(kInk, 255) == kClear);
    const Rgba8 half = raster::erased(kInk, 128);
    REQUIRE(half.a == 127);
    REQUIRE(half.r == kInk.r);
    REQUIRE(raster::erased(Rgba8{9, 9, 9, 0}, 40) == kClear);
}

TEST_CASE("raster::sameColor treats every fully transparent pixel as one color", "[transparency][raster]")
{
    REQUIRE(raster::sameColor(Rgba8{1, 2, 3, 0}, Rgba8{9, 9, 9, 0}));
    REQUIRE_FALSE(raster::sameColor(Rgba8{1, 2, 3, 1}, Rgba8{1, 2, 3, 0}));
    REQUIRE(raster::sameColor(kInk, kInk));
}

TEST_CASE("Bitmap::hasTransparency looks at alpha only, in a box or everywhere", "[transparency][bitmap]")
{
    Bitmap b(10, 10, kPageColor);
    REQUIRE_FALSE(b.hasTransparency());
    b.at(7, 7).a = 254;
    REQUIRE(b.hasTransparency());
    REQUIRE_FALSE(b.hasTransparency(IRect{0, 0, 5, 5}));
    REQUIRE(b.hasTransparency(IRect{5, 5, 20, 20})); // clipped to the bitmap
}

TEST_CASE("The eraser leaves Color 2 by default and a transparent pixel with the switch on", "[transparency][eraser]")
{
    TransRig r;
    r.state.colors.color2 = Rgba8{10, 200, 10, 255};
    r.drag(ToolId::Eraser, {5.5f, 5.5f}, {30.5f, 5.5f});
    REQUIRE(r.bm().at(15, 5) == r.state.colors.color2);

    TransRig t;
    t.state.colors.transparentBack = true;
    t.drag(ToolId::Eraser, {5.5f, 5.5f}, {30.5f, 5.5f});
    REQUIRE(t.bm().at(15, 5) == kClear);
    REQUIRE(t.bm().at(15, 30) == kPageColor); // far from the stroke
    REQUIRE(t.state.artwork.history().undoSteps() == 1);
    REQUIRE(t.state.undo());
    REQUIRE(t.bm().at(15, 5) == kPageColor);
    REQUIRE(t.state.redo());
    REQUIRE(t.bm().at(15, 5) == kClear);
}

TEST_CASE("The color eraser erases only Color 1 pixels to transparent", "[transparency][eraser]")
{
    TransRig r;
    r.state.colors.transparentBack = true;
    r.state.colors.color1 = kInk;
    r.put(IRect{0, 10, 40, 14}, kInk);
    r.info.button = PointerButton::Right;
    r.drag(ToolId::Eraser, {2.5f, 12.5f}, {38.5f, 12.5f});
    REQUIRE(r.bm().at(20, 12) == kClear);
    r.info.button = PointerButton::Left;
    REQUIRE(r.bm().at(20, 30) == kPageColor); // not Color 1: untouched
}

TEST_CASE("A smooth eraser stroke leaves a soft, partly transparent edge", "[transparency][eraser]")
{
    TransRig r;
    r.state.colors.transparentBack = true;
    r.state.smoothEdges = true;
    r.state.brush.width = 6.0f;
    r.drag(ToolId::Eraser, {5.5f, 20.3f}, {35.5f, 20.3f});
    bool soft = false;
    for (int y = 0; y < 40; ++y)
    {
        const std::uint8_t a = r.bm().at(20, y).a;
        soft = soft || (a != 0 && a != 255);
    }
    REQUIRE(soft);
}

TEST_CASE("Painting on transparent pixels gives the paint's own alpha, and nothing darkens", "[transparency][painter]")
{
    TransRig r;
    r.state.resetDocument(20, 20, kClear);
    r.state.colors.color1 = kInk;
    r.state.brush.opacity = 0.5f;
    r.drag(ToolId::Pen, {3.5f, 10.5f}, {16.5f, 10.5f});
    const Rgba8 p = r.bm().at(10, 10);
    REQUIRE(p.r == kInk.r);
    REQUIRE(p.g == kInk.g);
    REQUIRE((p.a >= 126 && p.a <= 129));
    REQUIRE(r.bm().at(10, 2) == kClear);
}

TEST_CASE("Fill treats transparent pixels as one region whatever r g b they hold", "[transparency][fill]")
{
    TransRig r;
    r.state.resetDocument(20, 20, kClear);
    r.put(3, 3, Rgba8{50, 60, 70, 0}); // transparent, with a color under it
    r.put(4, 3, Rgba8{1, 2, 3, 0});
    r.state.colors.color1 = kInk;
    r.drag(ToolId::Fill, {10.5f, 10.5f}, {10.5f, 10.5f});
    REQUIRE(r.bm().at(3, 3) == kInk);
    REQUIRE(r.bm().at(4, 3) == kInk);
    REQUIRE(r.bm().at(19, 19) == kInk);
}

TEST_CASE("The picker ignores a transparent pixel and says why", "[transparency][picker]")
{
    TransRig r;
    r.state.resetDocument(20, 20, kClear);
    r.state.colors.color1 = Rgba8{1, 2, 3, 255};
    r.drag(ToolId::Picker, {5.5f, 5.5f}, {5.5f, 5.5f});
    REQUIRE(r.state.colors.color1 == Rgba8{1, 2, 3, 255});
    r.put(6, 6, Rgba8{70, 80, 90, 100}); // translucent: its color is picked, opaque
    r.drag(ToolId::Picker, {6.5f, 6.5f}, {6.5f, 6.5f});
    REQUIRE(r.state.colors.color1 == Rgba8{70, 80, 90, 255});
}

TEST_CASE("Invert Colors leaves transparent pixels exactly as they are", "[transparency][transform]")
{
    Bitmap b(4, 4, kClear);
    b.at(1, 1) = kInk;
    const Bitmap out = transformed(b, Transform::InvertColors);
    REQUIRE(out.at(0, 0) == kClear);
    REQUIRE(out.at(1, 1) == Rgba8{55, 225, 225, 255});
}

TEST_CASE("A lifted selection and Delete leave Color 2, or transparent with the switch on", "[transparency][selection]")
{
    for (const bool clear : {false, true})
    {
        TransRig r;
        r.state.colors.transparentBack = clear;
        r.state.colors.color2 = Rgba8{10, 200, 10, 255};
        r.put(IRect{5, 5, 15, 15}, kInk);
        r.drag(ToolId::Select, {5.0f, 5.0f}, {15.0f, 15.0f});
        r.state.activeTool = ToolId::Select;
        REQUIRE(r.state.toolKey(ToolKeyEvent{ToolKey::Delete, PointerMods{}}));
        REQUIRE(r.bm().at(8, 8) == (clear ? kClear : r.state.colors.color2));
    }
}

TEST_CASE("Skew and Clear follow the switch; New transparent does not touch it", "[transparency][state]")
{
    TransRig r;
    r.state.colors.transparentBack = true;
    r.state.colors.color2 = Rgba8{10, 200, 10, 255};
    resizeSkewImage(r.state, 40, 40, 30, 0); // a skew: the corners it opens take the blank
    REQUIRE(r.state.artwork.width() > 40);
    const int last = r.state.artwork.width() - 1;
    REQUIRE((r.bm().at(0, 0) == kClear || r.bm().at(last, 0) == kClear)); // an opened corner
    r.state.clearCanvas();
    REQUIRE(r.bm().at(5, 5) == kClear);

    r.state.colors.transparentBack = false;
    REQUIRE(r.state.newDocument(30, 20, true));
    REQUIRE(r.bm().at(1, 1) == kClear);
    REQUIRE_FALSE(r.state.colors.transparentBack); // only the user's switch changes it
    REQUIRE(r.state.newDocument(30, 20));
    REQUIRE(r.bm().at(1, 1) == kPageColor);
    r.state.colors.transparentBack = true;
    REQUIRE(r.state.newDocument(30, 20));
    REQUIRE(r.state.colors.transparentBack); // a white page does not turn it off either
}

TEST_CASE("Saving flattens onto white for JPEG and keeps alpha for PNG", "[transparency][imagefile]")
{
    FakeCodec codec;
    Bitmap b(2, 1, kClear);
    b.at(1, 0) = Rgba8{0, 0, 0, 128};
    std::string error;
    const std::string png = tempPath("paint_test_tr.png"), jpg = tempPath("paint_test_tr.jpg");
    REQUIRE(imagefile::save(b, png, codec, error));
    REQUIRE(imagefile::save(b, jpg, codec, error));
    const std::optional<Bitmap> p = imagefile::open(png, codec, error);
    const std::optional<Bitmap> j = imagefile::open(jpg, codec, error);
    REQUIRE((p.has_value() && j.has_value()));
    REQUIRE(must(p).at(0, 0) == kClear);
    REQUIRE(must(p).at(1, 0) == Rgba8{0, 0, 0, 128});
    REQUIRE(must(j).at(0, 0) == kPageColor);
    REQUIRE(must(j).at(1, 0) == raster::over(kPageColor, Rgba8{0, 0, 0, 128}));
    std::filesystem::remove(png);
    std::filesystem::remove(jpg);
}
