#pragma once
#include <cstddef>
#include <cstdint>
#include <utility>
#include "workers/worker_pool.hpp"

// How a background file job ended.
//   Ok         it did what was asked.
//   Failed     it could not (the notice says why).
//   Discarded  it worked, but the document changed while it ran, so its result
//              was thrown away rather than written over the newer work.
enum class JobResult : std::uint8_t
{
    Ok,
    Failed,
    Discarded,
};

// Which background job is running, and who runs it. One at a time: a save and an
// open never overlap, so a result never has to be reconciled with another one.
//
// With a pool (the app installs one, see App) a job's work runs on a worker
// thread and its `done` runs later on the UI thread, from pump(). With no pool
// (the unit tests) both run at once on the calling thread, so the same code
// path is testable without any timing. Either way `done` runs on the thread
// that owns the state, never on a worker.
//
// Pinned in memory (a pending completion refers to it): AppState owns it.
class BackgroundState
{
public:
    enum class Job : std::uint8_t
    {
        None,
        Saving,
        Opening,
    };

    BackgroundState() = default;
    BackgroundState(const BackgroundState&) = delete;
    BackgroundState& operator=(const BackgroundState&) = delete;

    // The pool must outlive every job it was given (the App declares it after
    // the window and the state, so it is joined first). nullptr: run inline.
    void usePool(workers::WorkerPool* pool) { pool_ = pool; }

    Job job() const { return job_; }
    bool busy() const { return job_ != Job::None; }

    // Starts `work` (returns a value; must not touch the document or the UI) and
    // later calls `done(workers::Outcome<R>)`. The job counts as running until
    // just before `done`, so `done` may start the next job.
    template <class Work, class Done>
    void run(Job kind, Work work, Done done)
    {
        job_ = kind;
        auto finish = [this, done = std::move(done)](auto outcome) mutable
        {
            job_ = Job::None;
            done(std::move(outcome));
        };
        if (pool_)
        {
            pool_->submit(std::move(work), std::move(finish));
            return;
        }
        finish(workers::runCaught(work));
    }

    // UI thread: runs the completions that are ready. How many ran.
    std::size_t pump() { return pool_ ? pool_->drainCompletions() : 0; }

private:
    workers::WorkerPool* pool_ = nullptr;
    Job job_ = Job::None;
};
