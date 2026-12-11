// workers/: the pool that runs jobs off the UI thread. These use real threads, so
// they are written to be deterministic: every wait has a deadline (a hang is a
// failure, not a stuck build), and nothing depends on how fast a thread starts.
// Run them under ThreadSanitizer too (see docs/testing.md).

namespace
{
using namespace std::chrono_literals;

// The UI thread's loop, in a test: drain completions until nothing is outstanding
// or the deadline passes. True if it went idle.
bool drainUntilIdle(workers::WorkerPool& pool, std::chrono::milliseconds limit = 10s)
{
    const auto deadline = std::chrono::steady_clock::now() + limit;
    while (pool.outstanding() > 0)
    {
        pool.drainCompletions();
        if (std::chrono::steady_clock::now() > deadline)
            return false;
        std::this_thread::sleep_for(100us);
    }
    return true;
}

// A one-shot gate: wait() blocks until open() (or the deadline: a test whose
// gate never opens must fail, not hang).
class Gate
{
public:
    void open()
    {
        std::lock_guard lock(m_);
        open_ = true;
        cv_.notify_all();
    }
    bool wait(std::chrono::milliseconds limit = 10s)
    {
        std::unique_lock lock(m_);
        return cv_.wait_for(lock, limit, [this] { return open_; });
    }

private:
    std::mutex m_;
    std::condition_variable cv_;
    bool open_ = false;
};
} // namespace

TEST_CASE("WorkerPool runs the work on another thread and the completion on the draining one", "[workers]")
{
    workers::WorkerPool pool;
    const std::thread::id ui = std::this_thread::get_id();
    std::thread::id workThread, doneThread;
    int result = 0;
    bool delivered = false;

    pool.submit(
        [&workThread]
        {
            workThread = std::this_thread::get_id();
            return 42;
        },
        [&](workers::Outcome<int> out)
        {
            doneThread = std::this_thread::get_id();
            result = out.value_or(-1);
            delivered = true;
        });
    REQUIRE(drainUntilIdle(pool));

    REQUIRE(delivered);
    REQUIRE(result == 42);
    REQUIRE(workThread != ui);
    REQUIRE(doneThread == ui);
}

TEST_CASE("WorkerPool delivers a completion only when drained, in submission order", "[workers]")
{
    workers::WorkerPool pool;
    std::vector<int> order;
    for (int i = 0; i < 5; ++i)
        pool.submit([i] { return i; }, [&order](workers::Outcome<int> out) { order.push_back(*out); });

    // Let the jobs finish without draining: nothing may be delivered by itself.
    const auto deadline = std::chrono::steady_clock::now() + 5s;
    while (pool.outstanding() == 5 && std::chrono::steady_clock::now() < deadline)
        std::this_thread::sleep_for(1ms);
    std::this_thread::sleep_for(20ms);
    REQUIRE(order.empty());
    REQUIRE(pool.outstanding() == 5);

    REQUIRE(drainUntilIdle(pool));
    REQUIRE(order == std::vector<int>{0, 1, 2, 3, 4});
    REQUIRE(pool.outstanding() == 0);
}

TEST_CASE("WorkerPool turns an exception into an error result and keeps working", "[workers]")
{
    workers::WorkerPool pool;
    std::string message;
    bool unknownFailed = false;
    int after = 0;

    pool.submit([]() -> int { throw std::runtime_error("disk on fire"); },
                [&message](workers::Outcome<int> out) { message = out.has_value() ? "no error" : out.error(); });
    pool.submit([]() -> int { throw 7; /* NOLINT(bugprone-std-exception-baseclass) */ }, [&unknownFailed](workers::Outcome<int> out) { unknownFailed = !out.has_value(); });
    pool.submit([] { return 5; }, [&after](workers::Outcome<int> out) { after = out.value_or(0); });
    REQUIRE(drainUntilIdle(pool));

    REQUIRE(message == "disk on fire");
    REQUIRE(unknownFailed);
    REQUIRE(after == 5); // the thread survived both
}

TEST_CASE("workers::runCaught does the same on the calling thread", "[workers]")
{
    auto ok = [] { return std::string("fine"); };
    auto bad = []() -> std::string { throw std::runtime_error("nope"); };
    REQUIRE(workers::runCaught(ok).value() == "fine");
    const workers::Outcome<std::string> failed = workers::runCaught(bad);
    REQUIRE_FALSE(failed.has_value());
    REQUIRE(failed.error() == "nope");
}

TEST_CASE("WorkerPool tells the UI through the notify callback, from a worker thread", "[workers]")
{
    workers::WorkerPool pool;
    std::atomic<int> notified{0};
    std::atomic<bool> fromWorker{false};
    const std::thread::id ui = std::this_thread::get_id();
    pool.setNotify(
        [&]
        {
            fromWorker = std::this_thread::get_id() != ui;
            ++notified;
        });

    pool.submit([] { return 1; }, [](workers::Outcome<int>) {});
    pool.submit([] { return 2; }, [](workers::Outcome<int>) {});
    REQUIRE(drainUntilIdle(pool));

    REQUIRE(notified == 2); // one per completion; coalescing is the window's business
    REQUIRE(fromWorker);
}

