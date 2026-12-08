#pragma once
#include <optional>
#include <string>
#include <utility>
#include "core/document/drawing.hpp"
#include "io/file_name.hpp"
#include "io/litepaint_file.hpp"

// The document being edited and where it lives on disk: the picture, its name
// and path, and whether it has unsaved changes. It knows nothing about the view
// or about messages to the user: AppState adds those around these operations.
struct DocumentSession
{
    Drawing drawing;
    std::string title = "Untitled";
    std::string currentPath; // where Save writes without asking; empty until the first save or open

    // The drawing's revision at the last save or open. The drawing is dirty when
    // its revision moved on, so an undo past the save point counts as a change
    // too. (Redoing back to the saved picture still counts: revisions only grow.
    // A safe error: it asks once too often, never once too rarely.)
    unsigned savedRevision = 0;
    bool dirty() const { return drawing.revision() != savedRevision; }
    void markSaved() { savedRevision = drawing.revision(); }
    // A save that ran in the background wrote the picture as it was at `revision`,
    // not as it is now: edits made while it ran stay unsaved.
    void markSavedAt(unsigned revision) { savedRevision = revision; }

    // Counts how often the whole document was replaced (New, Open). Revisions
    // cannot tell: a new document starts a new history. A background job notes it
    // when it starts and compares when it ends, so it never writes its result
    // into a document that is not the one it was started for.
    unsigned generation() const { return generation_; }

    // A new empty page: no strokes, no history, no name, no path, clean.
    void resetDocument(int width, int height)
    {
        drawing.reset(width, height);
        title = "Untitled";
        currentPath.clear();
        markSaved();
        ++generation_;
    }

    // Replaces the document with the file's. All or nothing: on failure nothing
    // changes (litepaint::load leaves the drawing alone). Clean afterwards.
    bool loadFrom(const std::string& path)
    {
        std::optional<litepaint::Loaded> loaded = litepaint::loadFile(path);
        if (!loaded)
            return false;
        adoptLoaded(std::move(*loaded), path);
        return true;
    }

    // Makes a file that was read elsewhere (litepaint::loadFile, maybe on a
    // worker) the document. Clean afterwards.
    void adoptLoaded(litepaint::Loaded&& loaded, const std::string& path)
    {
        drawing.setDocument(std::move(loaded.strokes), loaded.width, loaded.height);
        markSaved();
        currentPath = path;
        title = baseName(path);
        ++generation_;
    }

    // Writes the document to `path` (atomically, see litepaint::save). On success
    // `path` becomes the document's path and name, and it is clean.
    bool saveTo(const std::string& path)
    {
        if (!litepaint::save(drawing, path))
            return false;
        markSaved();
        currentPath = path;
        title = baseName(path);
        return true;
    }

private:
    unsigned generation_ = 0;
};
