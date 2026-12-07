// litepaint file format: stream round trips, bad input, files on disk.

namespace
{
Drawing sampleDrawing()
{
    Drawing d;
    d.beginStroke({1.5f, 2.25f}, Rgba8{255, 0, 0, 255}, 4.0f); // a dot
    d.endStroke();
    d.beginStroke({10, 10}, Rgba8{0, 128, 255, 200}, 8.0f);
    d.extendStroke({20, 15.5f}, 0.0f);
    d.extendStroke({30, 40}, 0.0f);
    d.endStroke();
    return d;
}
} // namespace

TEST_CASE("litepaint round trip through a stream", "[io]")
{
    const Drawing src = sampleDrawing();
    std::stringstream ss;
    litepaint::write(ss, src);

    Drawing dst;
    REQUIRE(litepaint::read(ss, dst));
    REQUIRE(dst.strokes().size() == 2);
    REQUIRE(dst.strokes()[0].pts.size() == 1);
    REQUIRE(dst.strokes()[0].pts[0].x == 1.5f);
    REQUIRE(dst.strokes()[0].pts[0].y == 2.25f);
    REQUIRE(dst.strokes()[1].pts.size() == 3);
    REQUIRE(dst.strokes()[1].pts[1].y == 15.5f);
    REQUIRE(dst.strokes()[1].color == Rgba8{0, 128, 255, 200});
    REQUIRE(dst.strokes()[1].width == 8.0f);
}

TEST_CASE("litepaint rejects garbage and leaves the drawing alone", "[io]")
{
    Drawing d = sampleDrawing();
    const unsigned rev = d.revision();

    std::istringstream badMagic("NOTPAINT 1\n");
    REQUIRE_FALSE(litepaint::read(badMagic, d));

    std::istringstream truncated("LITEPAINT1\n1\n1 2 3 255 4 3\n1 1\n");
    REQUIRE_FALSE(litepaint::read(truncated, d));

    std::istringstream empty("");
    REQUIRE_FALSE(litepaint::read(empty, d));

    REQUIRE(d.strokes().size() == 2);
    REQUIRE(d.revision() == rev);
}

TEST_CASE("litepaint clamps out-of-range colors", "[io]")
{
    std::istringstream in("LITEPAINT1\n1\n999 -5 300 255 2 1\n3 4\n");
    Drawing d;
    REQUIRE(litepaint::read(in, d));
    REQUIRE(d.strokes()[0].color == Rgba8{255, 0, 255, 255});
}

TEST_CASE("litepaint save and load on disk", "[io]")
{
    const auto path = (std::filesystem::temp_directory_path() / "paint_test_roundtrip.litepaint").string();
    REQUIRE(litepaint::save(sampleDrawing(), path));

    Drawing d;
    REQUIRE(litepaint::load(d, path));
    REQUIRE(d.strokes().size() == 2);
    std::filesystem::remove(path);

    REQUIRE_FALSE(litepaint::load(d, path)); // now missing
}

TEST_CASE("baseName handles both separators", "[io]")
{
    REQUIRE(baseName("C:\\a\\b\\pic.litepaint") == "pic.litepaint");
    REQUIRE(baseName("/a/b/pic.litepaint") == "pic.litepaint");
    REQUIRE(baseName("pic.litepaint") == "pic.litepaint");
}

TEST_CASE("litepaint file round trip keeps the alpha of translucent strokes and shapes", "[io]")
{
    Drawing a;
    a.addStroke(Stroke{{Point{1, 2}, Point{30, 40}}, Rgba8{10, 20, 30, 128}, 6.0f});
    a.addStroke(Stroke{shape::rectPoints(shape::Box{0, 0, 50, 25}), Rgba8{200, 0, 0, 13}, 2.0f});
    std::stringstream ss;
    litepaint::write(ss, a);
    Drawing b;
    REQUIRE(litepaint::read(ss, b));
    REQUIRE(b.strokes().size() == 2);
    REQUIRE(b.strokes()[0].color == Rgba8{10, 20, 30, 128});
    REQUIRE(b.strokes()[1].color.a == 13);
    REQUIRE(b.strokes()[1].pts.size() == 5);
}

