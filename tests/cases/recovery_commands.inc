// Crash recovery, what the start-up question does (state/recovery_commands.hpp), and a whole crash from
// one AppState to the next. Uses the helpers of recovery_files.inc and recovery.inc.

namespace
{
JobResult rcRecover(AppState& s)
{
    JobResult got = JobResult::Failed;
    REQUIRE(recoverycmd::recover(s, [&got](JobResult r) { got = r; }));
    return got;
}
} // namespace

TEST_CASE("Recovery question: offering opens it, and nothing on offer opens nothing", "[recovery][commands]")
{
    const RcDir d("lp_rc_offer");
    AppState s;
    recoverycmd::offer(s, {});
    REQUIRE_FALSE(s.overlays().isOpen(Overlay::Recover));
    recoverycmd::offer(s, rcTwoOrphans(d));
    REQUIRE(s.overlays().isOpen(Overlay::Recover));
    REQUIRE(s.overlays().dialogOpen()); // the file shortcuts wait for the answer
    REQUIRE(s.overlays().top() == Overlay::Recover);
}

TEST_CASE("Recovery question: Escape and Not now keep every file for the next start", "[recovery][commands]")
{
    const RcDir d("lp_rc_notnow");
    AppState s;
    recoverycmd::offer(s, rcTwoOrphans(d));
    REQUIRE(s.dismissTopOverlay()); // Escape
    REQUIRE_FALSE(s.overlays().isOpen(Overlay::Recover));
    REQUIRE_FALSE(s.recovery.offering());
    REQUIRE(rcFiles(d.folder()) == 4);

    recoverycmd::offer(s, rcTwoOrphans(d));
    recoverycmd::notNow(s);
    REQUIRE_FALSE(s.overlays().isOpen(Overlay::Recover));
    REQUIRE(rcFiles(d.folder()) == 4);
}

TEST_CASE("Recovery question: Discard deletes the newest and asks about the next", "[recovery][commands]")
{
    const RcDir d("lp_rc_discard");
    AppState s;
    recoverycmd::offer(s, rcTwoOrphans(d));
    REQUIRE(s.recovery.offered.front().meta.title == "Sunset");
    recoverycmd::discard(s);
    REQUIRE_FALSE(recoveryfile::exists(d.folder(), {12, 1}));
    REQUIRE(s.overlays().isOpen(Overlay::Recover));
    REQUIRE(s.recovery.offered.front().meta.title == "Older");
    recoverycmd::discard(s);
    REQUIRE_FALSE(s.overlays().isOpen(Overlay::Recover));
    REQUIRE(rcFiles(d.folder()) == 0);
    recoverycmd::discard(s); // nothing on offer: nothing happens
}

TEST_CASE("Recovery question: Recover makes the copy the document, unsaved, under its old name", "[recovery][commands]")
{
    const RcDir d("lp_rc_recover");
    AppState s;
    s.ports.useImageCodec(&testCodec());
    recoverycmd::offer(s, rcTwoOrphans(d));
    REQUIRE(rcRecover(s) == JobResult::Ok);
    REQUIRE(s.title == "Sunset");
    REQUIRE(s.currentPath == "/home/me/sunset.png");
    REQUIRE(s.dirty()); // closing asks, Ctrl+S writes it
    REQUIRE(s.artwork.layerCount() == 2);
    REQUIRE(s.artwork.width() == 8);
    REQUIRE(rcSameLayers(s.artwork.snapshot(true).layers, rcLayered().layers));
    REQUIRE_FALSE(s.overlays().isOpen(Overlay::Recover));
    REQUIRE(s.recovery.offered.empty());
    REQUIRE(s.recovery.inherited.size() == 1);
    REQUIRE(recoveryfile::exists(d.folder(), {11, 1})); // the other one waits for the next start
    REQUIRE(recoveryfile::exists(d.folder(), {12, 1})); // and this one stays until the next copy holds it
    REQUIRE(s.recent.empty());                          // a recovery is not a file opened
    REQUIRE(s.notice.current().starts_with("Recovered Sunset"));
}

TEST_CASE("Recovery question: a picture that was never saved comes back as Untitled with no path", "[recovery][commands]")
{
    const RcDir d("lp_rc_untitled");
    recoveryfile::Meta m = rcMeta(kRcNow - 10, "");
    m.path.clear();
    rcWrite(d.folder(), {11, 1}, m);
    AppState s;
    s.ports.useImageCodec(&testCodec());
    recoverycmd::offer(s, recoveryfile::orphans(d.folder(), kRcNow, 1, kRcNobody));
    REQUIRE(rcRecover(s) == JobResult::Ok);
    REQUIRE(s.title == "Untitled");
    REQUIRE(s.currentPath.empty());
    REQUIRE_FALSE(s.hasSavePath()); // Ctrl+S asks where
    REQUIRE(s.dirty());
}

TEST_CASE("Recovery question: a copy that cannot be read leaves the question up and the document alone", "[recovery][commands]")
{
    const RcDir d("lp_rc_unreadable");
    AppState s;
    s.ports.useImageCodec(&testCodec());
    const auto sets = rcTwoOrphans(d);
    recoverycmd::offer(s, sets);
    std::ofstream(sets.front().imageFile, std::ios::binary | std::ios::trunc) << "not a zip";
    REQUIRE(rcRecover(s) == JobResult::Failed);
    REQUIRE(s.notice.current().starts_with("Could not recover"));
    REQUIRE(s.overlays().isOpen(Overlay::Recover));
    REQUIRE(s.recovery.inherited.empty());
    REQUIRE_FALSE(s.dirty());
    recoverycmd::discard(s); // the way out
    REQUIRE(s.recovery.offered.front().meta.title == "Older");
}

