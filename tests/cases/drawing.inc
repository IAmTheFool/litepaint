// Drawing: strokes, undo/redo, revision. Notice and brush presets.

TEST_CASE("Drawing starts a stroke and extends it", "[drawing]")
{
    Drawing d;
    d.beginStroke({1, 2}, Rgba8{10, 20, 30, 255}, 4.0f);
    REQUIRE(d.strokeOpen());
    REQUIRE(d.strokes().size() == 1);
    REQUIRE(d.extendStroke({5, 6}, 1.0f));
    d.endStroke();

    REQUIRE_FALSE(d.strokeOpen());
    const Stroke& s = d.strokes().back();
    REQUIRE(s.pts.size() == 2);
    REQUIRE(s.pts[1].x == 5.0f);
    REQUIRE(s.color == Rgba8{10, 20, 30, 255});
    REQUIRE(s.width == 4.0f);
}

TEST_CASE("Drawing skips points closer than minDist", "[drawing]")
{
    Drawing d;
    d.beginStroke({0, 0}, Rgba8{}, 1.0f);
    REQUIRE_FALSE(d.extendStroke({0.5f, 0.0f}, 1.0f));
    REQUIRE(d.extendStroke({2.0f, 0.0f}, 1.0f));
    REQUIRE(d.strokes().back().pts.size() == 2);
}

TEST_CASE("Drawing ignores extend without an open stroke", "[drawing]")
{
    Drawing d;
    REQUIRE_FALSE(d.extendStroke({1, 1}, 0.0f));
    d.beginStroke({0, 0}, Rgba8{}, 1.0f);
    d.endStroke();
    REQUIRE_FALSE(d.extendStroke({1, 1}, 0.0f));
}

TEST_CASE("Drawing undo and redo", "[drawing]")
{
    Drawing d;
    for (int i = 0; i < 3; ++i)
    {
        d.beginStroke({float(i), 0}, Rgba8{}, 1.0f);
        d.endStroke();
    }
    REQUIRE(d.undo());
    REQUIRE(d.undo());
    REQUIRE(d.strokes().size() == 1);
    REQUIRE(d.canRedo());
    REQUIRE(d.redo());
    REQUIRE(d.strokes().size() == 2);
    REQUIRE(d.strokes().back().pts[0].x == 1.0f); // redo restores the same stroke
}

TEST_CASE("Drawing: a new stroke discards redo history", "[drawing]")
{
    Drawing d;
    d.beginStroke({0, 0}, Rgba8{}, 1.0f);
    d.endStroke();
    d.undo();
    REQUIRE(d.canRedo());
    d.beginStroke({9, 9}, Rgba8{}, 1.0f);
    d.endStroke();
    REQUIRE_FALSE(d.canRedo());
    REQUIRE_FALSE(d.redo());
}

TEST_CASE("Drawing cannot undo while a stroke is open", "[drawing]")
{
    Drawing d;
    d.beginStroke({0, 0}, Rgba8{}, 1.0f);
    REQUIRE_FALSE(d.canUndo());
    REQUIRE_FALSE(d.undo());
    d.endStroke();
    REQUIRE(d.canUndo());
}

TEST_CASE("Drawing clear empties the page as one undo step", "[drawing]")
{
    Drawing d;
    d.beginStroke({0, 0}, Rgba8{}, 1.0f);
    d.endStroke();
    d.undo();
    d.beginStroke({1, 1}, Rgba8{}, 1.0f);
    d.endStroke();
    d.clear();
    REQUIRE(d.strokes().empty());
    REQUIRE(d.canUndo());       // Clear can be taken back
    REQUIRE_FALSE(d.canRedo()); // and, like any edit, it discarded the redo history
    REQUIRE(d.undo());
    REQUIRE(d.strokes().size() == 1);
    REQUIRE(d.strokes()[0].pts[0].x == 1.0f);
}

TEST_CASE("Drawing revision changes on every edit", "[drawing]")
{
    Drawing d;
    unsigned r = d.revision();
    d.beginStroke({0, 0}, Rgba8{}, 1.0f);
    REQUIRE(d.revision() != r);
    r = d.revision();
    d.extendStroke({5, 5}, 1.0f);
    REQUIRE(d.revision() != r);
    r = d.revision();
    d.extendStroke({5, 5}, 1.0f); // skipped point: nothing changed
    REQUIRE(d.revision() == r);
    d.endStroke();
    d.undo();
    REQUIRE(d.revision() != r);
}

TEST_CASE("Notice shows text until it expires", "[notice]")
{
    Notice n;
    REQUIRE(n.current().empty());
    n.set("hello", std::chrono::seconds(60));
    REQUIRE(n.current() == "hello");
    n.set("gone", std::chrono::seconds(0));
    REQUIRE(n.current().empty());
}

TEST_CASE("Brush defaults and presets", "[brush]")
{
    Brush b;
    REQUIRE(b.width == 4.0f);
    REQUIRE(kPalette.size() == 10);
    bool hasDefaultSize = false;
    for (const BrushSize& s : kBrushSizes)
        hasDefaultSize = hasDefaultSize || s.width == b.width;
    REQUIRE(hasDefaultSize); // the initially selected size has a button
}

TEST_CASE("Drawing addStroke adds a finished stroke as one undo step", "[drawing]")
{
    Drawing d;
    d.beginStroke(Point{0, 0}, Rgba8{}, 1.0f);
    d.endStroke();
    d.undo(); // leaves something to redo
    REQUIRE(d.canRedo());
    const unsigned rev = d.revision();

    d.addStroke(Stroke{{Point{1, 1}, Point{5, 5}}, Rgba8{1, 2, 3, 255}, 7.0f});
    REQUIRE(d.revision() != rev);
    REQUIRE(d.strokes().size() == 1);
    REQUIRE(d.strokes()[0].pts.size() == 2);
    REQUIRE(d.strokes()[0].width == 7.0f);
    REQUIRE_FALSE(d.strokeOpen());
    REQUIRE_FALSE(d.canRedo()); // like any new stroke, it discards redo
    REQUIRE(d.undo());
    REQUIRE(d.strokes().empty());
}
