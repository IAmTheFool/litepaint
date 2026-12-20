#pragma once
#include "liteui.hpp"
#include "state/selection_commands.hpp"

// The pickers for "Copy to" and "Paste from". The pickers are modal, and the
// file is read or written right away (a selection is at most one page).

inline void copyToFileCommand(AppState& s)
{
    if (!hasSelection(s))
        return;
    const auto path = saveFilePicker("Copy Selection To", "selection.png",
                                     {{"PNG", "*.png"}, {"JPEG", "*.jpg"}}, "png", s.lastFolder);
    if (path)
        copySelectionToFile(s, *path);
}

inline void pasteFromFileCommand(AppState& s)
{
    const auto path = openFilePicker("Paste From", {{"Pictures", "*.png;*.jpg;*.jpeg;*.bmp;*.gif;*.tif;*.tiff;*.litepaint"}}, s.lastFolder);
    if (path)
        pasteFromFile(s, *path);
}