TEST_CASE("WorkerPool with one thread runs jobs one at a time, in order", "[workers]")
{
    workers::WorkerPool pool(1);
    std::atomic<int> running{0}, mostAtOnce{0};
    std::vector<int> started; // only the single worker thread writes it
    for (int i = 0; i < 20; ++i)
        pool.submit(
            [&, i]
            {
                const int now = ++running;
                int seen = mostAtOnce.load();
                while (now > seen && !mostAtOnce.compare_exchange_weak(seen, now))
                {
                }
                started.push_back(i);
                std::this_thread::sleep_for(200us);
                --running;
                return i;
            },
            [](workers::Outcome<int>) {});
    REQUIRE(drainUntilIdle(pool));

    REQUIRE(mostAtOnce == 1);
    for (int i = 0; i < 20; ++i)
        REQUIRE(started[static_cast<std::size_t>(i)] == i);
}

TEST_CASE("WorkerPool with several threads runs jobs at the same time", "[workers]")
{
    workers::WorkerPool pool(2);
    // Each job waits for the other to have started: that only finishes if they
    // really overlap, and the deadline turns a serial pool into a failure.
    std::atomic<int> arrived{0};
    std::atomic<int> met{0};
    for (int i = 0; i < 2; ++i)
        pool.submit(
            [&]
            {
                ++arrived;
                const auto deadline = std::chrono::steady_clock::now() + 5s;
                while (arrived < 2 && std::chrono::steady_clock::now() < deadline)
                    std::this_thread::yield();
                if (arrived == 2)
                    ++met;
                return 0;
            },
            [](workers::Outcome<int>) {});
    REQUIRE(drainUntilIdle(pool));
    REQUIRE(met == 2);
}

TEST_CASE("WorkerPool: a completion may submit the next job", "[workers]")
{
    workers::WorkerPool pool;
    std::vector<int> seen;
    std::function<void(int)> next = [&](int n)
    {
        pool.submit([n] { return n; },
                    [&, n](workers::Outcome<int> out)
                    {
                        seen.push_back(*out);
                        if (n < 3)
                            next(n + 1);
                    });
    };
    next(0);
    REQUIRE(drainUntilIdle(pool));
    REQUIRE(seen == std::vector<int>{0, 1, 2, 3});
}

TEST_CASE("WorkerPool accepts work and completions that own move-only things", "[workers]")
{
    workers::WorkerPool pool;
    auto in = std::make_unique<int>(9);
    int got = 0;
    pool.submit([p = std::move(in)] { return std::make_unique<int>(*p + 1); },
                [&got, q = std::make_unique<int>(100)](workers::Outcome<std::unique_ptr<int>> out) { got = **out + *q; });
    REQUIRE(drainUntilIdle(pool));
    REQUIRE(got == 110);
}

TEST_CASE("WorkerPool destructor finishes the running job and drops the rest", "[workers]")
{
    Gate started, release;
    std::atomic<bool> firstFinished{false}, secondRan{false}, anyDelivered{false};
    std::atomic<bool> destructorStarted{false};
    std::jthread opener; // declared before the pool: joined after the pool is gone
    {
        workers::WorkerPool pool(1);
        pool.submit(
            [&]
            {
                started.open();
                release.wait();
                firstFinished = true;
                return 1;
            },
            [&](workers::Outcome<int>) { anyDelivered = true; });
        pool.submit(
            [&]
            {
                secondRan = true;
                return 2;
            },
            [&](workers::Outcome<int>) { anyDelivered = true; });
        REQUIRE(started.wait()); // the first job is running, the second is waiting

        // The job stays blocked until the pool's destructor is already waiting
        // for it: this thread releases it a moment after the scope ends.
        opener = std::jthread(
            [&]
            {
                while (!destructorStarted)
                    std::this_thread::sleep_for(1ms);
                std::this_thread::sleep_for(30ms);
                release.open();
            });
        struct Mark
        {
            std::atomic<bool>& flag;
            ~Mark() { flag = true; } // runs just before ~WorkerPool (declared after the pool: destroyed first)
        } mark{destructorStarted};
    }
    REQUIRE(firstFinished);      // the destructor waited for it: it was not abandoned half way
    REQUIRE_FALSE(secondRan);    // never started: dropped
    REQUIRE_FALSE(anyDelivered); // nothing is delivered to a UI that is gone
}

TEST_CASE("WorkerPool survives many jobs from several threads", "[workers][stress]")
{
    workers::WorkerPool pool(4);
    std::atomic<int> notified{0};
    pool.setNotify([&notified] { ++notified; });

    constexpr int kJobs = 2000;
    long long sum = 0;
    for (int i = 0; i < kJobs; ++i)
        pool.submit([i] { return static_cast<long long>(i) * 2; }, [&sum](workers::Outcome<long long> out) { sum += *out; });
    REQUIRE(drainUntilIdle(pool, 30s));

    REQUIRE(sum == static_cast<long long>(kJobs) * (kJobs - 1)); // 2 * (0 + 1 + ... + kJobs-1)
    REQUIRE(notified == kJobs);
    REQUIRE(pool.outstanding() == 0);
}
