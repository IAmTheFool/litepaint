#pragma once
#include <cstddef>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>
#include "io/file_name.hpp"
#include "io/image_file.hpp"
#include "io/picture_file.hpp"
#include "state/app_state.hpp"
#include "state/background_state.hpp"

// The file operations of AppState with the slow part on a worker thread: writing
// a picture out, decoding one in. They give the same results as
// AppState::saveFile and openFile (the same notices, the same dirty tracking),
// and with no pool installed (the unit tests) they run to the end before
// returning, so they are checked against those.
//
// The rule that keeps them safe: a worker only ever holds a COPY (a snapshot
// to write, a path to read) and returns a value. Everything that touches the
// document, the view or the notice happens in the completion, on the UI thread,
// and the completion first checks that the document is still the one the job
// was started for.
//
//   - One job at a time. A second request is refused: false, a notice, and
//     `onDone` is not called.
//   - Save writes a snapshot, so the user can keep drawing. What they draw stays
//     unsaved: the saved revision is the snapshot's, not the picture's now.
//   - Open replaces the document only if the user neither drew nor started a
//     New one while the file loaded; otherwise it is dropped (Discarded).
//   - `onDone(result)` runs on the UI thread, after the document was updated, and
//     only if the job started.
using JobDone = std::function<void(JobResult)>;

namespace filejobs
{
inline bool refuseWhileBusy(AppState& s)
{
    if (!s.background.busy())
        return false;
    s.notice.set(s.background.job() == BackgroundState::Job::Saving ? "Still saving..." : "Still opening...");
    return true;
}
} // namespace filejobs

// What the worker of a save hands back.
struct SaveOutcome
{
    bool ok = false;
    std::string error;
};

// What the worker of an open hands back: the picture, or why not.
struct OpenOutcome
{
    std::optional<std::vector<Layer>> layers; // bottom first; a flat picture is one
    std::string error;
};

inline bool saveFileAsync(AppState& s, const std::string& path, JobDone onDone = {})
{
    if (filejobs::refuseWhileBusy(s))
        return false;
    s.finishToolWork(); // the file holds a finished picture, not a shape being edited
    ArtworkSnapshot snap = s.artwork.snapshot(imagefile::isOra(path)); // an .ora gets the layers
    const bool flat = picturefile::flattens(path, s.artwork.layerCount());
    const unsigned revision = snap.revision;
    const unsigned gen = s.generation();
    ImageCodec* codec = &s.ports.imageCodec();
    const SaveSettings settings = s.saveSettings; // as they are now: a later change does not reach this save
    s.notice.set("Saving " + baseName(path) + "...");
    s.background.run(
        BackgroundState::Job::Saving,
        [snap = std::move(snap), path, codec, settings]
        {
            std::string error;
            const bool ok = picturefile::save(snap, path, *codec, settings, error);
            return SaveOutcome{ok, std::move(error)};
        },
        [&s, path, revision, gen, flat, onDone = std::move(onDone)](workers::Outcome<SaveOutcome> r)
        {
            const bool ok = r && r->ok;
            if (ok)
                s.noteRecent(path); // the file exists, whichever document is open now
            if (!ok)
                s.notice.set(AppState::couldNot("save", path, r ? r->error : std::string()));
            else if (gen != s.generation())
                s.notice.set("Saved " + baseName(path)); // written, but the document is another one now: leave it be
            else
            {
                if (!flat)
                    s.markSavedAt(revision); // a flat save of several layers leaves the document unsaved
                s.currentPath = path;
                s.title = baseName(path);
                s.notice.set("Saved " + s.title + (flat ? AppState::flatSaveNote() : std::string()));
            }
            if (onDone)
                onDone(ok ? JobResult::Ok : JobResult::Failed);
        });
    return true;
}

// Ctrl+S: false, and nothing started, when the document has no path yet or its path is not a
// file we write (the caller asks where).
inline bool saveToCurrentAsync(AppState& s, JobDone onDone = {})
{
    return s.hasSavePath() && saveFileAsync(s, s.currentPath, std::move(onDone));
}

inline bool openFileAsync(AppState& s, const std::string& path, JobDone onDone = {})
{
    if (filejobs::refuseWhileBusy(s))
        return false;
    const unsigned revision = s.artwork.revision();
    const unsigned gen = s.generation();
    ImageCodec* codec = &s.ports.imageCodec();
    s.notice.set("Opening " + baseName(path) + "...");
    s.background.run(
        BackgroundState::Job::Opening,
        [path, codec]
        {
            OpenOutcome out;
            out.layers = picturefile::open(path, *codec, out.error);
            return out;
        },
        [&s, path, revision, gen, onDone = std::move(onDone)](workers::Outcome<OpenOutcome> r)
        {
            JobResult result = JobResult::Failed;
            if (!r || !r->layers)
                s.notice.set(AppState::couldNot("open", path, r ? r->error : std::string()));
            else if (gen != s.generation() || s.artwork.revision() != revision)
            {
                s.notice.set("Did not open " + baseName(path) + ": the document changed while it loaded");
                result = JobResult::Discarded;
            }
            else
            {
                s.adoptPicture(std::move(*r->layers), path);
                s.syncViewportToArtwork();
                s.notice.set("Opened " + s.title);
                result = JobResult::Ok;
            }
            if (onDone)
                onDone(result);
        });
    return true;
}

namespace filejobs
{
inline void openDroppedFrom(AppState& s, std::shared_ptr<const std::vector<std::string>> paths, std::size_t i)
{
    openFileAsync(s, (*paths)[i],
                  [&s, paths, i](JobResult result)
                  {
                      if (result != JobResult::Failed)
                          return;
                      if (i + 1 < paths->size())
                          openDroppedFrom(s, paths, i + 1);
                      else if (paths->size() > 1)
                          s.notice.set("None of the " + std::to_string(paths->size()) + " dropped files could be opened");
                  });
}
} // namespace filejobs

// Like AppState::openDropped: opens the first of the files that loads, trying
// them one after the other (a failure goes on to the next, a discard stops).
inline void openDroppedAsync(AppState& s, std::vector<std::string> paths)
{
    if (paths.empty())
    {
        s.notice.set("Drop a picture file, not text");
        return;
    }
    filejobs::openDroppedFrom(s, std::make_shared<const std::vector<std::string>>(std::move(paths)), 0);
}

// A drop from the window: asks first when there is unsaved work. This is what
// the canvas and the window use.
inline void openDroppedGuarded(AppState& s, const std::vector<std::string>& paths)
{
    s.guard([&s, paths] { openDroppedAsync(s, paths); });
}

// An entry of the File menu's recent list: asks "Save changes?" first when there is unsaved
// work, then opens the file. A file that cannot be opened (moved, deleted, damaged) is taken off
// the list, and the notice says why; the open picture is left as it was.
inline void openRecentGuarded(AppState& s, const std::string& path)
{
    s.guard(
        [&s, path]
        {
            openFileAsync(s, path,
                          [&s, path](JobResult result)
                          {
                              if (result == JobResult::Failed)
                                  s.recent.remove(path);
                          });
        });
}
