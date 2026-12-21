#pragma once
#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <utility>
#include "core/document/artwork_snapshot.hpp"
#include "io/recovery_folder.hpp"
#include "state/app_state.hpp"
#include "workers/worker_pool.hpp"

// Seconds since 1970: the clock AutoSave and the recovery files speak. The program passes this in; the
// tests pass made-up times.
inline std::int64_t unixSeconds()
{
    return std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count();
}

// Autosave: while the picture has unsaved changes, a copy of it (every layer, as OpenRaster) is kept in the
// recovery folder (io/recovery_folder.hpp), so that after a crash or a power cut the next start can offer to
// bring it back (state/recovery_commands.hpp). D22 in decisions.md has the reasons; the rules, short:
//
//   - tick() is called about every kBeatSeconds, on the UI thread, with the time. It never throws, and it
//     never changes the document: it takes a snapshot (as Save does) and a worker writes it (rule 18).
//   - A changed picture is written at the next tick when there is no copy yet, and then at most once every
//     kIntervalSeconds. Between writes each tick only rewrites the small meta file (the "beat"), which is
//     how another window can tell this one is still working.
//   - A document that is clean (saved, or never touched) has no copy: it is removed at the next tick. So
//     only a run that ended without its normal exit leaves one behind.
//   - finish() is the normal exit: it waits for a write in flight, so that the write cannot bring a removed
//     copy back, then removes this run's files and the sets this run recovered.
//   - It is a convenience and never fatal: no folder, a failed write, a picture too big to copy every
//     minute (kMaxPixelBytes) or a failed allocation only mean no copy. A failure is told once (a notice).
//   - It does not use BackgroundState: a user's Save must never be refused because a copy is being written.
//     Both go through the same one-thread pool, so they run one after the other.
//
// Pinned in memory (a pending completion refers to it).
class AutoSave
{
public:
    static constexpr std::int64_t kBeatSeconds = 15;       // how often the app calls tick()
    static constexpr std::int64_t kIntervalSeconds = 60;   // between two writes of the picture
    static constexpr std::size_t kMaxPixelBytes = std::size_t{512} << 20;

    AutoSave() = default; // switched off: nothing is written
    // `config` is the configuration folder (nothing: switched off). `pid` and `start` say who this run is.
    AutoSave(const std::optional<std::filesystem::path>& config, std::uint32_t pid, std::int64_t start)
        : folder_(recoveryfile::folderIn(config)), session_{pid, start}
    {
    }
    AutoSave(const AutoSave&) = delete;
    AutoSave& operator=(const AutoSave&) = delete;

    // The pool must outlive every job it was given (App declares it last). nullptr: write at once, here.
    void usePool(workers::WorkerPool* pool) { pool_ = pool; }

    bool enabled() const { return folder_.has_value(); }
    // The recovery folder (nothing when switched off): where recoveryfile::orphans() looks at start-up.
    const std::optional<std::filesystem::path>& folder() const { return folder_; }
    // The largest picture (width x height x 4 x layers, in bytes) that is copied; a bigger one gets no copy.
    // kMaxPixelBytes unless set otherwise (the tests do, to try the limit with a small picture).
    void setMaxPixelBytes(std::size_t bytes) { maxPixelBytes_ = bytes; }
    // Whether this run has a copy on disk, as far as it knows.
    bool hasCopy() const { return hasSet_; }
    recoveryfile::Session session() const { return session_; }

    // UI thread. Decides what to do about the document now and starts it. Never throws.
    void tick(AppState& s, std::int64_t now)
    {
        if (!folder_ || inFlight_)
            return;
        try
        {
            step(s, now, *folder_);
        }
        catch (...) // NOLINT(bugprone-empty-catch): a failed allocation for the snapshot, a filesystem error: no copy this time, nothing else
        {
        }
    }

    // The normal exit: UI thread, after the event loop ended. The user has answered every question by now, so
    // nothing of this run is worth keeping.
    void finish(AppState& s)
    {
        if (!folder_)
            return;
        finished_ = true; // a completion that still arrives (it should not, the loop is over) does nothing
        {
            std::unique_lock lock(shared_->m);
            shared_->cv.wait(lock, [this] { return !shared_->busy; });
        }
        removeEverything(s, *folder_);
    }

private:
    struct Key // what the copy on disk shows: when this changes, it is out of date
    {
        unsigned generation = 0;
        unsigned revision = 0;
        std::string title;
        std::string path;
        friend bool operator==(const Key&, const Key&) = default;
    };
    struct Result
    {
        bool ok = false;
        std::string error;
    };
    struct Shared // between the UI thread and the worker: whether a write is running
    {
        std::mutex m;
        std::condition_variable cv;
        bool busy = false;
    };

    static Key keyOf(const AppState& s) { return Key{s.generation(), s.artwork.revision(), s.title, s.currentPath}; }

