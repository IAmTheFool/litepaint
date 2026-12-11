// state/file_jobs.hpp: Save and Open with the slow part on a worker.
//
// Two ways to run them. With no pool installed a job runs to the end inside the
// call: the results can be compared with the plain saveFile / openFile. With a
// real pool the completion waits until the test drains it, which makes every race
// below deterministic: "the user does X while the job runs" is "the test does X
// between the call and the drain".

namespace
{
// A document with `n` one-point strokes: enough to tell documents apart.
void drawStrokes(AppState& s, int n)
{
    for (int i = 0; i < n; ++i)
    {
        drawOneStroke(s);
    }
}

std::string readAll(const std::string& path)
{
    std::ifstream in(path, std::ios::binary);
    std::stringstream text;
    text << in.rdbuf();
    return text.str();
}

// The UI thread's loop for the state: run completions until no job is left.
bool pumpUntilIdle(AppState& s, std::chrono::milliseconds limit = std::chrono::seconds(10))
{
    const auto deadline = std::chrono::steady_clock::now() + limit;
    while (s.background.busy())
    {
        s.background.pump();
        if (std::chrono::steady_clock::now() > deadline)
            return false;
        std::this_thread::sleep_for(std::chrono::microseconds(100));
    }
    return true;
}

// A state with a real one-thread pool. Members are destroyed in reverse order, so
// the pool (declared second) is joined first, while the state it reports to is
// still alive: the same order the App uses.
struct PooledState
{
    AppState state;
    workers::WorkerPool pool{1};
    PooledState()
    {
        state.ports.useImageCodec(&testCodec());
        state.background.usePool(&pool);
    }
};
} // namespace

// ---- without a pool: the same results as the plain operations ----

TEST_CASE("Async save with no pool writes the same bytes as the plain save", "[file_jobs]")
{
    const auto plain = tempLitepaint("paint_jobs_plain.png");
    const auto async = tempLitepaint("paint_jobs_async.png");
    AppState a;
    a.ports.useImageCodec(&testCodec());
    a.artwork.reset(300, 200);
    drawStrokes(a, 7);
    REQUIRE(a.saveFile(plain));

    AppState b;
    b.ports.useImageCodec(&testCodec());
    b.artwork.reset(300, 200);
    drawStrokes(b, 7);
    JobResult got = JobResult::Failed;
    REQUIRE(saveFileAsync(b, async, [&got](JobResult r) { got = r; }));

    REQUIRE(got == JobResult::Ok);
    REQUIRE(readAll(plain) == readAll(async));
    REQUIRE(b.title == "paint_jobs_async.png");
    REQUIRE(b.currentPath == async);
    REQUIRE_FALSE(b.dirty());
    REQUIRE(b.notice.current() == "Saved paint_jobs_async.png");
    REQUIRE_FALSE(b.background.busy());
    std::filesystem::remove(plain);
    std::filesystem::remove(async);
}

TEST_CASE("Async save that fails says so and leaves the document dirty", "[file_jobs]")
{
    AppState s;
    s.ports.useImageCodec(&testCodec());
    drawStrokes(s, 2);
    JobResult got = JobResult::Ok;
    REQUIRE(saveFileAsync(s, "/definitely/not/here/x.png", [&got](JobResult r) { got = r; }));
    REQUIRE(got == JobResult::Failed);
    REQUIRE(s.dirty());
    REQUIRE(s.title == "Untitled");
    REQUIRE(s.currentPath.empty());
    REQUIRE(s.notice.current() == "Could not save x.png: The file cannot be written");
    REQUIRE_FALSE(s.background.busy()); // a failure does not leave it stuck busy
}

TEST_CASE("Async open with no pool loads like the plain open", "[file_jobs]")
{
    const auto path = tempLitepaint("paint_jobs_open.png");
    AppState w;
    w.ports.useImageCodec(&testCodec());
    w.artwork.reset(640, 480);
    drawStrokes(w, 3);
    REQUIRE(w.saveFile(path));

    AppState s;

    s.ports.useImageCodec(&testCodec());
    JobResult got = JobResult::Failed;
    REQUIRE(openFileAsync(s, path, [&got](JobResult r) { got = r; }));
    REQUIRE(got == JobResult::Ok);
    REQUIRE(dotCount(s.artwork.bitmap()) == 3);
    REQUIRE(s.artwork.width() == 640);
    REQUIRE(s.title == "paint_jobs_open.png");
    REQUIRE(s.currentPath == path);
    REQUIRE_FALSE(s.dirty());
    REQUIRE(s.notice.current() == "Opened paint_jobs_open.png");
    std::filesystem::remove(path);
}

