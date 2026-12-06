#pragma once
#include "liteui.hpp"
#include "state/app_state.hpp"

// Asks where to save and saves there. False if the user cancelled the picker or
// the write failed (the notice says which). Modal and synchronous, so it is safe
// to call from a click handler.
inline bool saveWithPicker(AppState& state)
{
    auto path = saveFilePicker("Save Painting", "untitled.litepaint", {{"LiteUI Paint", "*.litepaint"}}, "litepaint");
    if (!path)
        return false;
    return state.saveFile(*path);
}
