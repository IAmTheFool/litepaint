#pragma once
#include <cstdint>
#include <functional>
#include <string>
#include <utility>
#include <vector>
#include "io/ora_file.hpp"
#include "io/recovery_folder.hpp"
#include "state/app_state.hpp"
#include "state/file_jobs.hpp"

// Crash recovery, the user's side: what the start-up question offers and what its three answers do. The
// other half, writing the copies, is state/autosave.hpp. The question (Overlay::Recover) is open exactly
// while AppState::recovery.offered is not empty, and only the functions here and Escape change either.
//
//   offer     start-up: puts the orphaned sets (recoveryfile::orphans) on offer and opens the question
//   recover   opens the first one on a worker, like Open: the picture becomes the document, under its old
//             name and path, UNSAVED. The question closes; the others on offer are left on disk for the next
//             start. A copy that cannot be read leaves the question up, so that it can be discarded.
//   discard   deletes the first one for good; the next one (if any) is asked about
//   notNow    (also Escape) closes the question and keeps every file for the next start
namespace recoverycmd
{
inline void offer(AppState& s, std::vector<recoveryfile::Set> sets)
{
    s.recovery.offered = std::move(sets);
    if (s.recovery.offering())
        s.openOverlay(Overlay::Recover);
}

inline void notNow(AppState& s)
{
    s.recovery.offered.clear();
    s.closeOverlay(Overlay::Recover);
}

inline void discard(AppState& s)
{
    if (!s.recovery.offering())
        return;
    recoveryfile::remove(s.recovery.offered.front());
    s.recovery.offered.erase(s.recovery.offered.begin());
    if (!s.recovery.offering())
        s.closeOverlay(Overlay::Recover);
}

// Starts recovering the first set on offer. False, and nothing started, when none is on offer or a file job is
// running (a notice says so). `onDone` runs on the UI thread when the job ended, as for the file jobs.
inline bool recover(AppState& s, JobDone onDone = {})
{
    if (!s.recovery.offering() || filejobs::refuseWhileBusy(s))
        return false;
    const recoveryfile::Set set = s.recovery.offered.front();
    const std::string name = set.meta.title.empty() ? std::string("the picture") : set.meta.title;
    const unsigned revision = s.artwork.revision();
    const unsigned gen = s.generation();
    ImageCodec* codec = &s.ports.imageCodec();
    s.notice.set("Recovering " + name + "...");
    s.background.run(
        BackgroundState::Job::Opening,
        [set, codec]
        {
            OpenOutcome out;
            out.layers = ora::open(set.imageFile.string(), *codec, out.error);
            return out;
        },
        [&s, set, name, revision, gen, onDone = std::move(onDone)](workers::Outcome<OpenOutcome> r)
        {
            JobResult result = JobResult::Failed;
            if (!r || !r->layers)
                s.notice.set(AppState::couldNot("recover", name, r ? r->error : std::string()));
            else if (gen != s.generation() || s.artwork.revision() != revision)
            {
                s.notice.set("Did not recover " + name + ": the document changed while it loaded");
                result = JobResult::Discarded;
            }
            else
            {
                s.adoptRecovered(std::move(*r->layers), set.meta.title, set.meta.path);
                s.syncViewportToArtwork();
                s.recovery.inherited.push_back(set); // its files go once this run's autosave holds the picture
                notNow(s);
                s.notice.set("Recovered " + s.title + ": it is not saved yet");
                result = JobResult::Ok;
            }
            if (onDone)
                onDone(result);
        });
    return true;
}

// "3 minutes ago": how long before `now` something happened, in the largest whole unit.
inline std::string ageText(std::int64_t seconds)
{
    auto unit = [](std::int64_t n, const char* word) { return std::to_string(n) + " " + word + (n == 1 ? "" : "s") + " ago"; };
    if (seconds < 60)
        return "less than a minute ago";
    if (seconds < 3600)
        return unit(seconds / 60, "minute");
    if (seconds < 86400)
        return unit(seconds / 3600, "hour");
    return unit(seconds / 86400, "day");
}

// The question the dialog asks, about the first set on offer. `now` is seconds since 1970.
inline std::string question(const AppState& s, std::int64_t now)
{
    if (!s.recovery.offering())
        return std::string();
    const recoveryfile::Meta& m = s.recovery.offered.front().meta;
    std::string text = "LitePaint closed before " + (m.title.empty() ? std::string("a new picture") : std::string(1, '"') + m.title + '"') +
                       " was saved. A copy from " + ageText(now - m.saved) + " can be recovered.";
    if (s.recovery.offered.size() > 1)
        text += " " + std::to_string(s.recovery.offered.size() - 1) + " more waiting.";
    return text;
}
} // namespace recoverycmd
