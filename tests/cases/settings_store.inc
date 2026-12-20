// What AppState keeps in the settings file and when it is written (state/settings_store.hpp): the
// parts that are remembered, the folder of the file opened or saved last, writing only on a change,
// never being fatal, and carrying the old recent.txt over. No liteui. Uses `tempPath`, `must`,
// `drawOneStroke` and `testCodec`; `seSample` and `seColors` come from settings_file.inc.

namespace
{
// A made-up configuration folder, emptied at the start and removed at the end of the test that has it.
struct SeDir
{
    std::filesystem::path dir;
    explicit SeDir(const char* name) : dir(std::filesystem::temp_directory_path() / name) { std::filesystem::remove_all(dir); }
    ~SeDir()
    {
        std::error_code ec;
        std::filesystem::remove_all(dir, ec);
    }
    SeDir(const SeDir&) = delete;
    SeDir& operator=(const SeDir&) = delete;
    std::filesystem::path settings() const { return dir / "litepaint" / "settings.txt"; }
    std::filesystem::path oldRecent() const { return dir / "litepaint" / "recent.txt"; }
};

// Puts something into every remembered part of the state.
void seFill(AppState& s)
{
    s.wheelZooms = true;
    s.smoothEdges = true;
    s.noteRecent("/home/me/pics/one.png");
    s.noteRecent("/home/me/other/two.png");
    s.customColors.add(Rgba8{255, 136, 0, 255});
    s.customColors.add(Rgba8{1, 2, 3, 255});
}
} // namespace

// ---- which parts are kept --------------------------------------------------------------------------

TEST_CASE("settings: what is captured from the state is what is put back into another one", "[settingsfile][app]")
{
    AppState a;
    seFill(a);
    const settingsfile::Settings got = captureSettings(a);
    REQUIRE(got.wheelZooms);
    REQUIRE(got.smoothEdges);
    REQUIRE(got.lastFolder == "/home/me/other");
    REQUIRE(got.recent == std::vector<std::string>{"/home/me/other/two.png", "/home/me/pics/one.png"});
    REQUIRE(got.customColors == a.customColors);

    AppState b; // through the text, like a real restart
    applySettings(b, must(settingsfile::parse(settingsfile::serialize(got))));
    REQUIRE(b.wheelZooms);
    REQUIRE(b.smoothEdges);
    REQUIRE(b.lastFolder == "/home/me/other");
    REQUIRE(b.recent.paths() == a.recent.paths());
    REQUIRE(b.customColors == a.customColors);
    REQUIRE(b.customColors.add(Rgba8{9, 9, 9, 255}) == 2); // the ring carries on where it was

    // The defaults are the defaults, and applying them takes everything else away.
    REQUIRE(captureSettings(AppState{}) == settingsfile::Settings{});
    applySettings(a, settingsfile::Settings{});
    REQUIRE_FALSE(a.wheelZooms);
    REQUIRE_FALSE(a.smoothEdges);
    REQUIRE(a.lastFolder.empty());
    REQUIRE(a.recent.empty());
    REQUIRE(a.customColors.count() == 0);
}

TEST_CASE("settings: putting settings into the state does not look like the user changing the recent files", "[settingsfile][app]")
{
    AppState s;
    int calls = 0;
    s.recent.onChange = [&](const std::vector<std::string>&) { ++calls; };
    applySettings(s, seSample());
    REQUIRE(calls == 0);
    REQUIRE(s.recent.size() == 3);
    s.noteRecent("/new.png");
    REQUIRE(calls == 1);
}

TEST_CASE("AppState: the folder of the file opened or saved last is remembered", "[settingsfile][app]")
{
    AppState s;
    s.ports.useImageCodec(&testCodec());
    REQUIRE(s.lastFolder.empty());
    const std::string a = tempPath("paint_test_lastfolder_a.png");
    drawOneStroke(s);
    REQUIRE(s.saveFile(a));
    REQUIRE(s.lastFolder == folderOf(a));
    REQUIRE_FALSE(s.lastFolder.empty());

    s.noteRecent("/x/y/z.png");
    REQUIRE(s.lastFolder == "/x/y");
    s.noteRecent("C:\\pics\\q.png");
    REQUIRE(s.lastFolder == "C:\\pics");
    s.noteRecent("bare.png"); // no folder in it: the last one stays
    REQUIRE(s.lastFolder == "C:\\pics");
    s.noteRecent("");
    REQUIRE(s.lastFolder == "C:\\pics");

    REQUIRE(s.openFile(a)); // opening counts as much as saving
    REQUIRE(s.lastFolder == folderOf(a));
    std::filesystem::remove(a);
}

