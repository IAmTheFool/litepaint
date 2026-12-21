// Crash recovery, the state: AutoSave (state/autosave.hpp) and the start-up question's answers
// (state/recovery_commands.hpp). Uses the rc helpers of recovery_files.inc, `testCodec`, `paintPixel`,
// `kRedPx`, `kBluePx`, `drawOneStroke` and `tempPath`. Times are made-up seconds: `tick(state, t)`.
#include "state/autosave.hpp"
#include "state/recovery_commands.hpp"

namespace
{
// A 16 x 12 picture of two layers with something on each, unsaved.
void rcEdit(AppState& s)
{
    s.ports.useImageCodec(&testCodec());
    s.newDocument(16, 12);
    paintPixel(s.artwork, 3, 3, kRedPx);
    layerops::addLayer(s.artwork);
    paintPixel(s.artwork, 4, 4, kBluePx);
    layerops::renameLayer(s.artwork, 1, "Ink");
    layerops::setLayerOpacity(s.artwork, 1, 90);
}

// One run of the program: a state and its autosave, for pid `pid`.
struct RcRun
{
    AppState state;
    AutoSave autosave;
    RcRun(const RcDir& d, std::uint32_t pid) : autosave(d.dir, pid, 1000) { state.ports.useImageCodec(&testCodec()); }
};

std::optional<recoveryfile::Meta> rcMetaOf(const RcDir& d, std::uint32_t pid) { return recoveryfile::readMeta(recoveryfile::metaPath(d.folder(), {pid, 1000})); }

std::vector<Layer> rcImageOf(const RcDir& d, std::uint32_t pid)
{
    std::string err;
    return need(ora::open(recoveryfile::imagePath(d.folder(), {pid, 1000}).string(), testCodec(), err));
}

bool rcDrain(workers::WorkerPool& pool)
{
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    while (pool.outstanding() > 0)
    {
        pool.drainCompletions();
        if (std::chrono::steady_clock::now() > deadline)
            return false;
        std::this_thread::sleep_for(std::chrono::microseconds(200));
    }
    return true;
}

struct RcSlowCodec final : ImageCodec
{
    std::optional<RasterImage> decode(std::span<const std::uint8_t> b, std::string& e) const override { return testCodec().decode(b, e); }
    bool encode(const RasterImage& i, ImageFormat f, int q, std::vector<std::uint8_t>& o, std::string& e) const override
    {
        std::this_thread::sleep_for(std::chrono::milliseconds(40));
        return testCodec().encode(i, f, q, o, e);
    }
};

// Two orphaned sets on disk, from runs 11 and 12 (12 is newer); returns them as the start-up scan would.
std::vector<recoveryfile::Set> rcTwoOrphans(const RcDir& d, const std::string& path = "/home/me/sunset.png")
{
    recoveryfile::Meta a = rcMeta(kRcNow - 500, "Older");
    recoveryfile::Meta b = rcMeta(kRcNow - 100, "Sunset");
    b.path = path;
    rcWrite(d.folder(), {11, 1}, a);
    rcWrite(d.folder(), {12, 1}, b);
    return recoveryfile::orphans(d.folder(), kRcNow, 999, kRcNobody);
}
} // namespace

// ---- AutoSave ------------------------------------------------------------------------------------

TEST_CASE("Autosave: switched off, it writes nothing and nothing breaks", "[recovery][autosave]")
{
    AutoSave off;
    AppState s;
    rcEdit(s);
    REQUIRE_FALSE(off.enabled());
    off.tick(s, 1000);
    off.finish(s);
    REQUIRE_FALSE(off.hasCopy());
    AutoSave nowhere(std::nullopt, 1, 1);
    nowhere.tick(s, 1000);
    REQUIRE_FALSE(nowhere.enabled());
}

TEST_CASE("Autosave: a clean picture has no copy; an unsaved one is copied at the next tick, with every layer", "[recovery][autosave]")
{
    const RcDir d("lp_rc_first");
    RcRun r(d, 5);
    REQUIRE_FALSE(r.state.dirty());
    r.autosave.tick(r.state, 1000);
    REQUIRE_FALSE(r.autosave.hasCopy());
    REQUIRE(rcFiles(d.folder()) == 0);

    rcEdit(r.state);
    r.state.title = "Sunset";
    r.state.currentPath = "/home/me/sunset.png";
    r.autosave.tick(r.state, 1002);
    REQUIRE(r.autosave.hasCopy());
    const auto m = rcMetaOf(d, 5);
    REQUIRE(m);
    REQUIRE(need(m).saved == 1002);
    REQUIRE(need(m).title == "Sunset");
    REQUIRE(need(m).path == "/home/me/sunset.png");
    REQUIRE(need(m).width == 16);
    REQUIRE(need(m).layers == 2);
    REQUIRE(rcSameLayers(rcImageOf(d, 5), r.state.artwork.snapshot(true).layers));
}