TEST_CASE("Async open of a missing or invalid file fails and changes nothing", "[file_jobs]")
{
    AppState s;
    s.ports.useImageCodec(&testCodec());
    drawStrokes(s, 2);
    JobResult got = JobResult::Ok;
    REQUIRE(openFileAsync(s, "/definitely/not/here/x.png", [&got](JobResult r) { got = r; }));
    REQUIRE(got == JobResult::Failed);
    REQUIRE(dotCount(s.artwork.bitmap()) == 2);
    REQUIRE(s.notice.current() == "Could not open x.png: The file cannot be read");

    const auto bad = tempLitepaint("paint_jobs_bad.png");
    {
        std::ofstream(bad) << "LITEPAINT3\n10 10\n1\n"; // cut off: the count promises a stroke
    }
    REQUIRE(openFileAsync(s, bad, [&got](JobResult r) { got = r; }));
    REQUIRE(got == JobResult::Failed);
    REQUIRE(dotCount(s.artwork.bitmap()) == 2);
    std::filesystem::remove(bad);
}

TEST_CASE("Async dropped files: the first that loads wins, like the plain version", "[file_jobs]")
{
    const auto path = tempLitepaint("paint_jobs_drop.png");
    AppState w;
    w.ports.useImageCodec(&testCodec());
    drawStrokes(w, 4);
    REQUIRE(w.saveFile(path));

    AppState s;

    s.ports.useImageCodec(&testCodec());
    openDroppedAsync(s, {});
    REQUIRE(s.notice.current() == "Drop a picture file, not text");
    openDroppedAsync(s, {"/nope/a.png", "/nope/b.png"});
    REQUIRE(s.notice.current() == "None of the 2 dropped files could be opened");
    openDroppedAsync(s, {"/nope/a.png", path, "/nope/c.png"});
    REQUIRE(dotCount(s.artwork.bitmap()) == 4);
    REQUIRE(s.title == "paint_jobs_drop.png");
    std::filesystem::remove(path);
}

// ---- with a real pool: the races ----

TEST_CASE("Save on a worker: the job is busy until its completion is drained", "[file_jobs][workers]")
{
    const auto path = tempLitepaint("paint_jobs_busy.png");
    PooledState p;
    drawStrokes(p.state, 3);

    bool done = false;
    REQUIRE(saveFileAsync(p.state, path, [&done](JobResult) { done = true; }));
    REQUIRE(p.state.background.busy());
    REQUIRE(p.state.background.job() == BackgroundState::Job::Saving);
    REQUIRE(p.state.notice.current() == "Saving paint_jobs_busy.png...");
    REQUIRE(p.state.title == "Untitled"); // nothing about the document changes until the completion
    REQUIRE(p.state.dirty());
    REQUIRE_FALSE(done);

    REQUIRE(pumpUntilIdle(p.state));
    REQUIRE(done);
    REQUIRE(p.state.title == "paint_jobs_busy.png");
    REQUIRE_FALSE(p.state.dirty());
    std::filesystem::remove(path);
}

TEST_CASE("A second job while one runs is refused and does not call onDone", "[file_jobs][workers]")
{
    const auto path = tempLitepaint("paint_jobs_twice.png");
    PooledState p;
    drawStrokes(p.state, 1);
    REQUIRE(saveFileAsync(p.state, path));

    bool called = false;
    REQUIRE_FALSE(saveFileAsync(p.state, path, [&called](JobResult) { called = true; }));
    REQUIRE(p.state.notice.current() == "Still saving...");
    REQUIRE_FALSE(openFileAsync(p.state, path, [&called](JobResult) { called = true; }));
    REQUIRE_FALSE(saveToCurrentAsync(p.state, [&called](JobResult) { called = true; })); // no path yet: nothing to do either way
    REQUIRE(pumpUntilIdle(p.state));
    REQUIRE_FALSE(called);

    REQUIRE(saveToCurrentAsync(p.state)); // idle again, and the path is known now
    REQUIRE(pumpUntilIdle(p.state));
    std::filesystem::remove(path);
}

TEST_CASE("Drawing while a save runs: the save is the snapshot, the new strokes stay unsaved", "[file_jobs][workers]")
{
    const auto path = tempLitepaint("paint_jobs_edit.png");
    PooledState p;
    drawStrokes(p.state, 2);
    REQUIRE(saveFileAsync(p.state, path));
    drawStrokes(p.state, 3); // the user keeps drawing while the file is written
    REQUIRE(pumpUntilIdle(p.state));

    REQUIRE(p.state.dirty()); // the 3 new strokes are not in the file
    REQUIRE(p.state.title == "paint_jobs_edit.png");
    AppState check;
    check.ports.useImageCodec(&testCodec());
    REQUIRE(check.openFile(path));
    REQUIRE(dotCount(check.artwork.bitmap()) == 2); // exactly what was there when Save was pressed
    std::filesystem::remove(path);
}

