// Crash recovery, the files: io/recovery_meta.hpp (the meta file), io/recovery_folder.hpp (where the sets
// live, which are orphans) and io/process_id.hpp. Written and read through the fake codec. Uses
// `testCodec`, `need`, `paintPixel`, `kRedPx` and `kBluePx`. Helpers with the prefix rc are shared with
// recovery.inc, which is included after this file.
#include "io/process_id.hpp"
#include "io/recovery_folder.hpp"
#include "io/recovery_meta.hpp"

namespace
{
constexpr std::int64_t kRcNow = 1'800'000'000;
constexpr std::int64_t kRcDay = std::int64_t{24} * 3600;

// A made-up configuration folder, emptied at the start and removed at the end of the test that has it.
struct RcDir
{
    std::filesystem::path dir;
    explicit RcDir(const char* name) : dir(std::filesystem::temp_directory_path() / name)
    {
        std::filesystem::remove_all(dir);
        std::filesystem::create_directories(dir);
    }
    ~RcDir()
    {
        std::error_code ec;
        std::filesystem::remove_all(dir, ec);
    }
    RcDir(const RcDir&) = delete;
    RcDir& operator=(const RcDir&) = delete;
    std::filesystem::path folder() const { return dir / "recovery"; }
};

ArtworkSnapshot rcLayered()
{
    Artwork art(8, 6);
    paintPixel(art, 1, 1, kRedPx);
    layerops::addLayer(art);
    paintPixel(art, 2, 2, kBluePx);
    layerops::renameLayer(art, 1, "Ink");
    layerops::setLayerOpacity(art, 1, 77);
    return art.snapshot(true);
}

recoveryfile::Meta rcMeta(std::int64_t saved, const char* title = "Sunset")
{
    recoveryfile::Meta m;
    m.saved = saved;
    m.beat = saved;
    m.title = title;
    m.path = "/home/me/sunset.png";
    m.width = 8;
    m.height = 6;
    m.layers = 2;
    return m;
}

void rcWrite(const std::filesystem::path& folder, recoveryfile::Session s, const recoveryfile::Meta& meta)
{
    std::string err;
    REQUIRE(recoveryfile::writeSet(folder, s, rcLayered(), meta, testCodec(), err));
}


constexpr bool (*kRcNobody)(std::uint32_t) = [](std::uint32_t) { return false; };
constexpr bool (*kRcEveryone)(std::uint32_t) = [](std::uint32_t) { return true; };

std::size_t rcFiles(const std::filesystem::path& folder)
{
    std::size_t n = 0;
    std::error_code ec;
    for (std::filesystem::directory_iterator it(folder, ec), end; !ec && it != end; it.increment(ec))
        if (it->path().filename().string().starts_with("autosave-"))
            ++n;
    return n;
}

void rcTouch(const std::filesystem::path& p, const std::string& text = "x")
{
    std::filesystem::create_directories(p.parent_path());
    std::ofstream(p, std::ios::binary) << text;
}

bool rcSameLayers(const std::vector<Layer>& a, const std::vector<Layer>& b)
{
    if (a.size() != b.size())
        return false;
    for (std::size_t i = 0; i < a.size(); ++i)
        if (a[i].name != b[i].name || a[i].visible != b[i].visible || a[i].opacity != b[i].opacity || !(a[i].bitmap == b[i].bitmap))
            return false;
    return true;
}
} // namespace

// ---- the meta file -------------------------------------------------------------------------------

TEST_CASE("Recovery meta: a file reads back as what was written", "[recovery][meta]")
{
    recoveryfile::Meta m = rcMeta(1234, "Sun \"set\" \xC3\xA9");
    m.beat = 1300;
    m.image = "autosave-1-2.ora";
    REQUIRE(recoveryfile::parse(recoveryfile::serialize(m)) == std::optional<recoveryfile::Meta>(m));
    m.title.clear(); // a picture never saved has neither
    m.path.clear();
    REQUIRE(recoveryfile::parse(recoveryfile::serialize(m)) == std::optional<recoveryfile::Meta>(m));
}