TEST_CASE("Autosave: saving or discarding removes the copy at the next tick", "[recovery][autosave]")
{
    const RcDir d("lp_rc_clean");
    RcRun r(d, 5);
    rcEdit(r.state);
    r.autosave.tick(r.state, 1000);
    REQUIRE(rcFiles(d.folder()) == 2);
    r.state.markSaved(); // what a Save does
    r.autosave.tick(r.state, 1015);
    REQUIRE(rcFiles(d.folder()) == 0);
    REQUIRE_FALSE(r.autosave.hasCopy());
    rcEdit(r.state); // unsaved again: a new copy follows
    r.autosave.tick(r.state, 1030);
    REQUIRE(rcFiles(d.folder()) == 2);
    r.state.newDocument(8, 8); // a discarded picture is a clean one
    r.autosave.tick(r.state, 1045);
    REQUIRE(rcFiles(d.folder()) == 0);
}

TEST_CASE("Autosave: between writes a tick only beats; a change waits for the interval", "[recovery][autosave]")
{
    const RcDir d("lp_rc_timing");
    RcRun r(d, 5);
    rcEdit(r.state);
    r.autosave.tick(r.state, 1000);
    r.autosave.tick(r.state, 1015); // nothing changed
    REQUIRE(need(rcMetaOf(d, 5)).saved == 1000);
    REQUIRE(need(rcMetaOf(d, 5)).beat == 1015);

    paintPixel(r.state.artwork, 9, 9, kRedPx);
    r.autosave.tick(r.state, 1030); // changed, but the last write was 30 s ago
    REQUIRE(need(rcMetaOf(d, 5)).saved == 1000);
    REQUIRE(need(rcMetaOf(d, 5)).beat == 1030);
    REQUIRE_FALSE(rcSameLayers(rcImageOf(d, 5), r.state.artwork.snapshot(true).layers));

    r.autosave.tick(r.state, 1000 + AutoSave::kIntervalSeconds);
    REQUIRE(need(rcMetaOf(d, 5)).saved == 1060);
    REQUIRE(rcSameLayers(rcImageOf(d, 5), r.state.artwork.snapshot(true).layers));

    r.state.title = "Renamed"; // the copy also shows the name and path
    r.autosave.tick(r.state, 1120);
    REQUIRE(need(rcMetaOf(d, 5)).title == "Renamed");
}

TEST_CASE("Autosave: a failing write is told once and not retried at once", "[recovery][autosave]")
{
    const RcDir d("lp_rc_fail");
    rcTouch(d.folder()); // a file where the folder should be
    RcRun r(d, 5);
    rcEdit(r.state);
    r.autosave.tick(r.state, 1000);
    REQUIRE_FALSE(r.autosave.hasCopy());
    REQUIRE(r.state.notice.current().starts_with("Autosave could not write"));
    r.state.notice.set("marker");
    r.autosave.tick(r.state, 1015); // not due: no attempt
    r.autosave.tick(r.state, 1060); // due, fails again, not announced again
    REQUIRE(r.state.notice.current() == "marker");
    REQUIRE(r.state.dirty()); // the document is none the worse

    std::filesystem::remove(d.folder());
    r.autosave.tick(r.state, 1120);
    REQUIRE(r.autosave.hasCopy());
}

TEST_CASE("Autosave: a picture over the limit gets no copy, and says so once", "[recovery][autosave]")
{
    const RcDir d("lp_rc_big");
    RcRun r(d, 5);
    rcEdit(r.state);
    r.autosave.setMaxPixelBytes(16 * 12 * 4 * 2 - 1);
    r.autosave.tick(r.state, 1000);
    REQUIRE_FALSE(r.autosave.hasCopy());
    REQUIRE(r.state.notice.current().starts_with("Autosave is off"));
    r.state.notice.set("marker");
    r.autosave.tick(r.state, 1015);
    REQUIRE(r.state.notice.current() == "marker");
    r.autosave.setMaxPixelBytes(std::size_t{16} * 12 * 4 * 2); // exactly the size: allowed
    r.autosave.tick(r.state, 1030);
    REQUIRE(r.autosave.hasCopy());
}