TEST_CASE("Recovery question: Recover waits while a file job runs, and does not overwrite work done meanwhile", "[recovery][commands][pool]")
{
    const RcDir d("lp_rc_busy");
    AppState s;
    workers::WorkerPool pool{1};
    s.ports.useImageCodec(&testCodec());
    s.background.usePool(&pool);
    recoverycmd::offer(s, rcTwoOrphans(d));

    REQUIRE(saveFileAsync(s, tempPath("lp_rc_busy.png")));
    REQUIRE_FALSE(recoverycmd::recover(s)); // "Still saving..."
    REQUIRE(rcDrain(pool));
    std::filesystem::remove(tempPath("lp_rc_busy.png"));

    JobResult got = JobResult::Ok;
    REQUIRE(recoverycmd::recover(s, [&got](JobResult r) { got = r; }));
    drawOneStroke(s); // the user draws while the copy loads
    REQUIRE(rcDrain(pool));
    REQUIRE(got == JobResult::Discarded);
    REQUIRE(s.title == "lp_rc_busy.png"); // the document the user has, not the recovered one
    REQUIRE(s.artwork.layerCount() == 1);
    REQUIRE(s.recovery.inherited.empty());
    REQUIRE(s.dirty());
    REQUIRE(s.overlays().isOpen(Overlay::Recover));
}

TEST_CASE("Recovery question: the words", "[recovery][commands]")
{
    REQUIRE(recoverycmd::ageText(-5) == "less than a minute ago");
    REQUIRE(recoverycmd::ageText(59) == "less than a minute ago");
    REQUIRE(recoverycmd::ageText(60) == "1 minute ago");
    REQUIRE(recoverycmd::ageText(120) == "2 minutes ago");
    REQUIRE(recoverycmd::ageText(3599) == "59 minutes ago");
    REQUIRE(recoverycmd::ageText(3600) == "1 hour ago");
    REQUIRE(recoverycmd::ageText(7200) == "2 hours ago");
    REQUIRE(recoverycmd::ageText(86400) == "1 day ago");
    REQUIRE(recoverycmd::ageText(std::int64_t{3} * 86400) == "3 days ago");

    const RcDir d("lp_rc_words");
    AppState s;
    REQUIRE(recoverycmd::question(s, kRcNow).empty());
    recoverycmd::offer(s, rcTwoOrphans(d));
    REQUIRE(recoverycmd::question(s, kRcNow) == "LitePaint closed before \"Sunset\" was saved. A copy from 1 minute ago can be recovered. 1 more waiting.");
    recoverycmd::discard(s);
    REQUIRE(recoverycmd::question(s, kRcNow) == "LitePaint closed before \"Older\" was saved. A copy from 8 minutes ago can be recovered.");
    s.recovery.offered.front().meta.title.clear();
    REQUIRE(recoverycmd::question(s, kRcNow).starts_with("LitePaint closed before a new picture was saved."));
}

TEST_CASE("A whole crash: the next run offers the picture, recovers it, and Save makes it a file again", "[recovery][commands][e2e]")
{
    const RcDir d("lp_rc_crash");
    const std::string original = tempPath("lp_rc_crash_original.png");
    std::filesystem::remove(original);
    std::vector<Layer> before;
    {
        RcRun a(d, 111);
        rcEdit(a.state);
        a.state.title = "lp_rc_crash_original.png";
        a.state.currentPath = original;
        a.autosave.tick(a.state, 1000);
        before = a.state.artwork.snapshot(true).layers;
        // ... and the program dies here: no finish(), no clean exit.
    }
    REQUIRE(rcFiles(d.folder()) == 2);

    RcRun b(d, 222); // the next start
    recoverycmd::offer(b.state, recoveryfile::orphans(d.folder(), 1500, 222, kRcNobody));
    REQUIRE(b.state.overlays().isOpen(Overlay::Recover));
    REQUIRE(rcRecover(b.state) == JobResult::Ok);
    REQUIRE(rcSameLayers(b.state.artwork.snapshot(true).layers, before));
    REQUIRE(b.state.currentPath == original);
    REQUIRE(b.state.dirty());

    b.autosave.tick(b.state, 1510); // its own copy now holds the picture: the old set goes
    REQUIRE(rcMetaOf(d, 222));
    REQUIRE_FALSE(rcMetaOf(d, 111));
    REQUIRE(rcFiles(d.folder()) == 2);

    REQUIRE(b.state.saveToCurrent()); // Ctrl+S: the original path, as before the crash
    REQUIRE(std::filesystem::exists(original));
    b.autosave.tick(b.state, 1525);
    b.autosave.finish(b.state);
    REQUIRE(rcFiles(d.folder()) == 0);
    std::filesystem::remove(original);
}

TEST_CASE("A crash right after recovering loses nothing: the old set stays until the new copy exists", "[recovery][commands][e2e]")
{
    const RcDir d("lp_rc_twice");
    {
        RcRun a(d, 111);
        rcEdit(a.state);
        a.autosave.tick(a.state, 1000);
    }
    {
        RcRun b(d, 222);
        recoverycmd::offer(b.state, recoveryfile::orphans(d.folder(), 1500, 222, kRcNobody));
        REQUIRE(rcRecover(b.state) == JobResult::Ok);
        // b dies before its first tick
    }
    RcRun c(d, 333);
    const auto again = recoveryfile::orphans(d.folder(), 2000, 333, kRcNobody);
    REQUIRE(again.size() == 1);
    recoverycmd::offer(c.state, again);
    REQUIRE(rcRecover(c.state) == JobResult::Ok);
    REQUIRE(c.state.artwork.layerCount() == 2);
}
