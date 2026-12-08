#pragma once
#include <utility>
#include "liteui.hpp"
#include "state/app_state.hpp"
#include "state/file_jobs.hpp"

// Asks where to save and starts saving there (the write runs in the background,
// see state/file_jobs.hpp). False if nothing was started: the user cancelled the
// picker, or another file job is still running. Otherwise `onDone` runs when the
// write ended (the notice says whether it worked). The picker is modal and
// synchronous, so this is safe to call from a click handler.
inline bool saveWithPicker(AppState& state, JobDone onDone = {})
{
    auto path = saveFilePicker("Save Painting", "untitled.litepaint", {{"LiteUI Paint", "*.litepaint"}}, "litepaint");
    if (!path)
        return false;
    return saveFileAsync(state, *path, std::move(onDone));
}
