// AppState: the file commands that tie io/ to the state.

TEST_CASE("AppState open of a missing file fails and says so", "[app]")
{
    AppState s;
    s.drawing.beginStroke({0, 0}, Rgba8{}, 1.0f);
    s.drawing.endStroke();

    REQUIRE_FALSE(s.openFile("/definitely/not/here/x.litepaint"));
    REQUIRE(s.notice.current() == "Could not open x.litepaint");
    REQUIRE(s.title == "Untitled");
    REQUIRE(s.drawing.strokes().size() == 1); // untouched
}

TEST_CASE("AppState save then open round trip sets the title", "[app]")
{
    const auto path = (std::filesystem::temp_directory_path() / "paint_test_state.litepaint").string();

    AppState a;
    a.drawing.beginStroke({3, 4}, Rgba8{1, 2, 3, 255}, 2.0f);
    a.drawing.endStroke();
    REQUIRE(a.saveFile(path));
    REQUIRE(a.title == "paint_test_state.litepaint");
    REQUIRE(a.notice.current() == "Saved paint_test_state.litepaint");

    AppState b;
    REQUIRE(b.openFile(path));
    REQUIRE(b.title == "paint_test_state.litepaint");
    REQUIRE(b.drawing.strokes().size() == 1);
    std::filesystem::remove(path);
}

TEST_CASE("AppState dropped files", "[app]")
{
    AppState s;
    s.openDropped({}); // text, not files
    REQUIRE_FALSE(s.notice.current().empty());

    s.openDropped({"/nope/a.litepaint", "/nope/b.litepaint"});
    REQUIRE(s.notice.current() == "None of the 2 dropped files could be opened");

    const auto path = (std::filesystem::temp_directory_path() / "paint_test_drop.litepaint").string();
    AppState w;
    w.drawing.beginStroke({0, 0}, Rgba8{}, 1.0f);
    w.drawing.endStroke();
    REQUIRE(w.saveFile(path));
    s.openDropped({"/nope/a.litepaint", path}); // the first that loads wins
    REQUIRE(s.drawing.strokes().size() == 1);
    std::filesystem::remove(path);
}
