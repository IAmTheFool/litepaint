// Opening old .litepaint files: litepaint::parse and litepaint::rasterize
// (io/litepaint_import.hpp). The strictness of the reader is in litepaint_robust.inc.

namespace
{
litepaint::Loaded parsed(const std::string& text)
{
    std::istringstream in(text);
    std::optional<litepaint::Loaded> r = litepaint::parse(in);
    REQUIRE(r.has_value());
    return std::move(must(r));
}

litepaint::Loaded onePageWith(litepaint::Stroke s, int w = 100, int h = 80)
{
    litepaint::Loaded l;
    l.width = w;
    l.height = h;
    l.strokes.push_back(std::move(s));
    return l;
}
} // namespace

TEST_CASE("litepaint reads the documented text", "[import]")
{
    const litepaint::Loaded d = parsed("LITEPAINT2\n640 480\n1\n10 20 30 255 4 2\n1.5 2\n3 4.25\n");
    REQUIRE(d.width == 640);
    REQUIRE(d.height == 480);
    REQUIRE(d.strokes.size() == 1);
    REQUIRE(d.strokes[0].pts[1].y == 4.25f);
    REQUIRE(d.strokes[0].width == 4.0f);
    REQUIRE(d.strokes[0].color == Rgba8{10, 20, 30, 255});
}

TEST_CASE("litepaint version 1 means the default page, and 2 has no modes", "[import]")
{
    const litepaint::Loaded v1 = parsed("LITEPAINT1\n1\n1 2 3 255 4 1\n5 5\n");
    REQUIRE(v1.width == 816);
    REQUIRE(v1.height == 1056);
    // A v2 file has no mode column. White strokes in it may have been made by the old eraser, but
    // they cannot be told from white pen strokes, so they stay normal strokes (and look the same).
    const litepaint::Loaded v2 = parsed("LITEPAINT2\n640 480\n2\n10 20 30 255 4 2\n1 1\n2 2\n255 255 255 255 9 1\n5 5\n");
    REQUIRE(v2.strokes[1].color == kPageColor);
    REQUIRE(v2.strokes[1].mode == litepaint::StrokeMode::Normal);
}

TEST_CASE("litepaint v3 reads each stroke's mode", "[import]")
{
    const litepaint::Loaded d = parsed("LITEPAINT3\n100 100\n2\n0 1 2 3 255 4 1\n5 5\n1 255 255 255 255 9 1\n6 6\n");
    REQUIRE(d.strokes[0].mode == litepaint::StrokeMode::Normal);
    REQUIRE(d.strokes[1].mode == litepaint::StrokeMode::Erase);
}

TEST_CASE("The StrokeMode numbers are the file format's", "[import]")
{
    REQUIRE(static_cast<int>(litepaint::StrokeMode::Normal) == 0);
    REQUIRE(static_cast<int>(litepaint::StrokeMode::Erase) == 1);
}

TEST_CASE("looksLikeLitepaint recognises the magic word and nothing else", "[import]")
{
    REQUIRE(litepaint::looksLikeLitepaint("LITEPAINT3\n1 1\n0\n"));
    REQUIRE(litepaint::looksLikeLitepaint("LITEPAINT"));
    REQUIRE_FALSE(litepaint::looksLikeLitepaint("LITEPAIN"));
    REQUIRE_FALSE(litepaint::looksLikeLitepaint("\x89PNG\r\n"));
    REQUIRE_FALSE(litepaint::looksLikeLitepaint(""));
    REQUIRE_FALSE(litepaint::looksLikeLitepaint(" LITEPAINT3"));
}

TEST_CASE("baseName handles both separators", "[import]")
{
    REQUIRE(baseName("C:\\a\\b\\pic.png") == "pic.png");
    REQUIRE(baseName("/a/b/pic.png") == "pic.png");
    REQUIRE(baseName("pic.png") == "pic.png");
}

// ---- rasterize: the strokes as pixels ----

TEST_CASE("rasterize makes a white page of the file's size", "[import][rasterize]")
{
    litepaint::Loaded l;
    l.width = 120;
    l.height = 70;
    const Bitmap b = litepaint::rasterize(l);
    REQUIRE(b.width() == 120);
    REQUIRE(b.height() == 70);
    REQUIRE(isBlank(b));
}

TEST_CASE("rasterize paints a stroke in its color and width", "[import][rasterize]")
{
    const Bitmap b = litepaint::rasterize(
        onePageWith(litepaint::Stroke{{Point{10.5f, 40.5f}, Point{90.5f, 40.5f}}, Rgba8{200, 0, 0, 255}, 7.0f}));
    REQUIRE(b.at(50, 40) == Rgba8{200, 0, 0, 255});
    REQUIRE(b.at(50, 37) == Rgba8{200, 0, 0, 255});
    REQUIRE(b.at(50, 43) == Rgba8{200, 0, 0, 255});
    REQUIRE(b.at(50, 34) == kPageColor);
    REQUIRE(b.at(50, 46) == kPageColor);
    REQUIRE(b.at(8, 40) == Rgba8{200, 0, 0, 255}); // the round cap
}