TEST_CASE("A save that ends after New does not rename or clean the new document", "[file_jobs][workers]")
{
    const auto path = tempLitepaint("paint_jobs_new.png");
    PooledState p;
    drawStrokes(p.state, 2);
    REQUIRE(saveFileAsync(p.state, path));
    p.state.newDocument(100, 100); // the user answered "Don't save" and started over
    drawStrokes(p.state, 1);
    REQUIRE(pumpUntilIdle(p.state));

    REQUIRE(p.state.title == "Untitled");
    REQUIRE(p.state.currentPath.empty());
    REQUIRE(p.state.dirty());                 // the new document's stroke is still unsaved
    REQUIRE(p.state.artwork.width() == 100);
    REQUIRE(std::filesystem::exists(path));   // the old document was written, all the same
    REQUIRE(p.state.notice.current() == "Saved paint_jobs_new.png");
    std::filesystem::remove(path);
}

TEST_CASE("Open on a worker replaces the document when nothing changed meanwhile", "[file_jobs][workers]")
{
    const auto path = tempLitepaint("paint_jobs_load.png");
    AppState w;
    w.ports.useImageCodec(&testCodec());
    w.artwork.reset(500, 400);
    drawStrokes(w, 5);
    REQUIRE(w.saveFile(path));

    PooledState p;
    p.state.viewport.setViewSize(300, 300);
    JobResult got = JobResult::Failed;
    REQUIRE(openFileAsync(p.state, path, [&got](JobResult r) { got = r; }));
    REQUIRE(p.state.background.job() == BackgroundState::Job::Opening);
    REQUIRE(isBlank(p.state.artwork.bitmap())); // not yet
    REQUIRE(pumpUntilIdle(p.state));

    REQUIRE(got == JobResult::Ok);
    REQUIRE(dotCount(p.state.artwork.bitmap()) == 5);
    REQUIRE_FALSE(p.state.dirty());
    REQUIRE(p.state.viewport.docW() == 500.0f); // the view follows the page, as with the plain open
    std::filesystem::remove(path);
}

TEST_CASE("Open is discarded when the user drew while the file loaded", "[file_jobs][workers]")
{
    const auto path = tempLitepaint("paint_jobs_late.png");
    AppState w;
    w.ports.useImageCodec(&testCodec());
    drawStrokes(w, 5);
    REQUIRE(w.saveFile(path));

    PooledState p;
    JobResult got = JobResult::Ok;
    REQUIRE(openFileAsync(p.state, path, [&got](JobResult r) { got = r; }));
    drawStrokes(p.state, 1); // work that would be lost if the open went through
    REQUIRE(pumpUntilIdle(p.state));

    REQUIRE(got == JobResult::Discarded);
    REQUIRE(dotCount(p.state.artwork.bitmap()) == 1); // the user's stroke, untouched
    REQUIRE(p.state.title == "Untitled");
    REQUIRE(p.state.dirty());
    REQUIRE(p.state.notice.current() == "Did not open paint_jobs_late.png: the document changed while it loaded");
    std::filesystem::remove(path);
}

TEST_CASE("Open is discarded when a New document replaced the page while it loaded", "[file_jobs][workers]")
{
    const auto path = tempLitepaint("paint_jobs_late2.png");
    AppState w;
    w.ports.useImageCodec(&testCodec());
    drawStrokes(w, 5);
    REQUIRE(w.saveFile(path));

    PooledState p;
    JobResult got = JobResult::Ok;
    REQUIRE(openFileAsync(p.state, path, [&got](JobResult r) { got = r; }));
    p.state.newDocument(64, 64); // the whole page was replaced under the job
    REQUIRE(pumpUntilIdle(p.state));

    REQUIRE(got == JobResult::Discarded);
    REQUIRE(p.state.artwork.width() == 64);
    REQUIRE(isBlank(p.state.artwork.bitmap()));
    std::filesystem::remove(path);
}

TEST_CASE("A dropped file chain stops at a discard instead of trying the next file", "[file_jobs][workers]")
{
    const auto path = tempLitepaint("paint_jobs_drop2.png");
    AppState w;
    w.ports.useImageCodec(&testCodec());
    drawStrokes(w, 5);
    REQUIRE(w.saveFile(path));

    PooledState p;
    openDroppedAsync(p.state, {path, "/nope/a.png"});
    drawStrokes(p.state, 1);
    REQUIRE(pumpUntilIdle(p.state));
    REQUIRE(dotCount(p.state.artwork.bitmap()) == 1);
    REQUIRE(p.state.notice.current() != "None of the 2 dropped files could be opened");
    std::filesystem::remove(path);
}

