// The settings file: the text format and its tolerant reading (io/settings_file.hpp), the custom-color
// slots it puts back (CustomColors::restore), the folder of a path (folderOf), where the file lives
// and the file on disk. No liteui. The state side (what is kept, when it is written, the old
// recent.txt) is in settings_store.inc. Uses `must`.

namespace
{
using settingsfile::Settings;

// Custom colors with the given slots filled and `next` as the slot to fill next.
CustomColors seColors(std::initializer_list<std::pair<std::size_t, Rgba8>> filled, std::size_t next)
{
    CustomColors::Slots slots{};
    for (const auto& [i, c] : filled)
        slots[i] = c;
    CustomColors out;
    out.restore(slots, next);
    return out;
}

// A settings value with something in every part.
Settings seSample()
{
    Settings s;
    s.wheelZooms = true;
    s.smoothEdges = true;
    s.lastFolder = "/home/me/My Pictures = 2026";
    s.recent = {"/home/me/a b.png", "C:\\x\\y=z.jpg", "/home/\xC3\xA9t\xC3\xA9/pic.tif"};
    s.customColors = seColors({{0, Rgba8{255, 136, 0, 255}}, {3, Rgba8{1, 2, 3, 255}}, {15, Rgba8{255, 255, 255, 255}}}, 4);
    return s;
}

// Parses `text`, which must be a settings file.
Settings seParse(std::string_view text) { return must(settingsfile::parse(text)); }

// A random mix of valid and broken lines, for the property tests.
std::string seRandomText(std::mt19937& rng)
{
    static const char* const keys[] = {"wheel_zooms", "smooth_edges", "last_folder", "recent", "custom_next", "custom.0",
                                       "custom.7",    "custom.15",    "custom.16",   "custom.", "bogus",       ""};
    static const char* const values[] = {"1",       "0",          "true",       "false", "maybe", "",       "#FF8800",
                                         "f80",     "#GG0000",    "/a/b.png",   "C:\\x.png", "16", "3",    "99999999999999999999",
                                         "-1",      " 2",         "/with=equals", "\xC3\xA9"};
    std::string text = rng() % 8 == 0 ? "" : "LITEPAINT-SETTINGS 1\n";
    for (int i = 0, n = static_cast<int>(rng() % 40); i < n; ++i)
    {
        switch (rng() % 8)
        {
        case 0: // bytes of any kind
            for (int k = 0, m = static_cast<int>(rng() % 30); k < m; ++k)
                text.push_back(static_cast<char>(rng() % 5 == 0 ? '\n' : rng() & 0xFF));
            break;
        case 1: // a line that is too long
            text += std::string(5000, 'x') + "\n";
            break;
        default:
            text += keys[rng() % std::size(keys)];
            text += '=';
            text += values[rng() % std::size(values)];
            text += rng() % 4 == 0 ? "\r\n" : "\n";
        }
    }
    return text;
}
} // namespace

// ---- the custom colors, put back -------------------------------------------------------------------

TEST_CASE("CustomColors: restore puts back the slots and the slot to fill next", "[settingsfile][colors]")
{
    CustomColors a;
    a.add(Rgba8{10, 20, 30, 255});
    a.add(Rgba8{40, 50, 60, 255});
    a.add(Rgba8{70, 80, 90, 255});
    REQUIRE(a.nextSlot() == 3);

    CustomColors::Slots slots{};
    for (std::size_t i = 0; i < CustomColors::kSlots; ++i)
        slots[i] = a.slot(i);
    CustomColors b;
    b.restore(slots, a.nextSlot());
    REQUIRE(b == a);
    REQUIRE(b.count() == 3);
    REQUIRE(b.add(Rgba8{1, 1, 1, 255}) == 3); // carries on where it was
    REQUIRE(b.nextSlot() == 4);
    REQUIRE_FALSE(b == a);
}

