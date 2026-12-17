// The File menu's recent files: the list (state/recent_files.hpp), the file it is kept in
// (io/recent_files_file.hpp), where that file lives, and how AppState keeps the list while
// files are opened and saved. No liteui. Uses `tempPath`, `drawOneStroke` and `testCodec`.

namespace
{
std::vector<std::string> rfNames(int n, const char* prefix = "/p/f")
{
    std::vector<std::string> v;
    for (int i = 0; i < n; ++i)
        v.push_back(std::string(prefix) + std::to_string(i) + ".png");
    return v;
}

// Is `s` well-formed UTF-8?
bool rfValidUtf8(const std::string& s)
{
    std::size_t i = 0;
    while (i < s.size())
    {
        const unsigned char c = static_cast<unsigned char>(s[i]);
        const std::size_t n = c < 0x80 ? 1 : (c >> 5) == 0x6 ? 2 : (c >> 4) == 0xE ? 3 : (c >> 3) == 0x1E ? 4 : 0;
        if (n == 0 || i + n > s.size())
            return false;
        for (std::size_t k = 1; k < n; ++k)
            if ((static_cast<unsigned char>(s[i + k]) & 0xC0u) != 0x80u)
                return false;
        i += n;
    }
    return true;
}
} // namespace

// ---- The list ---------------------------------------------------------------------------------------

TEST_CASE("RecentFiles: newest first, a repeat moves to the top, at most 10", "[recent]")
{
    RecentFiles r;
    REQUIRE(r.empty());
    r.add("/a.png");
    r.add("/b.png");
    r.add("/c.png");
    REQUIRE(r.paths() == std::vector<std::string>{"/c.png", "/b.png", "/a.png"});
    r.add("/a.png"); // opened again: up it goes, not listed twice
    REQUIRE(r.paths() == std::vector<std::string>{"/a.png", "/c.png", "/b.png"});
    r.add("/a.png");
    REQUIRE(r.size() == 3);

    RecentFiles many;
    for (const std::string& p : rfNames(15))
        many.add(p);
    REQUIRE(many.size() == RecentFiles::kMax);
    REQUIRE(RecentFiles::kMax == 10);
    REQUIRE(many.paths().front() == "/p/f14.png"); // the newest
    REQUIRE(many.paths().back() == "/p/f5.png");   // the oldest that still fits
    many.add("/p/f7.png");                          // a listed one moves up without pushing anything out
    REQUIRE(many.size() == 10);
    REQUIRE(many.paths().front() == "/p/f7.png");
    REQUIRE(many.paths().back() == "/p/f5.png");
    many.add("/new.png"); // a new one pushes the oldest out
    REQUIRE(many.size() == 10);
    REQUIRE(many.paths().back() == "/p/f6.png");
}

TEST_CASE("RecentFiles: empty paths are ignored; remove and clear", "[recent]")
{
    RecentFiles r;
    r.add("");
    REQUIRE(r.empty());
    r.load(rfNames(3));
    r.remove("/p/f1.png");
    REQUIRE(r.paths() == std::vector<std::string>{"/p/f0.png", "/p/f2.png"});
    r.remove("/not/listed.png");
    REQUIRE(r.size() == 2);
    r.clear();
    REQUIRE(r.empty());
    r.clear();
    REQUIRE(r.empty());
}

TEST_CASE("RecentFiles: the revision and onChange move only when the list really changes", "[recent]")
{
    RecentFiles r;
    int calls = 0;
    std::vector<std::string> last;
    r.onChange = [&](const std::vector<std::string>& l) { ++calls; last = l; };
    const unsigned r0 = r.revision();
    r.add("");                  // nothing
    r.remove("/none.png");      // nothing
    r.clear();                  // already empty
    REQUIRE(r.revision() == r0);
    REQUIRE(calls == 0);
    r.add("/a.png");
    REQUIRE(r.revision() == r0 + 1);
    REQUIRE(calls == 1);
    REQUIRE(last == std::vector<std::string>{"/a.png"});
    r.add("/a.png"); // already on top: no change
    REQUIRE(calls == 1);
    r.add("/b.png");
    r.add("/a.png"); // a move is a change
    REQUIRE(calls == 3);
    REQUIRE(last == std::vector<std::string>{"/a.png", "/b.png"});
    r.remove("/a.png");
    REQUIRE(calls == 4);
    r.clear();
    REQUIRE(calls == 5);
    REQUIRE(last.empty());
}

