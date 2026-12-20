#pragma once
#include <utility>
#include <vector>
#include "liteui.hpp"
#include "io/file_types.hpp"
#include "io/image_file.hpp"
#include "state/app_state.hpp"
#include "state/file_jobs.hpp"
#include "state/save_commands.hpp"

// The picker's filters for a list of file types (io/file_types.hpp).
inline std::vector<FileFilter> pickerFilters(const std::vector<FileType>& types)
{
    std::vector<FileFilter> filters;
    for (const FileType& t : types)
        filters.push_back({t.name, t.pattern});
    return filters;
}

// Asks where to save, with the "Save as type" list (PNG, JPEG, BMP, GIF, TIFF) and a name to
// start from; the extension of the name decides the format. Then it saves (the write runs in
// the background, see state/file_jobs.hpp), or, for a JPEG or a BMP, opens the Save options
// dialog for the quality or the BMP type and saves when that is answered (state/save_commands.hpp).
// False if nothing was started: the user cancelled the picker, or another file job is still
// running. Otherwise `onDone` runs when the file was written (the notice says whether it
// worked), unless the options dialog is cancelled. The picker is modal and synchronous, so
// this is safe to call from a click handler.
inline bool saveWithPicker(AppState& state, JobDone onDone = {})
{
    auto path = saveFilePicker("Save As", imagefile::suggestedSaveName(state.currentPath), pickerFilters(saveFileTypes()),
                               kDefaultSaveExtension, state.lastFolder);
    if (!path)
        return false;
    return beginSave(state, *path, std::move(onDone));
}
