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
