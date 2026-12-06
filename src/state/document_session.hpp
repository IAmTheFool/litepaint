#pragma once
#include <string>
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

    // A new empty page: no strokes, no history, no name, no path, clean.
    void resetDocument(int width, int height)
    {
        drawing.reset(width, height);
        title = "Untitled";
        currentPath.clear();
        markSaved();
    }

    // Replaces the document with the file's. All or nothing: on failure nothing
    // changes (litepaint::load leaves the drawing alone). Clean afterwards.
    bool loadFrom(const std::string& path)
    {
        if (!litepaint::load(drawing, path))
            return false;
        markSaved();
        currentPath = path;
        title = baseName(path);
        return true;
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
};