TEST_CASE("CustomColors: a next slot that is no slot becomes the first empty one, or the first when all are full", "[settingsfile][colors]")
{
    const Rgba8 c{9, 9, 9, 255};
    REQUIRE(seColors({{0, c}, {1, c}, {2, c}}, 99).nextSlot() == 3);
    REQUIRE(seColors({{0, c}, {2, c}}, CustomColors::kSlots).nextSlot() == 1);
    REQUIRE(seColors({}, 500).nextSlot() == 0);
    CustomColors::Slots full{};
    for (auto& s : full)
        s = c;
    CustomColors f;
    f.restore(full, 77);
    REQUIRE(f.nextSlot() == 0);
    REQUIRE(f.count() == CustomColors::kSlots);
    // A next slot that is one is kept, even when something is in it: the ring may have wrapped.
    REQUIRE(seColors({{0, c}, {1, c}, {2, c}}, 1).nextSlot() == 1);
    REQUIRE(seColors({{0, c}, {1, c}, {2, c}}, 15).nextSlot() == 15);
    // From 15 the next add fills 15 and then wraps to 0.
    CustomColors w = seColors({}, 15);
    REQUIRE(w.add(c) == 15);
    REQUIRE(w.nextSlot() == 0);
}

// ---- the folder of a path --------------------------------------------------------------------------

TEST_CASE("folderOf: the folder part of a path, both kinds of separator, a root keeps its separator", "[settingsfile]")
{
    REQUIRE(folderOf("/a/b/pic.png") == "/a/b");
    REQUIRE(folderOf("C:\\a\\b\\pic.png") == "C:\\a\\b");
    REQUIRE(folderOf("C:/a/pic.png") == "C:/a");
    REQUIRE(folderOf("/pic.png") == "/");
    REQUIRE(folderOf("C:\\pic.png") == "C:\\");
    REQUIRE(folderOf("pic.png").empty()); // no folder
    REQUIRE(folderOf("").empty());
    REQUIRE(folderOf("/a/b/") == "/a/b"); // a name that ends in a separator: the folder is what is before it
    REQUIRE(folderOf("/home/\xC3\xA9t\xC3\xA9/p.png") == "/home/\xC3\xA9t\xC3\xA9");
}

// ---- the text --------------------------------------------------------------------------------------

TEST_CASE("settings text: the exact text for the defaults and for a sample", "[settingsfile][file]")
{
    REQUIRE(settingsfile::serialize(Settings{}) ==
            "LITEPAINT-SETTINGS 1\nwheel_zooms=0\nsmooth_edges=0\ncustom_next=0\n");

    Settings s;
    s.wheelZooms = true;
    s.lastFolder = "/p/q";
    s.customColors = seColors({{0, Rgba8{255, 136, 0, 255}}, {1, Rgba8{1, 2, 3, 255}}}, 2);
    s.recent = {"/a.png", "/b.png"};
    REQUIRE(settingsfile::serialize(s) ==
            "LITEPAINT-SETTINGS 1\n"
            "wheel_zooms=1\n"
            "smooth_edges=0\n"
            "last_folder=/p/q\n"
            "custom_next=2\n"
            "custom.0=#FF8800\n"
            "custom.1=#010203\n"
            "recent=/a.png\n"
            "recent=/b.png\n");
}

TEST_CASE("settings text: everything survives a round trip", "[settingsfile][file]")
{
    const Settings s = seSample();
    const std::string text = settingsfile::serialize(s);
    REQUIRE(text.substr(0, 21) == "LITEPAINT-SETTINGS 1\n");
    REQUIRE(seParse(text) == s);
    REQUIRE(settingsfile::serialize(seParse(text)) == text); // and the same text again
    REQUIRE(seParse(settingsfile::serialize(Settings{})) == Settings{});
    // The sample's sparse custom slots and next slot are what came back, not just "some colors".
    const Settings back = seParse(text);
    REQUIRE(back.customColors.count() == 3);
    REQUIRE(back.customColors.slot(3) == Rgba8{1, 2, 3, 255});
    REQUIRE_FALSE(back.customColors.slot(1).has_value());
    REQUIRE(back.customColors.nextSlot() == 4);
}