// ---- format lock (Step 10) ----

TEST_CASE("litepaint writes exactly the documented text", "[io]")
{
    Drawing d;
    d.setSize(640, 480);
    d.addStroke(Stroke{{Point{1.5f, 2.0f}, Point{3.0f, 4.25f}}, Rgba8{10, 20, 30, 255}, 4.0f});
    std::ostringstream out;
    litepaint::write(out, d);
    REQUIRE(out.str() == "LITEPAINT3\n640 480\n1\n0 10 20 30 255 4 2\n1.5 2\n3 4.25\n");
}

TEST_CASE("litepaint writes an empty page as just the header", "[io]")
{
    const Drawing d;
    std::ostringstream out;
    litepaint::write(out, d);
    REQUIRE(out.str() == "LITEPAINT3\n816 1056\n0\n");
}

TEST_CASE("litepaint writes an erase stroke with mode 1", "[io]")
{
    Drawing d;
    d.setSize(100, 100);
    d.addStroke(Stroke{{Point{1, 2}, Point{3, 4}}, Rgba8{255, 255, 255, 255}, 8.0f, StrokeMode::Erase});
    std::ostringstream out;
    litepaint::write(out, d);
    REQUIRE(out.str() == "LITEPAINT3\n100 100\n1\n1 255 255 255 255 8 2\n1 2\n3 4\n");
}

TEST_CASE("litepaint v3 round trip keeps every stroke's mode", "[io]")
{
    Drawing a;
    a.addStroke(Stroke{{Point{1, 1}, Point{2, 2}}, Rgba8{1, 2, 3, 255}, 4.0f, StrokeMode::Normal});
    a.addStroke(Stroke{{Point{3, 3}, Point{4, 4}}, kPageColor, 9.0f, StrokeMode::Erase});
    a.addStroke(Stroke{{Point{5, 5}, Point{6, 6}}, Rgba8{7, 8, 9, 128}, 1.0f, StrokeMode::Normal});
    std::stringstream ss;
    litepaint::write(ss, a);
    Drawing b;
    REQUIRE(litepaint::read(ss, b));
    REQUIRE(b.strokes().size() == 3);
    REQUIRE(b.strokes()[0].mode == StrokeMode::Normal);
    REQUIRE(b.strokes()[1].mode == StrokeMode::Erase);
    REQUIRE(b.strokes()[1].width == 9.0f);
    REQUIRE(b.strokes()[2].mode == StrokeMode::Normal);
    REQUIRE(b.strokes()[2].color == Rgba8{7, 8, 9, 128});
}

TEST_CASE("litepaint still reads version 2: every stroke is a normal stroke", "[io]")
{
    // A v2 file has no mode column. White strokes in it may have been made by
    // the old eraser, but they cannot be told from white pen strokes, so they
    // stay normal strokes (and look the same).
    std::istringstream in("LITEPAINT2\n640 480\n2\n10 20 30 255 4 2\n1 1\n2 2\n255 255 255 255 9 1\n5 5\n");
    Drawing d;
    REQUIRE(litepaint::read(in, d));
    REQUIRE(d.width() == 640);
    REQUIRE(d.strokes().size() == 2);
    REQUIRE(d.strokes()[0].color == Rgba8{10, 20, 30, 255});
    REQUIRE(d.strokes()[0].mode == StrokeMode::Normal);
    REQUIRE(d.strokes()[1].color == kPageColor);
    REQUIRE(d.strokes()[1].mode == StrokeMode::Normal);
}