TEST_CASE("Recovery meta: reading is forgiving, but needs the header, saved and a safe picture name", "[recovery][meta]")
{
    const std::string head = std::string(recoveryfile::kHeader) + "\n";
    REQUIRE_FALSE(recoveryfile::parse(""));
    REQUIRE_FALSE(recoveryfile::parse("LITEPAINT-RECOVERY 2\nsaved=1\nimage=a.ora\n"));
    REQUIRE_FALSE(recoveryfile::parse(head + "image=a.ora\n"));            // no saved
    REQUIRE_FALSE(recoveryfile::parse(head + "saved=5\n"));                // no picture
    for (const char* bad : {"../a.ora", "a/b.ora", "a\\b.ora", "a.png", ".hidden.ora", "a b.ora", "a..b.ora", ".ora", ""})
        REQUIRE_FALSE(recoveryfile::parse(head + "saved=5\nimage=" + bad + "\n"));
    REQUIRE_FALSE(recoveryfile::parse(head + "saved=5\nimage=" + std::string(70, 'a') + ".ora\n"));

    // CRLF, unknown keys, lines without =, nonsense numbers: skipped; beat falls back to saved.
    const auto m = recoveryfile::parse(std::string(recoveryfile::kHeader) + "\r\nsaved=50\r\nfuture=1\r\nnoequals\r\nwidth=abc\r\nlayers=-3\r\nimage=x-1.ora\r\n");
    REQUIRE(m);
    REQUIRE(need(m).saved == 50);
    REQUIRE(need(m).beat == 50);
    REQUIRE(need(m).width == 0);
    REQUIRE(need(m).layers == 0);
    REQUIRE(need(m).image == "x-1.ora");

    // A later broken line does not undo an earlier good one; a later good one wins.
    const auto d = recoveryfile::parse(head + "saved=7\nsaved=oops\nimage=a.ora\nbeat=9\nbeat=11\n");
    REQUIRE(need(d).saved == 7);
    REQUIRE(need(d).beat == 11);
}

TEST_CASE("Recovery meta: a title or path that does not fit on a line is left out", "[recovery][meta]")
{
    recoveryfile::Meta m = rcMeta(1);
    m.image = "a.ora";
    m.title = "two\nlines";
    m.path = std::string("nul\0byte", 8);
    const auto back = recoveryfile::parse(recoveryfile::serialize(m));
    REQUIRE(back);
    REQUIRE(need(back).title.empty());
    REQUIRE(need(back).path.empty());
    m.title = std::string(recoveryfile::kMaxValueBytes + 1, 'x');
    REQUIRE(need(recoveryfile::parse(recoveryfile::serialize(m))).title.empty());
}

TEST_CASE("Recovery meta: thousands of damaged texts never crash and what is understood is stable", "[recovery][meta][robust]")
{
    recoveryfile::Meta m = rcMeta(99, "Title");
    m.image = "autosave-7-8.ora";
    const std::string good = recoveryfile::serialize(m);
    std::mt19937 rng(20261220);
    auto pick = [&](std::size_t n) { return static_cast<std::size_t>(rng() % n); };
    for (int i = 0; i < 4000; ++i)
    {
        std::string t = good;
        switch (i % 4)
        {
        case 0: t.resize(pick(t.size() + 1)); break;
        case 1: for (int k = 0; k < 3; ++k) t[pick(t.size())] = static_cast<char>(rng()); break;
        case 2: t.insert(pick(t.size() + 1), 1, static_cast<char>(rng())); break;
        default: t.assign(pick(200), 'a'); for (char& c : t) c = static_cast<char>(rng()); break;
        }
        if (const auto got = recoveryfile::parse(t))
            REQUIRE(recoveryfile::parse(recoveryfile::serialize(*got)) == got);
    }
}

// ---- the folder ----------------------------------------------------------------------------------

TEST_CASE("Recovery folder: a set is written, and read back with every layer", "[recovery][folder]")
{
    const RcDir d("lp_rc_write");
    const recoveryfile::Session s{4242, 100};
    rcWrite(d.folder(), s, rcMeta(kRcNow));
    REQUIRE(recoveryfile::exists(d.folder(), s));
    const auto meta = recoveryfile::readMeta(recoveryfile::metaPath(d.folder(), s));
    REQUIRE(meta);
    REQUIRE(need(meta).image == "autosave-4242-100.ora");
    REQUIRE(need(meta).title == "Sunset");
    std::string err;
    const auto layers = ora::open(recoveryfile::imagePath(d.folder(), s).string(), testCodec(), err);
    REQUIRE(layers);
    REQUIRE(rcSameLayers(need(layers), rcLayered().layers));
    recoveryfile::removeSession(d.folder(), s);
    REQUIRE(rcFiles(d.folder()) == 0);
}

TEST_CASE("Recovery folder: a folder that cannot be made is a false, not a crash", "[recovery][folder]")
{
    const RcDir d("lp_rc_blocked");
    rcTouch(d.folder()); // a FILE where the folder should be
    std::string err;
    REQUIRE_FALSE(recoveryfile::writeSet(d.folder(), {1, 1}, rcLayered(), rcMeta(1), testCodec(), err));
    REQUIRE_FALSE(err.empty());
    REQUIRE_FALSE(recoveryfile::writeMeta(d.folder(), {1, 1}, rcMeta(1)));
    REQUIRE(recoveryfile::orphans(d.folder(), kRcNow, 1, kRcNobody).empty());
    REQUIRE(recoveryfile::orphans(d.dir / "missing", kRcNow, 1, kRcNobody).empty());
    REQUIRE_FALSE(recoveryfile::folderIn(std::nullopt));
}

