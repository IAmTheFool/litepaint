#pragma once
#include <optional>
#include <string>
#include <utility>
#include <new>
#include "core/document/artwork.hpp"
#include "core/image/image_codec.hpp"
#include "io/file_name.hpp"
#include "io/image_file.hpp"

// The document being edited and where it lives on disk: the picture, its name
// and path, and whether it has unsaved changes. It knows nothing about the view
// or about messages to the user: AppState adds those around these operations.
struct DocumentSession
{
    Artwork artwork;
    std::string title = "Untitled";
    std::string currentPath; // where Save writes without asking; empty until the first save or open

    // The artwork's revision at the last save or open. The document is dirty when
    // its revision moved on, so an undo past the save point counts as a change
    // too. (Redoing back to the saved picture still counts: revisions only grow.
    // A safe error: it asks once too often, never once too rarely.)
    unsigned savedRevision = 0;

    // Whether Ctrl+S can write to `currentPath` without asking: it must be a name of a format
    // we write. An old .litepaint file, or a picture opened from a name like "photo.dat", goes
    // through Save As instead, so Save never puts a picture into a file of another kind.
    bool hasSavePath() const { return imagefile::canSaveTo(currentPath); }
    bool dirty() const { return artwork.revision() != savedRevision; }
    void markSaved() { savedRevision = artwork.revision(); }
    // A save that ran in the background wrote the picture as it was at `revision`,
    // not as it is now: edits made while it ran stay unsaved.
    void markSavedAt(unsigned revision) { savedRevision = revision; }

    // Counts how often the whole document was replaced (New, Open). Revisions
    // cannot tell: a new document starts a new history. A background job notes it
    // when it starts and compares when it ends, so it never writes its result
    // into a document that is not the one it was started for.
    unsigned generation() const { return generation_; }

    // A new page (white, or `fill`): no history, no name, no path, clean. False, and nothing
    // changed, when there is not enough memory for a picture that size.
    bool resetDocument(int width, int height, Rgba8 fill = kPageColor)
    {
        try
        {
            artwork.reset(width, height, fill);
        }
        catch (const std::bad_alloc&)
        {
            return false;
        }
        title = "Untitled";
        currentPath.clear();
        markSaved();
        ++generation_;
        return true;
    }

    // Replaces the document with the picture in the file (a PNG, a JPEG or an old
    // .litepaint). All or nothing: on failure nothing changes and `error` says why.
    // Clean afterwards.
    bool loadFrom(const std::string& path, const ImageCodec& codec, std::string& error)
    {
        std::optional<Bitmap> loaded = imagefile::open(path, codec, error);
        if (!loaded)
            return false;
        adoptLoaded(std::move(*loaded), path);
        return true;
    }

    // Makes a picture that was read elsewhere (imagefile::open, maybe on a worker)
    // the document. Clean afterwards.
    void adoptLoaded(Bitmap&& bitmap, const std::string& path)
    {
        artwork.setBitmap(std::move(bitmap));
        markSaved();
        currentPath = path;
        title = baseName(path);
        ++generation_;
    }

    // Writes the picture to `path` in the format its name says (atomically, see imagefile::save),
    // with the JPEG quality and BMP type of `settings`. On success `path` becomes the document's
    // path and name, and it is clean. On failure `error` says why and nothing changes.
    bool saveTo(const std::string& path, const ImageCodec& codec, std::string& error, const SaveSettings& settings = {})
    {
        if (!imagefile::save(artwork.bitmap(), path, codec, settings, error))
            return false;
        markSaved();
        currentPath = path;
        title = baseName(path);
        return true;
    }

private:
    unsigned generation_ = 0;
};