TEST_CASE("RecentFiles: load cleans what the file held and does not call onChange", "[recent]")
{
    RecentFiles r;
    int calls = 0;
    r.onChange = [&](const std::vector<std::string>&) { ++calls; };
    std::vector<std::string> input = {"/a.png", "", "/b.png", "/a.png", "/c.png"};
    for (const std::string& p : rfNames(20, "/q/"))
        input.push_back(p);
    r.load(input);
    REQUIRE(calls == 0);
    REQUIRE(r.size() == 10);
    REQUIRE(r.paths()[0] == "/a.png"); // the order of the file, repeats and blanks gone
    REQUIRE(r.paths()[1] == "/b.png");
    REQUIRE(r.paths()[2] == "/c.png");
    const unsigned rev = r.revision();
    r.load(r.paths()); // the same list again: no change
    REQUIRE(r.revision() == rev);
    r.load({});
    REQUIRE(r.empty());
}

TEST_CASE("RecentFiles: the menu label is numbered, the file name only, and a long one is cut in the middle", "[recent]")
{
    RecentFiles r;
    r.load({"/a/b/pic.png", "C:\\x\\y\\drawing.jpg"});
    REQUIRE(r.label(0) == "1  pic.png");
    REQUIRE(r.label(1) == "2  drawing.jpg");
    REQUIRE(r.label(2).empty()); // no such entry
    REQUIRE(r.label(99).empty());

    const std::string longName = std::string(60, 'x') + ".png";
    r.load({"/d/" + longName});
    const std::string cut = r.label(0);
    REQUIRE(cut.size() <= 3 + 36);
    REQUIRE(cut.find("...") != std::string::npos);
    REQUIRE(cut.substr(cut.size() - 4) == ".png"); // the extension stays visible
    REQUIRE(RecentFiles::shorten("short.png", 36) == "short.png");
    REQUIRE(RecentFiles::shorten("abcdefghij", 5) == "abcdefghij"); // too small a limit to cut sensibly
    REQUIRE(RecentFiles::shorten(std::string(100, 'a'), 20).size() <= 20);
}

TEST_CASE("RecentFiles: cutting a name never breaks a UTF-8 character", "[recent]")
{
    // Two-, three- and four-byte characters, so some cut lands inside one at every length.
    const std::string name = "\xC3\xA9\xE6\x97\xA5\xF0\x9F\x98\x80" "abc\xC3\xA9\xE6\x97\xA5\xF0\x9F\x98\x80" "def\xC3\xA9\xE6\x97\xA5\xF0\x9F\x98\x80" "ghi.png";
    REQUIRE(rfValidUtf8(name));
    for (std::size_t limit = 8; limit < name.size() + 2; ++limit)
    {
        const std::string cut = RecentFiles::shorten(name, limit);
        INFO("limit " << limit);
        REQUIRE(rfValidUtf8(cut));
        REQUIRE(cut.size() <= std::max(limit, name.size() > limit ? limit : name.size()));
    }
}

// ---- The file it is kept in ------------------------------------------------------------------------

TEST_CASE("recent file text: round trip, header required, tolerant reading", "[recent][file]")
{
    const std::vector<std::string> paths = {"/a/b c.png", "C:\\x\\y.jpg", "/home/\xC3\xA9t\xC3\xA9/pic.tif"};
    const std::string text = recentfile::serialize(paths);
    REQUIRE(text.substr(0, 18) == "LITEPAINT-RECENT 1");
    REQUIRE(recentfile::parse(text) == paths);

    // CRLF, blank lines and a missing final newline.
    REQUIRE(recentfile::parse("LITEPAINT-RECENT 1\r\n/a.png\r\n\r\n/b.png") == std::vector<std::string>{"/a.png", "/b.png"});
    // No header, a wrong one, or nothing: no list.
    REQUIRE(recentfile::parse("").empty());
    REQUIRE(recentfile::parse("/a.png\n/b.png\n").empty());
    REQUIRE(recentfile::parse("LITEPAINT-RECENT").empty());
    REQUIRE(recentfile::parse("hello\nLITEPAINT-RECENT 1\n/a.png\n").empty());
    REQUIRE(recentfile::parse("LITEPAINT-RECENT 1").empty()); // a header and no lines
    REQUIRE(recentfile::parse("LITEPAINT-RECENT 1\n").empty());
}