TEST_CASE("settings text: the header must be the whole first line", "[settingsfile][file]")
{
    REQUIRE_FALSE(settingsfile::parse("").has_value());
    REQUIRE_FALSE(settingsfile::parse("hello\n").has_value());
    REQUIRE_FALSE(settingsfile::parse("LITEPAINT-SETTINGS").has_value());
    REQUIRE_FALSE(settingsfile::parse("LITEPAINT-SETTINGS 2\nwheel_zooms=1\n").has_value()); // another version: not ours
    REQUIRE_FALSE(settingsfile::parse("LITEPAINT-SETTINGS 1x\nwheel_zooms=1\n").has_value());
    REQUIRE_FALSE(settingsfile::parse(" LITEPAINT-SETTINGS 1\nwheel_zooms=1\n").has_value());
    REQUIRE_FALSE(settingsfile::parse("\nLITEPAINT-SETTINGS 1\nwheel_zooms=1\n").has_value());
    REQUIRE_FALSE(settingsfile::parse("wheel_zooms=1\nLITEPAINT-SETTINGS 1\n").has_value());
    REQUIRE_FALSE(settingsfile::parse("LITEPAINT-RECENT 1\n/a.png\n").has_value()); // the old file is not this one
    // A header and nothing more is a settings file: the defaults.
    REQUIRE(seParse("LITEPAINT-SETTINGS 1") == Settings{});
    REQUIRE(seParse("LITEPAINT-SETTINGS 1\n") == Settings{});
    REQUIRE(seParse("LITEPAINT-SETTINGS 1\r\nwheel_zooms=1\r\n").wheelZooms);
}

TEST_CASE("settings text: reading skips what makes no sense and keeps the rest", "[settingsfile][file]")
{
    // CRLF, no final newline, unknown keys, lines with no '=', blank lines.
    const Settings s = seParse("LITEPAINT-SETTINGS 1\r\nwheel_zooms=1\r\n\r\nfuture_key=whatever\r\nno equals sign\r\n"
                               "smooth_edges=true\r\nrecent=/a.png\r\nlast_folder=/x");
    REQUIRE(s.wheelZooms);
    REQUIRE(s.smoothEdges);
    REQUIRE(s.lastFolder == "/x");
    REQUIRE(s.recent == std::vector<std::string>{"/a.png"});

    // A value that is no good for its key leaves that key alone; the other keys are not affected.
    const Settings bad = seParse("LITEPAINT-SETTINGS 1\nwheel_zooms=banana\nsmooth_edges=1\nlast_folder=\nrecent=\nrecent=/ok.png\n");
    REQUIRE_FALSE(bad.wheelZooms);
    REQUIRE(bad.smoothEdges);
    REQUIRE(bad.lastFolder.empty());
    REQUIRE(bad.recent == std::vector<std::string>{"/ok.png"});

    // Keys are exact: case and spaces matter, so none of these count.
    const Settings strict = seParse("LITEPAINT-SETTINGS 1\nWHEEL_ZOOMS=1\nwheel_zooms = 1\n wheel_zooms=1\nwheel_zooms =1\nrecent =/a.png\n");
    REQUIRE(strict == Settings{});

    // A key given twice: the last valid value wins; a later broken one does not undo an earlier good one.
    REQUIRE(seParse("LITEPAINT-SETTINGS 1\nwheel_zooms=0\nwheel_zooms=1\n").wheelZooms);
    REQUIRE_FALSE(seParse("LITEPAINT-SETTINGS 1\nwheel_zooms=1\nwheel_zooms=0\n").wheelZooms);
    REQUIRE(seParse("LITEPAINT-SETTINGS 1\nwheel_zooms=1\nwheel_zooms=banana\n").wheelZooms);
    REQUIRE(seParse("LITEPAINT-SETTINGS 1\nlast_folder=/one\nlast_folder=/two\nlast_folder=\n").lastFolder == "/two");

    // The words true and false are read; the value is cut at the first '=' only.
    REQUIRE(seParse("LITEPAINT-SETTINGS 1\nwheel_zooms=true\nsmooth_edges=false\n").wheelZooms);
    REQUIRE(seParse("LITEPAINT-SETTINGS 1\nrecent=/a=b/c d .png \n").recent == std::vector<std::string>{"/a=b/c d .png "});
}