TEST_CASE("AppState: a failed open or save, and a recent file that is gone, leave the last folder alone", "[settingsfile][app]")
{
    AppState s;
    s.ports.useImageCodec(&testCodec());
    REQUIRE_FALSE(s.openFile(tempPath("paint_test_lastfolder_missing.png")));
    REQUIRE(s.lastFolder.empty());
    drawOneStroke(s);
    REQUIRE_FALSE(s.saveFile((std::filesystem::temp_directory_path() / "paint_no_such_dir_xyz" / "a.png").string()));
    REQUIRE(s.lastFolder.empty());

    // A recent file that is gone is taken off the list, but its folder stays the last one.
    AppState r;
    r.ports.useImageCodec(&testCodec());
    r.noteRecent("/kept/here.png");
    openRecentGuarded(r, "/kept/here.png");
    REQUIRE(r.recent.empty());
    REQUIRE(r.lastFolder == "/kept");
}

// ---- when it is written ----------------------------------------------------------------------------

TEST_CASE("SettingsStore: nothing is written until something changes, then once per change", "[settingsfile][app][file]")
{
    const SeDir d("paint_test_settings_store1");
    AppState s;
    SettingsStore store(d.settings());
    store.load(s); // no file yet: the defaults
    REQUIRE_FALSE(s.wheelZooms);
    REQUIRE_FALSE(store.saveIfChanged(s)); // nothing differs from the defaults just read
    REQUIRE_FALSE(std::filesystem::exists(d.settings()));

    s.wheelZooms = true; // a toggle in a menu: a plain field, no hook
    REQUIRE(store.saveIfChanged(s));
    REQUIRE(std::filesystem::exists(d.settings()));
    REQUIRE(must(settingsfile::read(d.settings())).wheelZooms);
    REQUIRE_FALSE(store.saveIfChanged(s)); // the same again: not written again
    std::filesystem::remove(d.settings());
    REQUIRE_FALSE(store.saveIfChanged(s)); // it only writes on a change, even if the file went away

    s.wheelZooms = false; // toggled and toggled back between two checks: no change to write
    s.wheelZooms = true;
    REQUIRE_FALSE(store.saveIfChanged(s));

    s.smoothEdges = true;
    REQUIRE(store.saveIfChanged(s));
    s.noteRecent("/a/b.png");
    REQUIRE(store.saveIfChanged(s));
    s.customColors.add(Rgba8{5, 6, 7, 255});
    REQUIRE(store.saveIfChanged(s));
    s.recent.remove("/a/b.png");
    REQUIRE(store.saveIfChanged(s));

    const settingsfile::Settings onDisk = must(settingsfile::read(d.settings()));
    REQUIRE(onDisk == captureSettings(s));
}

TEST_CASE("SettingsStore: a new run starts from what the last one left", "[settingsfile][app][file]")
{
    const SeDir d("paint_test_settings_store2");
    {
        AppState first;
        SettingsStore store(d.settings());
        store.load(first);
        seFill(first);
        REQUIRE(store.saveIfChanged(first));
    }
    AppState second;
    SettingsStore store(d.settings());
    store.load(second);
    REQUIRE(second.wheelZooms);
    REQUIRE(second.smoothEdges);
    REQUIRE(second.lastFolder == "/home/me/other");
    REQUIRE(second.recent.paths() == std::vector<std::string>{"/home/me/other/two.png", "/home/me/pics/one.png"});
    REQUIRE(second.customColors.count() == 2);
    REQUIRE(second.customColors.slot(1) == Rgba8{1, 2, 3, 255});
    REQUIRE_FALSE(store.saveIfChanged(second)); // what was just read is not written back
}

TEST_CASE("SettingsStore: with no file at all nothing is read or written, and nothing is fatal", "[settingsfile][app][file]")
{
    AppState s;
    SettingsStore none; // no configuration folder
    none.load(s);
    s.wheelZooms = true;
    REQUIRE_FALSE(none.saveIfChanged(s));
    SettingsStore noFile{std::nullopt, std::nullopt};
    noFile.load(s);
    REQUIRE(s.wheelZooms); // load left the state as it was
    REQUIRE_FALSE(noFile.saveIfChanged(s));
}