TEST_CASE("recent file text: hostile lines are left out, the list is capped", "[recent][file]")
{
    std::string text = "LITEPAINT-RECENT 1\n/ok.png\n";
    text += std::string(recentfile::kMaxLineBytes + 1, 'x') + "\n"; // too long to be a path
    text += std::string("/with\0nul.png", 13) + "\n";               // a NUL
    text += "/ok2.png\n";
    REQUIRE(recentfile::parse(text) == std::vector<std::string>{"/ok.png", "/ok2.png"});

    std::string many = "LITEPAINT-RECENT 1\n";
    for (int i = 0; i < 50; ++i)
        many += "/f" + std::to_string(i) + ".png\n";
    const std::vector<std::string> got = recentfile::parse(many);
    REQUIRE(got.size() == 10);
    REQUIRE(got.front() == "/f0.png");

    // Writing leaves out what a line cannot hold, and caps too.
    const std::string out = recentfile::serialize({"/a.png", "/b\nc.png", "", "/d\r.png", "/e.png"});
    REQUIRE(recentfile::parse(out) == std::vector<std::string>{"/a.png", "/e.png"});
    REQUIRE(recentfile::parse(recentfile::serialize(rfNames(40))).size() == 10);
    REQUIRE(recentfile::parse(recentfile::serialize({std::string(5000, 'p')})).empty());
}

TEST_CASE("recent file text: any bytes at all give a short list of short lines and never crash", "[recent][file][robust]")
{
    std::mt19937 rng(5);
    for (int round = 0; round < 3000; ++round)
    {
        std::string text = round % 2 == 0 ? "LITEPAINT-RECENT 1\n" : "";
        for (int i = 0, n = static_cast<int>(rng() % 200); i < n; ++i)
            text.push_back(static_cast<char>(rng() % 4 == 0 ? '\n' : rng() & 0xFF));
        const std::vector<std::string> got = recentfile::parse(text);
        REQUIRE(got.size() <= 10);
        for (const std::string& p : got)
        {
            REQUIRE_FALSE(p.empty());
            REQUIRE(p.size() <= recentfile::kMaxLineBytes);
            REQUIRE(p.find('\n') == std::string::npos);
        }
    }
}

TEST_CASE("recent file location: the config folder from the environment", "[recent][file]")
{
    auto envOf = [](std::map<std::string, std::string> vars)
    {
        return [vars = std::move(vars)](const char* name) -> const char*
        {
            const auto it = vars.find(name);
            return it == vars.end() ? nullptr : it->second.c_str();
        };
    };
    using std::filesystem::path;
    // Windows: APPDATA wins.
    REQUIRE(recentfile::configFile(envOf({{"APPDATA", "C:/Users/me/AppData/Roaming"}, {"HOME", "/h"}})) == path("C:/Users/me/AppData/Roaming") / "LitePaint" / "recent.txt");
    // Linux: XDG_CONFIG_HOME, then ~/.config.
    REQUIRE(recentfile::configFile(envOf({{"XDG_CONFIG_HOME", "/x/cfg"}, {"HOME", "/h"}})) == path("/x/cfg") / "litepaint" / "recent.txt");
    REQUIRE(recentfile::configFile(envOf({{"HOME", "/home/me"}})) == path("/home/me") / ".config" / "litepaint" / "recent.txt");
    // A variable that is set to nothing counts as not set.
    REQUIRE(recentfile::configFile(envOf({{"APPDATA", ""}, {"XDG_CONFIG_HOME", ""}, {"HOME", "/home/me"}})) == path("/home/me") / ".config" / "litepaint" / "recent.txt");
    // Nowhere to keep it: no file, and the list is simply not kept.
    REQUIRE_FALSE(recentfile::configFile(envOf({})).has_value());
    REQUIRE_FALSE(recentfile::configFile(envOf({{"HOME", ""}})).has_value());
}

TEST_CASE("recent file on disk: saved and loaded back, folders made, a bad file is an empty list", "[recent][file]")
{
    namespace fs = std::filesystem;
    const fs::path dir = fs::temp_directory_path() / "paint_test_recent_dir";
    fs::remove_all(dir);
    const fs::path file = dir / "nested" / "litepaint" / "recent.txt";
    REQUIRE(recentfile::load(file).empty()); // missing
    const std::vector<std::string> paths = {"/a/one.png", "/b/two words.jpg"};
    REQUIRE(recentfile::save(file, paths)); // makes the folders
    REQUIRE(fs::exists(file));
    REQUIRE(recentfile::load(file) == paths);
    REQUIRE(recentfile::save(file, {"/c.png"})); // overwrites
    REQUIRE(recentfile::load(file) == std::vector<std::string>{"/c.png"});
    REQUIRE(recentfile::save(file, {}));
    REQUIRE(recentfile::load(file).empty());

    std::ofstream(file, std::ios::binary) << "this is not a list at all\n\x01\x02\x03";
    REQUIRE(recentfile::load(file).empty()); // damaged: empty, not an error
    {
        std::ofstream big(file, std::ios::binary);
        big << "LITEPAINT-RECENT 1\n";
        const std::string line(1000, 'z');
        for (std::size_t i = 0; i < 2000; ++i)
            big << '/' << line << '\n'; // about 2 MB: past what a list can be
    }
    REQUIRE(recentfile::load(file).empty());
    // The folder cannot be made (a file is in the way): false, no crash.
    const fs::path blocked = dir / "blocker";
    std::ofstream(blocked, std::ios::binary) << "x";
    REQUIRE_FALSE(recentfile::save(blocked / "sub" / "recent.txt", paths));
    fs::remove_all(dir);
}

