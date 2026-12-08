#pragma once
#include <atomic>
#include <condition_variable>
#include <cstddef>
#include <deque>
#include <exception>
#include <expected>
#include <functional>
#include <mutex>
#include <string>
#include <thread>
#include <type_traits>
#include <utility>
#include <vector>

// Background threads. Knows nothing about LitePaint's types or about liteui: a
// job is any callable, and the UI is told something finished through one
// callback the app installs (see setNotify). Depends on the standard library only.
namespace workers
{
// What a finished job hands back: its value, or the text of the exception it
// threw (an exception must never leave a worker thread: that is std::terminate).
template <class T>
using Outcome = std::expected<T, std::string>;

// Runs `work` here and now and catches whatever it throws. Used by the pool, and
// by callers that want the same behavior without a thread (tests, no pool).
template <class Work>
Outcome<std::invoke_result_t<Work&>> runCaught(Work& work)
{
    try
    {
        return work();
    }
    catch (const std::exception& e)
    {
        return std::unexpected<std::string>(e.what());
    }
    catch (...)
    {
        return std::unexpected<std::string>("unknown error");
    }
}

// A fixed set of threads that run jobs in the order they were submitted.
//
//   pool.submit(work, done);
//
// `work` runs on a pool thread and returns a value (it must not touch anything
// the UI thread can change: hand it a copy). `done(Outcome<R>)` then runs on the
// UI thread, and only when the UI thread calls drainCompletions(), so a result
// is never applied while a click handler is half way through. One thread (the
// default) is a serial lane: jobs run one at a time, in order, which is what
// file saves want. More threads are for independent pieces of work (tiles).
//
// Threading rules:
//   - submit(), drainCompletions(), outstanding() and setNotify() are for the
//     UI thread only. Jobs run on pool threads and never call back into the pool.
//   - setNotify(fn) is called before the first submit(). `fn` runs on a pool
//     thread, right after a completion is queued, and must be thread-safe: it is
//     LiteUI::wake(), which makes the UI thread call drainCompletions().
//   - The destructor lets the running jobs finish, drops the jobs not started
//     and the completions not delivered, and joins. Whatever `fn` touches must
//     outlive the pool: declare the pool AFTER the window (liteui requires every
//     thread that can call wake() to be joined before the LiteUI is destroyed).
class WorkerPool
{
public:
    explicit WorkerPool(std::size_t threads = 1)
    {
        if (threads == 0)
            threads = 1;
        threads_.reserve(threads);
        for (std::size_t i = 0; i < threads; ++i)
            threads_.emplace_back([this] { loop(); });
    }
    ~WorkerPool()
    {
        {
            std::lock_guard lock(m_);
            stopping_ = true;
        }
        wake_.notify_all();
        for (std::thread& t : threads_)
            t.join();
    }
    WorkerPool(const WorkerPool&) = delete;
    WorkerPool& operator=(const WorkerPool&) = delete;

    void setNotify(std::function<void()> fn) { notify_ = std::move(fn); }

    template <class Work, class Done>
    void submit(Work work, Done done)
    {
        using R = std::invoke_result_t<Work&>;
        static_assert(!std::is_void_v<R>, "a job returns a value, even if only a bool");
        ++outstanding_;
        enqueue(
            [this, work = std::move(work), done = std::move(done)]() mutable
            {
                Outcome<R> out = runCaught(work);
                complete([done = std::move(done), out = std::move(out)]() mutable { done(std::move(out)); });
            });
    }

    // Runs every completion that is ready, in submission order, on this thread.
    // A completion may submit more jobs. Returns how many ran.
    std::size_t drainCompletions()
    {
        std::deque<Job> ready;
        {
            std::lock_guard lock(m_);
            ready.swap(finished_);
        }
        for (Job& job : ready)
        {
            --outstanding_;
            job();
        }
        return ready.size();
    }

    // Jobs submitted whose completion has not run yet: waiting, running or
    // finished but not yet drained.
    std::size_t outstanding() const { return outstanding_; }

private:
    using Job = std::move_only_function<void()>;

    void enqueue(Job job)
    {
        {
            std::lock_guard lock(m_);
            jobs_.push_back(std::move(job));
        }
        wake_.notify_one();
    }

    void complete(Job completion)
    {
        {
            std::lock_guard lock(m_);
            finished_.push_back(std::move(completion));
        }
        if (notify_)
            notify_();
    }

    void loop()
    {
        for (;;)
        {
            Job job;
            {
                std::unique_lock lock(m_);
                wake_.wait(lock, [this] { return stopping_ || !jobs_.empty(); });
                if (stopping_)
                    return;
                job = std::move(jobs_.front());
                jobs_.pop_front();
            }
            job();
        }
    }

    std::function<void()> notify_;
    std::mutex m_;
    std::condition_variable wake_;
    std::deque<Job> jobs_;     // waiting for a thread
    std::deque<Job> finished_; // done on a thread, waiting for the UI thread
    bool stopping_ = false;
    std::atomic<std::size_t> outstanding_{0};
    std::vector<std::thread> threads_; // last: they start in the constructor body, after the rest exists
};
} // namespace workers