TEST_CASE("litepaint v3 rejects a mode it does not know, or a missing one", "[io]")
{
    for (const char* bad : {"LITEPAINT3\n100 100\n1\n2 1 2 3 255 4 1\n5 5\n",   // mode 2: unknown
                            "LITEPAINT3\n100 100\n1\n-1 1 2 3 255 4 1\n5 5\n",  // negative
                            "LITEPAINT3\n100 100\n1\nx 1 2 3 255 4 1\n5 5\n",   // not a number
                            "LITEPAINT3\n100 100\n1\n1 2 3 255 4 1\n5 5\n"})    // v2 stroke line under a v3 magic
    {
        std::istringstream in(bad);
        Drawing d;
        d.addStroke(Stroke{{Point{9, 9}}, Rgba8{}, 1.0f});
        REQUIRE_FALSE(litepaint::read(in, d));
        REQUIRE(d.strokes().size() == 1); // a failed read leaves the drawing alone
    }
}

TEST_CASE("litepaint reads the documented text", "[io]")
{
    std::istringstream in("LITEPAINT2\n640 480\n1\n10 20 30 255 4 2\n1.5 2\n3 4.25\n");
    Drawing d;
    REQUIRE(litepaint::read(in, d));
    REQUIRE(d.width() == 640);
    REQUIRE(d.height() == 480);
    REQUIRE(d.strokes().size() == 1);
    REQUIRE(d.strokes()[0].pts[1].y == 4.25f);
    REQUIRE(d.strokes()[0].width == 4.0f);
}

TEST_CASE("litepaint round trip is exact for awkward floats", "[io]")
{
    Drawing a;
    a.setSize(8192, 8192);
    a.addStroke(Stroke{{Point{0.1f, 1.0f / 3.0f}, Point{1234.5678f, 8191.99f}, Point{-0.0001f, 1e-7f},
                        Point{3.4e10f, -2.5e-3f}},
                       Rgba8{1, 2, 3, 4}, 0.7f});
    std::stringstream ss;
    litepaint::write(ss, a);
    Drawing b;
    REQUIRE(litepaint::read(ss, b));
    const Stroke& x = a.strokes()[0];
    const Stroke& y = b.strokes()[0];
    REQUIRE(y.pts.size() == x.pts.size());
    for (size_t i = 0; i < x.pts.size(); ++i)
    {
        REQUIRE(y.pts[i].x == x.pts[i].x); // bit-exact, not just close
        REQUIRE(y.pts[i].y == x.pts[i].y);
    }
    REQUIRE(y.width == x.width);
    REQUIRE(y.color == x.color);
}

TEST_CASE("litepaint writing twice gives identical bytes (open and save changes nothing)", "[io]")
{
    Drawing a;
    a.addStroke(Stroke{{Point{0.1f, 0.2f}, Point{99.99f, 3.3f}}, Rgba8{9, 8, 7, 200}, 2.5f});
    std::stringstream first;
    litepaint::write(first, a);
    Drawing b;
    std::stringstream copy(first.str());
    REQUIRE(litepaint::read(copy, b));
    std::stringstream second;
    litepaint::write(second, b);
    REQUIRE(second.str() == first.str());
}

TEST_CASE("litepaint reads Windows line endings", "[io]")
{
    std::istringstream in("LITEPAINT2\r\n320 200\r\n1\r\n1 2 3 255 4 2\r\n5 6\r\n7 8\r\n");
    Drawing d;
    REQUIRE(litepaint::read(in, d));
    REQUIRE(d.width() == 320);
    REQUIRE(d.strokes()[0].pts[1].x == 7.0f);
}

TEST_CASE("litepaint accepts the smallest and largest page", "[io]")
{
    for (const char* text : {"LITEPAINT2\n1 1\n0\n", "LITEPAINT2\n8192 8192\n0\n", "LITEPAINT2\n1 8192\n0\n"})
    {
        std::istringstream in(text);
        Drawing d;
        REQUIRE(litepaint::read(in, d));
    }
}

TEST_CASE("litepaint refuses text after the last stroke, but not blank space", "[io]")
{
    Drawing d;
    std::istringstream notes("LITEPAINT2\n100 100\n0\nsome trailing notes\n");
    REQUIRE_FALSE(litepaint::read(notes, d));
    std::istringstream blank("LITEPAINT2\n100 100\n0\n\n  \r\n\t\n");
    REQUIRE(litepaint::read(blank, d));
}