// ---- AppState keeps the list --------------------------------------------------------------------------

TEST_CASE("AppState: opening and saving put the file on top of the recent list", "[recent][app]")
{
    AppState s;
    s.ports.useImageCodec(&testCodec());
    const std::string a = tempPath("paint_test_recent_a.png"), b = tempPath("paint_test_recent_b.png");
    drawOneStroke(s);
    REQUIRE(s.saveFile(a));
    REQUIRE(s.recent.paths() == std::vector<std::string>{a});
    REQUIRE(s.saveFile(b));
    REQUIRE(s.recent.paths() == std::vector<std::string>{b, a});
    REQUIRE(s.openFile(a)); // opening a listed file moves it up
    REQUIRE(s.recent.paths() == std::vector<std::string>{a, b});
    // The same through the background jobs (run to the end with no pool).
    REQUIRE(saveFileAsync(s, b));
    REQUIRE(s.recent.paths().front() == b);
    REQUIRE(openFileAsync(s, a));
    REQUIRE(s.recent.paths().front() == a);
    std::filesystem::remove(a);
    std::filesystem::remove(b);
}

TEST_CASE("AppState: a failed open or save adds nothing to the recent list", "[recent][app]")
{
    AppState s;
    s.ports.useImageCodec(&testCodec());
    REQUIRE_FALSE(s.openFile(tempPath("paint_test_recent_missing.png")));
    REQUIRE(s.recent.empty());
    const std::string junk = tempPath("paint_test_recent_junk.png");
    std::ofstream(junk, std::ios::binary) << "not a picture";
    REQUIRE_FALSE(s.openFile(junk));
    REQUIRE(s.recent.empty());
    drawOneStroke(s);
    REQUIRE_FALSE(s.saveFile((std::filesystem::temp_directory_path() / "paint_no_such_dir_xyz" / "a.png").string()));
    REQUIRE(s.recent.empty());
    std::filesystem::remove(junk);
}

TEST_CASE("Open recent: the file opens and goes up; one that cannot be opened is taken off the list", "[recent][app]")
{
    AppState s;
    s.ports.useImageCodec(&testCodec());
    const std::string good = tempPath("paint_test_recent_good.png"), gone = tempPath("paint_test_recent_gone.png");
    drawOneStroke(s);
    REQUIRE(s.saveFile(good));
    REQUIRE(s.saveFile(gone));
    REQUIRE(s.recent.paths() == std::vector<std::string>{gone, good});
    std::filesystem::remove(gone); // moved or deleted since
    openRecentGuarded(s, gone);
    REQUIRE(s.recent.paths() == std::vector<std::string>{good}); // dropped
    REQUIRE(s.notice.current().find("Could not open") != std::string::npos);
    REQUIRE(s.currentPath == gone); // the document is as it was (the last save), not replaced
    openRecentGuarded(s, good);
    REQUIRE(s.currentPath == good);
    REQUIRE(s.recent.paths().front() == good);
    std::filesystem::remove(good);
}

TEST_CASE("Open recent asks \"Save changes?\" first when there is unsaved work", "[recent][app]")
{
    AppState s;
    s.ports.useImageCodec(&testCodec());
    const std::string other = tempPath("paint_test_recent_other.png");
    AppState w;
    w.ports.useImageCodec(&testCodec());
    drawOneStroke(w);
    REQUIRE(w.saveFile(other));
    drawOneStroke(s);
    drawOneStroke(s); // two strokes, unsaved
    openRecentGuarded(s, other);
    REQUIRE(s.askingToSave());
    REQUIRE(dotCount(s.artwork.bitmap()) == 2); // nothing opened yet
    s.cancelPending();
    REQUIRE(dotCount(s.artwork.bitmap()) == 2);
    openRecentGuarded(s, other);
    s.proceed(); // "Don't save"
    REQUIRE(dotCount(s.artwork.bitmap()) == 1);
    std::filesystem::remove(other);
}
