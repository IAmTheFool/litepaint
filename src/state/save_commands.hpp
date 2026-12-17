#pragma once
#include <string>
#include <utility>
#include "io/image_file.hpp"
#include "state/app_state.hpp"
#include "state/file_jobs.hpp"

// Save As after the file name was picked (ui/save_flow.hpp): most names save at once, but a JPEG
// needs its quality and a BMP its type (they share .bmp: 24-bit, 256 colours, 16 colours,
// monochrome), so those open the Save options dialog and the save waits for its answer.
//
//   beginSave          saves now, or opens the dialog with the path waiting in
//                      AppState::pendingSave. False when nothing was started (another file
//                      job is still running); true when the save started or the dialog opened.
//   confirmSaveOptions the dialog's Save: remembers the answer (AppState::saveSettings, which
//                      Ctrl+S reuses) and writes the file. `onDone` of beginSave runs when the
//                      file is written, as for any save, so a "Save changes?" question that
//                      asked for this goes on.
//   cancelSaveOptions  the dialog's Cancel (and Escape): nothing is written, `onDone` is not
//                      called, and a "Save changes?" question that asked for this stays up.
//
// No liteui: with no worker pool the write runs before these return, so they are tested whole.
inline bool beginSave(AppState& s, const std::string& path, JobDone onDone = {})
{
    if (filejobs::refuseWhileBusy(s))
        return false;
    const imagefile::SaveKind kind = imagefile::saveKindFor(path);
    if (kind == imagefile::SaveKind::Direct)
        return saveFileAsync(s, path, std::move(onDone));
    s.pendingSave = PendingSave{path, kind, s.saveSettings, std::move(onDone)};
    s.openOverlay(Overlay::SaveOptions);
    return true;
}

// `chosen` is what the dialog shows when Save is pressed. False when no save was waiting, or the
// file job could not start (another one is running; the notice says so).
inline bool confirmSaveOptions(AppState& s, const SaveSettings& chosen)
{
    if (!s.pendingSave)
        return false;
    PendingSave pending = std::move(*s.pendingSave);
    s.cancelPendingSave(); // closes the dialog and clears the pending save
    SaveSettings settings = chosen;
    settings.jpegQuality = settings.quality(); // never remember a number outside 1 to 100
    settings.bmpFormat = settings.bmp();
    s.saveSettings = settings;
    return saveFileAsync(s, pending.path, std::move(pending.onDone));
}

inline void cancelSaveOptions(AppState& s) { s.cancelPendingSave(); }