TEST_CASE("Recovery orphans: sets of programs that are gone, newest first", "[recovery][folder]")
{
    const RcDir d("lp_rc_orphans");
    rcWrite(d.folder(), {11, 1}, rcMeta(kRcNow - 300, "old"));
    rcWrite(d.folder(), {12, 2}, rcMeta(kRcNow - 100, "new"));
    rcWrite(d.folder(), {13, 3}, rcMeta(kRcNow - 200, "mid"));
    const auto found = recoveryfile::orphans(d.folder(), kRcNow, 999, kRcNobody);
    REQUIRE(found.size() == 3);
    REQUIRE(found[0].meta.title == "new");
    REQUIRE(found[1].meta.title == "mid");
    REQUIRE(found[2].meta.title == "old");
    REQUIRE(found[0].imageFile == recoveryfile::imagePath(d.folder(), {12, 2}));
    REQUIRE(rcFiles(d.folder()) == 6); // finding is not removing
}

TEST_CASE("Recovery orphans: another window that is working is left alone, a stale or reused id is not", "[recovery][folder]")
{
    const RcDir d("lp_rc_live");
    rcWrite(d.folder(), {11, 1}, rcMeta(kRcNow - 5, "working"));                 // alive, beat fresh
    rcWrite(d.folder(), {12, 1}, rcMeta(kRcNow - recoveryfile::kGraceSeconds - 1, "stuck")); // alive, beat stale (id reused)
    rcWrite(d.folder(), {13, 1}, rcMeta(kRcNow - 5, "ours"));                    // alive: it is this very process, so an old run
    rcWrite(d.folder(), {14, 1}, rcMeta(kRcNow - 5, "crashed"));                 // not alive, beat fresh
    const auto found = recoveryfile::orphans(d.folder(), kRcNow, 13, [](std::uint32_t pid) { return pid != 14; });
    std::set<std::string> titles;
    for (const auto& s : found)
        titles.insert(s.meta.title);
    REQUIRE(titles == std::set<std::string>{"stuck", "ours", "crashed"});
    REQUIRE(recoveryfile::exists(d.folder(), {11, 1}));
}

TEST_CASE("Recovery orphans: sets older than a month are deleted unseen", "[recovery][folder]")
{
    const RcDir d("lp_rc_old");
    rcWrite(d.folder(), {11, 1}, rcMeta(kRcNow - 31 * kRcDay));
    rcWrite(d.folder(), {12, 1}, rcMeta(kRcNow - 29 * kRcDay));
    const auto found = recoveryfile::orphans(d.folder(), kRcNow, 1, kRcNobody);
    REQUIRE(found.size() == 1);
    REQUIRE_FALSE(recoveryfile::exists(d.folder(), {11, 1}));
    REQUIRE(rcFiles(d.folder()) == 2);
}

TEST_CASE("Recovery orphans: leftovers of a half-made set are cleaned once the owner is gone, other files are never touched", "[recovery][folder]")
{
    const RcDir d("lp_rc_junk");
    auto leftovers = [&]
    {
        rcTouch(d.folder() / "autosave-21-5.ora.tmp"); // a crash in the middle of the first write
        rcTouch(d.folder() / "autosave-21-5.txt");     // a meta file that is not one
    };
    for (const char* other : {"notes.txt", "autosave-x-1.ora", "autosave-5.ora", "autosave-3-4.png"})
        rcTouch(d.folder() / other);
    leftovers();
    REQUIRE(recoveryfile::orphans(d.folder(), kRcNow, 1, kRcEveryone).empty()); // its program works: hands off
    REQUIRE(rcFiles(d.folder()) == 5);
    REQUIRE(recoveryfile::orphans(d.folder(), kRcNow, 1, kRcNobody).empty());
    REQUIRE_FALSE(std::filesystem::exists(d.folder() / "autosave-21-5.ora.tmp"));
    REQUIRE_FALSE(std::filesystem::exists(d.folder() / "autosave-21-5.txt"));
    for (const char* other : {"notes.txt", "autosave-x-1.ora", "autosave-5.ora", "autosave-3-4.png"})
        REQUIRE(std::filesystem::exists(d.folder() / other));
}

TEST_CASE("Recovery orphans: a meta file that names another picture is not a set", "[recovery][folder]")
{
    const RcDir d("lp_rc_wrongname");
    rcWrite(d.folder(), {11, 1}, rcMeta(kRcNow));
    recoveryfile::Meta m = rcMeta(kRcNow);
    m.image = "autosave-99-9.ora";
    REQUIRE(recoveryfile::writeMeta(d.folder(), {11, 1}, m));
    REQUIRE(recoveryfile::orphans(d.folder(), kRcNow, 1, kRcNobody).empty());
    REQUIRE(rcFiles(d.folder()) == 0);
}

TEST_CASE("Process ids: this process exists, nonsense does not", "[recovery][process]")
{
    REQUIRE(procid::current() != 0);
    REQUIRE(procid::alive(procid::current()));
    REQUIRE_FALSE(procid::alive(0));
    REQUIRE_FALSE(procid::alive(0x7FFFFFF0u));
    REQUIRE_FALSE(procid::alive(0xFFFFFFFFu));
}