TEST_CASE("Save, then go on with the waiting action only once it was written", "[file_jobs][workers]")
{
    // The "Save changes?" dialog: Save starts the job, and the action that was
    // waiting (New, Open, closing the window) runs when the save succeeded.
    const auto path = tempLitepaint("paint_jobs_guard.png");
    PooledState p;
    drawStrokes(p.state, 2);

    bool ran = false;
    p.state.guard([&ran] { ran = true; });
    REQUIRE(p.state.askingToSave());
    REQUIRE(saveFileAsync(p.state, path,
                          [&p](JobResult r)
                          {
                              if (r == JobResult::Ok)
                                  p.state.proceed();
                          }));
    REQUIRE_FALSE(ran);                 // still saving: the question stays up
    REQUIRE(p.state.askingToSave());
    REQUIRE(pumpUntilIdle(p.state));
    REQUIRE(ran);
    REQUIRE_FALSE(p.state.askingToSave());
    std::filesystem::remove(path);
}

TEST_CASE("A failed save keeps the waiting action waiting", "[file_jobs][workers]")
{
    PooledState p;
    drawStrokes(p.state, 2);
    bool ran = false;
    p.state.guard([&ran] { ran = true; });
    REQUIRE(saveFileAsync(p.state, "/definitely/not/here/x.png",
                          [&p](JobResult r)
                          {
                              if (r == JobResult::Ok)
                                  p.state.proceed();
                          }));
    REQUIRE(pumpUntilIdle(p.state));
    REQUIRE_FALSE(ran);
    REQUIRE(p.state.askingToSave()); // the user's work is not thrown away behind their back
}

TEST_CASE("A completion may start the next job (proceed runs an open after a save)", "[file_jobs][workers]")
{
    const auto a = tempLitepaint("paint_jobs_chain_a.png");
    const auto b = tempLitepaint("paint_jobs_chain_b.png");
    AppState w;
    w.ports.useImageCodec(&testCodec());
    drawStrokes(w, 6);
    REQUIRE(w.saveFile(b));

    PooledState p;
    drawStrokes(p.state, 2);
    p.state.guard([&] { openFileAsync(p.state, b); });
    REQUIRE(saveFileAsync(p.state, a,
                          [&p](JobResult r)
                          {
                              if (r == JobResult::Ok)
                                  p.state.proceed(); // the save is no longer "running" here, so the open may start
                          }));
    REQUIRE(pumpUntilIdle(p.state));
    REQUIRE(dotCount(p.state.artwork.bitmap()) == 6);
    REQUIRE(p.state.title == "paint_jobs_chain_b.png");
    std::filesystem::remove(a);
    std::filesystem::remove(b);
}

TEST_CASE("A guarded drop asks first when dirty, then opens in the background", "[file_jobs][workers]")
{
    const auto path = tempLitepaint("paint_jobs_gdrop.png");
    AppState w;
    w.ports.useImageCodec(&testCodec());
    drawStrokes(w, 4);
    REQUIRE(w.saveFile(path));

    PooledState p;
    drawStrokes(p.state, 1);
    openDroppedGuarded(p.state, {path});
    REQUIRE(p.state.askingToSave());
    REQUIRE_FALSE(p.state.background.busy()); // no job until the question is answered
    p.state.proceed();                         // "Don't save"
    REQUIRE(p.state.background.busy());
    REQUIRE(pumpUntilIdle(p.state));
    REQUIRE(dotCount(p.state.artwork.bitmap()) == 4);
    std::filesystem::remove(path);
}

TEST_CASE("Destroying the pool with a job in flight leaves the state untouched", "[file_jobs][workers]")
{
    const auto path = tempLitepaint("paint_jobs_gone.png");
    AppState s;
    s.ports.useImageCodec(&testCodec());
    drawStrokes(s, 2);
    {
        workers::WorkerPool pool{1};
        s.background.usePool(&pool);
        REQUIRE(saveFileAsync(s, path));
    } // the window is closing: the pool is joined, its completion never runs
    s.background.usePool(nullptr);
    REQUIRE(s.title == "Untitled"); // nothing was applied to a state nobody is looking at
    REQUIRE(s.dirty());
    std::filesystem::remove(path);
    std::filesystem::remove(path + ".tmp");
}