    // `folder` is folder_'s value: the callers have checked that it is there.
    void step(AppState& s, std::int64_t now, const std::filesystem::path& folder)
    {
        if (!s.dirty())
        {
            warnedBig_ = false;
            if (hasSet_ || !s.recovery.inherited.empty())
                removeEverything(s, folder);
            return;
        }
        if (hasSet_ && !recoveryfile::exists(folder, session_))
            forget(); // somebody cleared the folder: write the copy again
        const bool changed = !hasSet_ || keyOf(s) != key_;
        if (changed && now >= nextFull_)
            startFull(s, now, folder);
        else if (hasSet_)
            startBeat(s, now, folder);
    }

    void forget()
    {
        hasSet_ = false;
        key_ = Key{};
        nextFull_ = 0;
    }

    void removeEverything(AppState& s, const std::filesystem::path& folder)
    {
        recoveryfile::removeSession(folder, session_);
        for (const recoveryfile::Set& set : s.recovery.inherited)
            recoveryfile::remove(set);
        s.recovery.inherited.clear();
        forget();
    }

    void startFull(AppState& s, std::int64_t now, const std::filesystem::path& folder)
    {
        const std::size_t bytes = static_cast<std::size_t>(s.artwork.width()) * static_cast<std::size_t>(s.artwork.height()) * 4u * s.artwork.layerCount();
        if (bytes > maxPixelBytes_)
        {
            if (!warnedBig_)
                s.notice.set("Autosave is off: this picture is too big to copy every minute");
            warnedBig_ = true;
            return;
        }
        recoveryfile::Meta meta;
        meta.saved = now;
        meta.beat = now;
        meta.title = s.title;
        meta.path = s.currentPath;
        meta.width = s.artwork.width();
        meta.height = s.artwork.height();
        meta.layers = s.artwork.layerCount();
        const Key key = keyOf(s);
        launch(s, now, folder, s.artwork.snapshot(true), std::move(meta), &key);
    }

    void startBeat(AppState& s, std::int64_t now, const std::filesystem::path& folder)
    {
        recoveryfile::Meta meta = meta_;
        meta.beat = now;
        launch(s, now, folder, std::nullopt, std::move(meta), nullptr);
    }

    // `snap` (a full write) or nothing (only the meta file). `key` is what a full write will show.
    void launch(AppState& s, std::int64_t now, const std::filesystem::path& folder, std::optional<ArtworkSnapshot> snap, recoveryfile::Meta meta, const Key* key)
    {
        const bool full = snap.has_value();
        {
            std::lock_guard lock(shared_->m);
            shared_->busy = true;
        }
        inFlight_ = true;
        ImageCodec* codec = &s.ports.imageCodec();
        auto work = [folder, session = session_, snap = std::move(snap), meta, codec, shared = shared_]() mutable
        {
            struct Release // however the job ends, finish() may go on
            {
                Shared& sh;
                ~Release()
                {
                    {
                        std::lock_guard lock(sh.m);
                        sh.busy = false;
                    }
                    sh.cv.notify_all();
                }
            } release{*shared};
            Result r;
            r.ok = snap ? recoveryfile::writeSet(folder, session, *snap, meta, *codec, r.error) : recoveryfile::writeMeta(folder, session, meta);
            if (!r.ok && r.error.empty())
                r.error = "The recovery file cannot be written";
            return r;
        };
        auto done = [this, &s, now, full, meta, key = key ? *key : Key{}](workers::Outcome<Result> r)
        {
            inFlight_ = false;
            if (finished_)
                return;
            if (r && r->ok)
            {
                failing_ = false;
                if (!full)
                    return;
                hasSet_ = true;
                key_ = key;
                meta_ = meta;
                meta_.image = recoveryfile::imageName(session_);
                nextFull_ = now + kIntervalSeconds;
                for (const recoveryfile::Set& set : s.recovery.inherited)
                    recoveryfile::remove(set); // this run's copy holds the picture now
                s.recovery.inherited.clear();
                return;
            }
            if (full)
                nextFull_ = now + kIntervalSeconds; // do not try a failing write again at once
            if (!failing_)
                s.notice.set("Autosave could not write a recovery copy" + (r && !r->error.empty() ? ": " + r->error : std::string()));
            failing_ = true;
        };
        if (pool_)
            pool_->submit(std::move(work), std::move(done));
        else
            done(workers::runCaught(work));
    }

    std::optional<std::filesystem::path> folder_;
    recoveryfile::Session session_;
    workers::WorkerPool* pool_ = nullptr;
    std::shared_ptr<Shared> shared_ = std::make_shared<Shared>();
    bool inFlight_ = false; // a write was started and its completion has not run (UI thread only)
    bool hasSet_ = false;   // this run's copy is on disk
    bool failing_ = false;  // the last write failed (so the next failure is not announced again)
    bool warnedBig_ = false;
    bool finished_ = false; // finish() ran: this run is over
    std::size_t maxPixelBytes_ = kMaxPixelBytes;
    Key key_;                    // what the copy shows
    recoveryfile::Meta meta_;    // its meta file
    std::int64_t nextFull_ = 0;  // the earliest time of the next full write
};