TEST_CASE("settings text: custom color lines", "[settingsfile][file][colors]")
{
    const Settings s = seParse("LITEPAINT-SETTINGS 1\ncustom_next=2\ncustom.0=#ff8800\ncustom.1=0f0\ncustom.15=#0000FF\n"
                               "custom.16=#FFFFFF\ncustom.-1=#FFFFFF\ncustom.x=#FFFFFF\ncustom.=#FFFFFF\ncustom.2=#GG0000\n"
                               "custom.3=#12345\ncustom.4=\ncustom.5=#FF8800 extra\ncustom.6=red\n");
    REQUIRE(s.customColors.count() == 3);
    REQUIRE(s.customColors.slot(0) == Rgba8{255, 136, 0, 255}); // lower case is fine
    REQUIRE(s.customColors.slot(1) == Rgba8{0, 255, 0, 255});   // the short form
    REQUIRE(s.customColors.slot(15) == Rgba8{0, 0, 255, 255});
    for (std::size_t i = 2; i < 15; ++i)
        REQUIRE_FALSE(s.customColors.slot(i).has_value());
    REQUIRE(s.customColors.nextSlot() == 2);

    // custom_next missing, not a number, negative or too big for a number: the first empty slot.
    REQUIRE(seParse("LITEPAINT-SETTINGS 1\ncustom.0=#111111\ncustom.1=#222222\n").customColors.nextSlot() == 2);
    REQUIRE(seParse("LITEPAINT-SETTINGS 1\ncustom_next=abc\ncustom.0=#111111\n").customColors.nextSlot() == 1);
    REQUIRE(seParse("LITEPAINT-SETTINGS 1\ncustom_next=-3\ncustom.0=#111111\n").customColors.nextSlot() == 1);
    REQUIRE(seParse("LITEPAINT-SETTINGS 1\ncustom_next=99999999999999999999999\ncustom.0=#111111\n").customColors.nextSlot() == 1);
    REQUIRE(seParse("LITEPAINT-SETTINGS 1\ncustom_next=16\ncustom.0=#111111\n").customColors.nextSlot() == 1);
    REQUIRE(seParse("LITEPAINT-SETTINGS 1\ncustom_next= 3\n").customColors.nextSlot() == 0); // a space is not a digit
    // A second line for a slot replaces the first.
    REQUIRE(seParse("LITEPAINT-SETTINGS 1\ncustom.0=#111111\ncustom.0=#222222\n").customColors.slot(0) == Rgba8{0x22, 0x22, 0x22, 255});
}

TEST_CASE("settings text: hostile lines are left out and the lists are capped", "[settingsfile][file]")
{
    std::string text = "LITEPAINT-SETTINGS 1\nrecent=/ok.png\n";
    text += "recent=" + std::string(settingsfile::kMaxValueBytes + 1, 'x') + "\n"; // too long to be a path
    text += std::string("recent=/with\0nul.png", 20) + "\n";                       // a NUL
    text += "recent=/with\rcr.png\n";                                              // a stray CR
    text += "recent=/ok2.png\n";
    text += std::string("last_folder=/a\0b", 16) + "\n";
    text += std::string(5000, 'k') + "=1\n";                // a key that is no key
    text += "custom.123456789012345=#FFFFFF\n";            // too long for a key
    const Settings s = seParse(text);
    REQUIRE(s.recent == std::vector<std::string>{"/ok.png", "/ok2.png"});
    REQUIRE(s.lastFolder.empty());
    REQUIRE(s.customColors.count() == 0);

    // Exactly as long as allowed is fine.
    const std::string longest(settingsfile::kMaxValueBytes, 'p');
    REQUIRE(seParse("LITEPAINT-SETTINGS 1\nrecent=" + longest + "\n").recent == std::vector<std::string>{longest});

    std::string many = "LITEPAINT-SETTINGS 1\n";
    for (int i = 0; i < 50; ++i)
        many += "recent=/f" + std::to_string(i) + ".png\n";
    const Settings got = seParse(many);
    REQUIRE(got.recent.size() == 10);
    REQUIRE(got.recent.front() == "/f0.png");
    REQUIRE(got.recent.back() == "/f9.png");
}