TEST_CASE("Autosave: a copy somebody deleted is written again", "[recovery][autosave]")
{
    const RcDir d("lp_rc_heal");
    RcRun r(d, 5);
    rcEdit(r.state);
    r.autosave.tick(r.state, 1000);
    std::filesystem::remove_all(d.folder());
    r.autosave.tick(r.state, 1015);
    REQUIRE(rcFiles(d.folder()) == 2);
}

TEST_CASE("Autosave: the normal exit removes this run's copy and only that", "[recovery][autosave]")
{
    const RcDir d("lp_rc_finish");
    RcRun r(d, 5);
    rcEdit(r.state);
    r.autosave.tick(r.state, 1000);
    rcWrite(d.folder(), {77, 1}, rcMeta(kRcNow)); // another run's set stays
    r.autosave.finish(r.state);
    REQUIRE_FALSE(rcMetaOf(d, 5));
    REQUIRE(recoveryfile::exists(d.folder(), {77, 1}));
}

TEST_CASE("Autosave: a recovered set goes only once this run's own copy holds the picture", "[recovery][autosave]")
{
    const RcDir d("lp_rc_inherit");
    RcRun r(d, 5);
    rcEdit(r.state);
    r.state.recovery.inherited = rcTwoOrphans(d);

    r.autosave.setMaxPixelBytes(1); // no copy can be made yet
    r.autosave.tick(r.state, 1000);
    REQUIRE(r.state.recovery.inherited.size() == 2);
    REQUIRE(recoveryfile::exists(d.folder(), {11, 1}));
    REQUIRE(recoveryfile::exists(d.folder(), {12, 1}));

    r.autosave.setMaxPixelBytes(AutoSave::kMaxPixelBytes);
    r.autosave.tick(r.state, 1015);
    REQUIRE(r.state.recovery.inherited.empty());
    REQUIRE_FALSE(recoveryfile::exists(d.folder(), {11, 1}));
    REQUIRE_FALSE(recoveryfile::exists(d.folder(), {12, 1}));
    REQUIRE(rcMetaOf(d, 5));
}

TEST_CASE("Autosave: with a pool the write runs on a worker and finishes on the UI thread", "[recovery][autosave][pool]")
{
    const RcDir d("lp_rc_pool");
    RcRun r(d, 5);
    workers::WorkerPool pool{1};
    r.autosave.usePool(&pool);
    rcEdit(r.state);
    r.autosave.tick(r.state, 1000);
    REQUIRE_FALSE(r.autosave.hasCopy()); // the completion has not run
    REQUIRE(rcDrain(pool));
    REQUIRE(r.autosave.hasCopy());
    REQUIRE(rcSameLayers(rcImageOf(d, 5), r.state.artwork.snapshot(true).layers));
}

TEST_CASE("Autosave: a write still running at exit cannot bring the removed copy back", "[recovery][autosave][pool]")
{
    const RcDir d("lp_rc_race");
    RcSlowCodec slow;
    RcRun r(d, 5);
    workers::WorkerPool pool{1};
    r.autosave.usePool(&pool);
    rcEdit(r.state);
    r.state.ports.useImageCodec(&slow); // after rcEdit, which installs the plain one
    r.autosave.tick(r.state, 1000);     // the worker is busy for a while
    r.autosave.finish(r.state);         // must wait for it, then remove
    REQUIRE(rcFiles(d.folder()) == 0);
    rcDrain(pool);
    REQUIRE(rcFiles(d.folder()) == 0);
}

TEST_CASE("Autosave: a copy being written never makes the user's Save wait or fail", "[recovery][autosave][pool]")
{
    const RcDir d("lp_rc_vs_save");
    RcSlowCodec slow;
    RcRun r(d, 5);
    workers::WorkerPool pool{1};
    r.autosave.usePool(&pool);
    r.state.background.usePool(&pool);
    r.state.ports.useImageCodec(&slow);
    r.state.newDocument(16, 12);
    drawOneStroke(r.state); // one layer: a flat save of it leaves the document clean
    const std::string path = tempPath("lp_rc_vs_save.png");
    r.autosave.tick(r.state, 1000);
    REQUIRE(saveFileAsync(r.state, path)); // not "Still saving..."
    REQUIRE(rcDrain(pool));
    REQUIRE_FALSE(r.state.dirty());
    r.autosave.tick(r.state, 1015);
    REQUIRE(rcFiles(d.folder()) == 0); // saved: the copy is not needed
    std::filesystem::remove(path);
}
