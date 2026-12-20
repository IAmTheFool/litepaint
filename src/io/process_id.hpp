#pragma once
#include <cstdint>

// Which process this is, and whether another one still runs: how a leftover autosave tells "the program that
// wrote me crashed" from "it is another window of LitePaint, still working" (io/recovery_folder.hpp).
// The two functions are in process_id.cpp because they need the operating system's own header.
namespace procid
{
// The id of this process.
std::uint32_t current();

// Whether a process with this id exists. A process that exists but is not ours to ask about counts as
// alive. An id is reused after a while (and after a reboot), so "alive" alone proves nothing: the caller
// also looks at how recently the owner said it was working.
bool alive(std::uint32_t pid);
} // namespace procid
