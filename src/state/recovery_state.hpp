#pragma once
#include <vector>
#include "io/recovery_folder.hpp"

// What crash recovery has in hand at the moment. A plain value: AppState keeps one (`recovery`), the
// functions of state/recovery_commands.hpp change it and state/autosave.hpp reads it.
struct RecoveryState
{
    // The autosaved pictures of runs that did not end well, newest first; the first is the one the
    // "Recover?" dialog asks about. Empty when nothing is on offer. Open Overlay::Recover exactly while
    // this is not empty.
    std::vector<recoveryfile::Set> offered;

    // Sets whose picture was recovered into the open document. Their files stay until this run's own
    // autosave holds the same picture (or the document is saved or closed), so a second crash right after
    // recovering loses nothing. AutoSave removes them.
    std::vector<recoveryfile::Set> inherited;

    bool offering() const { return !offered.empty(); }
};