TEST_CASE("SettingsStore: a bad or unwritable file is never fatal", "[settingsfile][app][file][robust]")
{
    namespace fs = std::filesystem;
    const SeDir d("paint_test_settings_store3");
    fs::create_directories(d.settings().parent_path());

    // Damaged: the defaults, and the program carries on and can write a good file later.
    std::ofstream(d.settings(), std::ios::binary) << "garbage \x01\x02 that is no settings file";
    AppState s;
    SettingsStore store(d.settings());
    store.load(s);
    REQUIRE(captureSettings(s) == settingsfile::Settings{});
    REQUIRE_FALSE(store.saveIfChanged(s)); // nothing changed yet
    s.smoothEdges = true;
    REQUIRE(store.saveIfChanged(s));
    REQUIRE(must(settingsfile::read(d.settings())).smoothEdges);

    // A folder where the file should be, and a file where the folder should be: nothing is thrown.
    const fs::path asFolder = d.dir / "asfolder";
    fs::create_directories(asFolder / "settings.txt");
    AppState t;
    SettingsStore odd(asFolder / "settings.txt");
    odd.load(t);
    REQUIRE(captureSettings(t) == settingsfile::Settings{});
    t.wheelZooms = true;
    REQUIRE_FALSE(odd.saveIfChanged(t)); // could not be written: said by the result, not by an exception

    std::ofstream(d.dir / "blocker", std::ios::binary) << "x";
    AppState u;
    SettingsStore blocked(d.dir / "blocker" / "sub" / "settings.txt");
    blocked.load(u);
    u.wheelZooms = true;
    REQUIRE_FALSE(blocked.saveIfChanged(u));
    fs::remove(d.dir / "blocker"); // the problem goes away...
    REQUIRE_FALSE(blocked.saveIfChanged(u)); // ...but nothing is tried again every second while nothing changes
    REQUIRE_FALSE(fs::exists(d.dir / "blocker"));
    u.smoothEdges = true;
    REQUIRE(blocked.saveIfChanged(u)); // a change: tried again, and it works now
    REQUIRE(must(settingsfile::read(d.dir / "blocker" / "sub" / "settings.txt")).smoothEdges);
    REQUIRE(u.wheelZooms); // the state is untouched by all of it
}

// ---- the old recent.txt ----------------------------------------------------------------------------

TEST_CASE("SettingsStore: the old recent list is carried over once, into the settings file", "[settingsfile][recent][file]")
{
    namespace fs = std::filesystem;
    const SeDir d("paint_test_settings_store4");
    const std::vector<std::string> old = {"/old/one.png", "/old/two.png", "/old/three.png"};
    REQUIRE(recentfile::save(d.oldRecent(), old));

    {
        AppState s;
        SettingsStore store(d.settings(), d.oldRecent());
        store.load(s);
        REQUIRE(s.recent.paths() == old);
        REQUIRE(s.lastFolder.empty()); // the old file knew no folder
        REQUIRE(store.saveIfChanged(s)); // written at once, with nothing else changed
        REQUIRE(must(settingsfile::read(d.settings())).recent == old);
        REQUIRE_FALSE(store.saveIfChanged(s));
    }

    // Afterwards the old file is not asked again: the settings file is the list.
    REQUIRE(recentfile::save(d.oldRecent(), {"/stale/list.png"}));
    {
        AppState s;
        SettingsStore store(d.settings(), d.oldRecent());
        store.load(s);
        REQUIRE(s.recent.paths() == old);
        s.noteRecent("/new/four.png");
        REQUIRE(store.saveIfChanged(s));
    }
    {
        AppState s;
        SettingsStore store(d.settings(), d.oldRecent());
        store.load(s);
        REQUIRE(s.recent.paths().front() == "/new/four.png");
        REQUIRE(s.recent.size() == 4);
    }
    REQUIRE(fs::exists(d.oldRecent())); // never deleted: an older version still finds its list
}

TEST_CASE("SettingsStore: the old list is used when the settings file is damaged, and ignored when it is fine", "[settingsfile][recent][file]")
{
    const SeDir d("paint_test_settings_store5");
    std::filesystem::create_directories(d.settings().parent_path());
    REQUIRE(recentfile::save(d.oldRecent(), {"/old/a.png"}));

    std::ofstream(d.settings(), std::ios::binary) << "not settings";
    {
        AppState s;
        SettingsStore store(d.settings(), d.oldRecent());
        store.load(s);
        REQUIRE(s.recent.paths() == std::vector<std::string>{"/old/a.png"}); // better than an empty list
        REQUIRE(store.saveIfChanged(s)); // and the damaged file is replaced
    }
    // A good settings file with an empty list is a real answer: the old list does not come back.
    settingsfile::Settings empty;
    empty.wheelZooms = true;
    REQUIRE(settingsfile::write(d.settings(), empty));
    AppState s;
    SettingsStore store(d.settings(), d.oldRecent());
    store.load(s);
    REQUIRE(s.recent.empty());
    REQUIRE(s.wheelZooms);

    // No old file, or an unreadable one: just the defaults.
    AppState t;
    SettingsStore nothing(d.dir / "x" / "settings.txt", d.dir / "x" / "recent.txt");
    nothing.load(t);
    REQUIRE(captureSettings(t) == settingsfile::Settings{});
    REQUIRE_FALSE(nothing.saveIfChanged(t));
}