TEST_CASE("rasterize draws a one-point stroke as a dot", "[import][rasterize]")
{
    const Bitmap b = litepaint::rasterize(onePageWith(litepaint::Stroke{{Point{50.5f, 40.5f}}, Rgba8{0, 0, 0, 255}, 9.0f}));
    REQUIRE(b.at(50, 40) == Rgba8{0, 0, 0, 255});
    REQUIRE(b.at(54, 40) == Rgba8{0, 0, 0, 255});
    REQUIRE(b.at(56, 40) == kPageColor);
}

TEST_CASE("rasterize paints a translucent stroke as one coat where it crosses itself", "[import][rasterize]")
{
    const Bitmap b = litepaint::rasterize(onePageWith(litepaint::Stroke{
        {Point{10.5f, 40.5f}, Point{90.5f, 40.5f}, Point{10.5f, 40.5f}, Point{50.5f, 10.5f}, Point{50.5f, 70.5f}},
        Rgba8{0, 0, 0, 128}, 5.0f}));
    const Rgba8 coat = raster::over(kPageColor, Rgba8{0, 0, 0, 128});
    REQUIRE(b.at(30, 40) == coat);
    REQUIRE(b.at(50, 40) == coat);
    REQUIRE(b.at(50, 20) == coat);
}

TEST_CASE("rasterize: an erase stroke paints the page color over earlier strokes", "[import][rasterize]")
{
    litepaint::Loaded l = onePageWith(litepaint::Stroke{{Point{10.5f, 40.5f}, Point{90.5f, 40.5f}}, Rgba8{0, 0, 0, 255}, 9.0f});
    l.strokes.push_back(litepaint::Stroke{{Point{40.5f, 40.5f}, Point{60.5f, 40.5f}}, Rgba8{1, 2, 3, 4}, 9.0f, litepaint::StrokeMode::Erase});
    const Bitmap b = litepaint::rasterize(l);
    REQUIRE(b.at(20, 40) == Rgba8{0, 0, 0, 255});
    REQUIRE(b.at(50, 40) == kPageColor); // whatever color the erase stroke carried
    REQUIRE(b.at(80, 40) == Rgba8{0, 0, 0, 255});
}

TEST_CASE("rasterize paints strokes in file order, later ones over earlier ones", "[import][rasterize]")
{
    litepaint::Loaded l = onePageWith(litepaint::Stroke{{Point{10.5f, 40.5f}, Point{90.5f, 40.5f}}, Rgba8{255, 0, 0, 255}, 9.0f});
    l.strokes.push_back(litepaint::Stroke{{Point{50.5f, 10.5f}, Point{50.5f, 70.5f}}, Rgba8{0, 0, 255, 255}, 9.0f});
    const Bitmap b = litepaint::rasterize(l);
    REQUIRE(b.at(50, 40) == Rgba8{0, 0, 255, 255});
    REQUIRE(b.at(20, 40) == Rgba8{255, 0, 0, 255});
}

TEST_CASE("rasterize copes with strokes off the page, with no points and with absurd widths", "[import][rasterize]")
{
    litepaint::Loaded l = onePageWith(litepaint::Stroke{{Point{-1000, -1000}, Point{-500, -900}}, Rgba8{0, 0, 0, 255}, 5.0f});
    l.strokes.push_back(litepaint::Stroke{{}, Rgba8{0, 0, 0, 255}, 5.0f});
    l.strokes.push_back(litepaint::Stroke{{Point{50, 40}, Point{60, 40}}, Rgba8{0, 0, 0, 255}, 1.0e9f});
    l.strokes.push_back(litepaint::Stroke{{Point{3.4e38f, -3.4e38f}, Point{0, 0}}, Rgba8{0, 0, 0, 255}, 3.0f});
    l.strokes.push_back(litepaint::Stroke{{Point{50, 40}}, Rgba8{0, 0, 0, 255}, 0.0f});
    const Bitmap b = litepaint::rasterize(l);
    REQUIRE(b.width() == 100);
}

TEST_CASE("rasterize looks like the pen: the same line gives the same pixels", "[import][rasterize]")
{
    // A pen stroke through these points, and the file's stroke through them, are one picture.
    const std::vector<Point> pts{Point{10.5f, 10.5f}, Point{40.5f, 60.5f}, Point{70.5f, 20.5f}, Point{90.5f, 50.5f}};
    litepaint::Loaded l;
    l.width = 120;
    l.height = 80;
    l.strokes.push_back(litepaint::Stroke{pts, Rgba8{20, 20, 20, 255}, 5.0f});
    const Bitmap fromFile = litepaint::rasterize(l);

    Artwork art(120, 80);
    Brush brush;
    brush.width = 5.0f;
    ToolContext ctx{art, brush, 1.0f};
    PenTool pen;
    const PointerInfo info;
    pen.pointerDown(ctx, pts[0], info);
    for (std::size_t i = 1; i < pts.size(); ++i)
        pen.pointerMove(ctx, pts[i], info);
    pen.pointerUp(ctx, pts.back(), info);
    REQUIRE(art.bitmap() == fromFile);
}