TEST_CASE("settings text: writing leaves out what a line cannot hold, and caps the list", "[settingsfile][file]")
{
    Settings s;
    s.lastFolder = "/bad\nfolder";
    s.recent = {"/a.png", "/b\nc.png", "", "/d\r.png", std::string("/e\0.png", 7), std::string(5000, 'p'), "/f.png"};
    const std::string text = settingsfile::serialize(s);
    REQUIRE(text.find("last_folder") == std::string::npos);
    const Settings back = seParse(text);
    REQUIRE(back.lastFolder.empty());
    REQUIRE(back.recent == std::vector<std::string>{"/a.png", "/f.png"});

    Settings many;
    for (int i = 0; i < 40; ++i)
        many.recent.push_back("/f" + std::to_string(i) + ".png");
    REQUIRE(seParse(settingsfile::serialize(many)).recent.size() == 10);
}

TEST_CASE("settings text: any bytes at all give settings that are within every limit and never crash", "[settingsfile][file][robust]")
{
    std::mt19937 rng(11);
    int parsed = 0;
    for (int round = 0; round < 4000; ++round)
    {
        std::string text = seRandomText(rng);
        if (round % 7 == 0) // cut anywhere: a file that ended in the middle
            text.resize(rng() % (text.size() + 1));
        const std::optional<Settings> s = settingsfile::parse(text);
        if (!s)
            continue;
        ++parsed;
        REQUIRE(s->recent.size() <= settingsfile::kMaxRecent);
        for (const std::string& p : s->recent)
        {
            REQUIRE_FALSE(p.empty());
            REQUIRE(p.size() <= settingsfile::kMaxValueBytes);
            REQUIRE(p.find_first_of(std::string_view("\r\n\0", 3)) == std::string::npos);
        }
        REQUIRE(s->lastFolder.size() <= settingsfile::kMaxValueBytes);
        REQUIRE(s->customColors.nextSlot() < CustomColors::kSlots);
        REQUIRE(s->customColors.count() <= CustomColors::kSlots);
        // What was understood writes out as text that reads back as the same settings, and the text is stable.
        const std::string again = settingsfile::serialize(*s);
        const Settings back = must(settingsfile::parse(again));
        REQUIRE(back == *s);
        REQUIRE(settingsfile::serialize(back) == again);
    }
    REQUIRE(parsed > 3000); // most of the texts had a header, so the checks above really ran
}

// ---- where it lives --------------------------------------------------------------------------------