TEST_CASE("litepaint rejects non-finite numbers and leaves the drawing alone", "[io]")
{
    Drawing d;
    d.addStroke(Stroke{{Point{1, 1}, Point{2, 2}}, Rgba8{}, 1.0f});
    const unsigned rev = d.revision();
    for (const char* bad : {"LITEPAINT2\n100 100\n1\n1 2 3 255 nan 1\n5 5\n", "LITEPAINT2\n100 100\n1\n1 2 3 255 inf 1\n5 5\n",
                            "LITEPAINT2\n100 100\n1\n1 2 3 255 4 1\nnan 5\n", "LITEPAINT2\n100 100\n1\n1 2 3 255 4 1\n5 inf\n"})
    {
        std::istringstream in(bad);
        REQUIRE_FALSE(litepaint::read(in, d));
    }
    REQUIRE(d.revision() == rev);
}

TEST_CASE("litepaint clamps out-of-range colors on read", "[io]")
{
    std::istringstream in("LITEPAINT2\n100 100\n1\n-5 300 128 999 4 1\n5 5\n");
    Drawing d;
    REQUIRE(litepaint::read(in, d));
    REQUIRE(d.strokes()[0].color == Rgba8{0, 255, 128, 255});
}

TEST_CASE("litepaint writes a non-finite coordinate as 0 so the file stays readable", "[io]")
{
    Drawing a;
    a.addStroke(Stroke{{Point{std::nanf(""), 1.0f}, Point{2.0f, 3.0f}}, Rgba8{}, 1.0f});
    std::stringstream ss;
    litepaint::write(ss, a);
    Drawing b;
    REQUIRE(litepaint::read(ss, b));
    REQUIRE(b.strokes()[0].pts[0].x == 0.0f);
    REQUIRE(b.strokes()[0].pts[1].x == 2.0f);
}

TEST_CASE("litepaint save replaces an existing file and leaves no temporary file", "[io]")
{
    namespace fs = std::filesystem;
    const std::string path = (fs::temp_directory_path() / "paint_test_atomic.litepaint").string();
    Drawing a;
    a.addStroke(Stroke{{Point{1, 1}, Point{2, 2}}, Rgba8{}, 1.0f});
    REQUIRE(litepaint::save(a, path));
    a.addStroke(Stroke{{Point{3, 3}, Point{4, 4}}, Rgba8{}, 1.0f});
    REQUIRE(litepaint::save(a, path));
    REQUIRE_FALSE(fs::exists(path + ".tmp"));
    Drawing b;
    REQUIRE(litepaint::load(b, path));
    REQUIRE(b.strokes().size() == 2);
    fs::remove(path);
}

TEST_CASE("litepaint failed save keeps the old file and returns false", "[io]")
{
    namespace fs = std::filesystem;
    const std::string path = (fs::temp_directory_path() / "paint_test_atomic_fail.litepaint").string();
    Drawing a;
    a.addStroke(Stroke{{Point{1, 1}, Point{2, 2}}, Rgba8{}, 1.0f});
    REQUIRE(litepaint::save(a, path));

    fs::create_directory(path + ".tmp"); // the temporary file cannot be created
    Drawing bigger;
    bigger.addStroke(Stroke{{Point{9, 9}, Point{8, 8}}, Rgba8{}, 1.0f});
    bigger.addStroke(Stroke{{Point{7, 7}, Point{6, 6}}, Rgba8{}, 1.0f});
    REQUIRE_FALSE(litepaint::save(bigger, path));
    fs::remove(path + ".tmp");

    Drawing c;
    REQUIRE(litepaint::load(c, path)); // the old file is intact
    REQUIRE(c.strokes().size() == 1);
    fs::remove(path);
}

TEST_CASE("litepaint save into a missing folder fails cleanly", "[io]")
{
    Drawing a;
    REQUIRE_FALSE(litepaint::save(a, "/definitely/not/here/x.litepaint"));
}