TEST_CASE("settings file location: the config folder from the environment, next to recent.txt", "[settingsfile][file]")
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
    REQUIRE(settingsfile::configFile(envOf({{"APPDATA", "C:/Users/me/AppData/Roaming"}, {"HOME", "/h"}})) ==
            path("C:/Users/me/AppData/Roaming") / "LitePaint" / "settings.txt");
    // Linux: XDG_CONFIG_HOME, then ~/.config.
    REQUIRE(settingsfile::configFile(envOf({{"XDG_CONFIG_HOME", "/x/cfg"}, {"HOME", "/h"}})) == path("/x/cfg") / "litepaint" / "settings.txt");
    REQUIRE(settingsfile::configFile(envOf({{"HOME", "/home/me"}})) == path("/home/me") / ".config" / "litepaint" / "settings.txt");
    // A variable that is set to nothing counts as not set.
    REQUIRE(settingsfile::configFile(envOf({{"APPDATA", ""}, {"XDG_CONFIG_HOME", ""}, {"HOME", "/home/me"}})) ==
            path("/home/me") / ".config" / "litepaint" / "settings.txt");
    // Nowhere to keep it: no file, and nothing is remembered.
    REQUIRE_FALSE(settingsfile::configFile(envOf({})).has_value());
    REQUIRE_FALSE(settingsfile::configFile(envOf({{"HOME", ""}})).has_value());

    // The settings file and the old recent file are in the same folder, whatever the environment.
    const std::vector<std::map<std::string, std::string>> environments = {{{"APPDATA", "C:/a"}}, {{"XDG_CONFIG_HOME", "/x"}}, {{"HOME", "/h"}}};
    for (const auto& vars : environments)
    {
        const auto settings = must(settingsfile::configFile(envOf(vars)));
        const auto recent = must(recentfile::configFile(envOf(vars)));
        REQUIRE(settings.parent_path() == recent.parent_path());
        REQUIRE(settings.filename() == "settings.txt");
        REQUIRE(recent.filename() == "recent.txt");
    }
}

// ---- on disk ---------------------------------------------------------------------------------------

TEST_CASE("settings file on disk: saved and read back, folders made, a bad file is no settings", "[settingsfile][file]")
{
    namespace fs = std::filesystem;
    const fs::path dir = fs::temp_directory_path() / "paint_test_settings_dir";
    fs::remove_all(dir);
    const fs::path file = dir / "nested" / "litepaint" / "settings.txt";
    REQUIRE_FALSE(settingsfile::read(file).has_value()); // missing

    const Settings s = seSample();
    REQUIRE(settingsfile::write(file, s)); // makes the folders
    REQUIRE(fs::exists(file));
    REQUIRE_FALSE(fs::exists(fs::path(file.string() + ".tmp"))); // no temporary file left behind
    REQUIRE(settingsfile::read(file) == s);
    Settings t = s;
    t.wheelZooms = false;
    t.recent.clear();
    REQUIRE(settingsfile::write(file, t)); // overwrites
    REQUIRE(settingsfile::read(file) == t);

    std::ofstream(file, std::ios::binary) << "this is not a settings file\n\x01\x02\x03";
    REQUIRE_FALSE(settingsfile::read(file).has_value()); // damaged: nothing, not an error
    std::ofstream(file, std::ios::binary) << "LITEPAINT-SETTINGS 1\nwheel_zooms=1\n\x01\x02\x03 junk \xFF\xFE\nsmooth_edges=1\n";
    const Settings partly = must(settingsfile::read(file)); // damaged in the middle: the good lines count
    REQUIRE(partly.wheelZooms);
    REQUIRE(partly.smoothEdges);
    {
        std::ofstream big(file, std::ios::binary);
        big << "LITEPAINT-SETTINGS 1\nwheel_zooms=1\n";
        const std::string line(1000, 'z');
        for (std::size_t i = 0; i < 2000; ++i)
            big << "recent=/" << line << '\n'; // about 2 MB: past what settings can be
    }
    REQUIRE_FALSE(settingsfile::read(file).has_value());
    std::ofstream(file, std::ios::binary).close(); // empty
    REQUIRE_FALSE(settingsfile::read(file).has_value());

    // The folder cannot be made (a file is in the way): false, no crash.
    const fs::path blocked = dir / "blocker";
    std::ofstream(blocked, std::ios::binary) << "x";
    REQUIRE_FALSE(settingsfile::write(blocked / "sub" / "settings.txt", s));
    // The path is a folder: it cannot be read as a file.
    REQUIRE_FALSE(settingsfile::read(dir).has_value());
    fs::remove_all(dir);
}
