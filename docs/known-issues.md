# Known issues

What is known to be wrong or missing. Failures found by the lists in [manual-tests.md](manual-tests.md) are
written here too. Design choices that are not bugs are in [decisions.md](decisions.md).

## Windows: file names with any non-ASCII letter

**What.** `io/image_file.hpp` and `io/atomic_file.hpp` take the path as a UTF-8 `std::string` (liteui's
pickers, drops and now the command line all give UTF-8) and hand it to `std::filesystem` and `std::ifstream`.
On MSVC a narrow string is read in the ANSI code page, so UTF-8 bytes become other characters (the two
bytes of `ó` become `Ã³` on a Western Windows) and the path names a file that is not there: the open or the
save fails with *The file cannot be read*. Any non-ASCII letter does it, in the file name or in a folder on
the way (a user folder called `José`). ASCII paths always work.

**Where it shows.** Open, a drop, the recent list, *Open with* and `litepaint "file"`, and Save. It is the
same bug in all of them, found while adding *Open with* (decisions.md D26). Not reproduced: it was found by
reading, since no Windows machine was at hand.

**Fix.** One function that turns a UTF-8 `std::string` into a `std::filesystem::path` (`std::u8string`
through `std::filesystem::path(const char8_t*)` in C++20 and later) and its use at every place in `io/` that
opens, sizes, renames or removes a file; then a test with a non-ASCII name on every platform. The settings
and recovery folders come from `%APPDATA%` as narrow strings and are consistent with themselves.

## Not built yet (from the plan)

- Paint's nine brushes (Phase 3 step 6) and the textured outline and fill styles of shapes (Phase 4 step 3).
- The corner radius of the rounded rectangle, resize cursors on handles, and Line with end handles.
- Phase 10: fill and the big resizes on a worker with a Cancel button; the F1 shortcut list; arrow-key
  nudging of a selection; a pen's eraser end; two-finger pan and pinch zoom.
- A *User guide* entry in the Help menu, and a link you can click in the About dialog: liteui has no way to
  open a browser or a file.
- The Linux icon is the 1254 x 1254 PNG installed under `hicolor/256x256`; a desktop may scale it badly or
  skip it. A 256 x 256 copy (and a 48 x 48 one) would be the right fix.
- GIF and TIFF transparency, and drawing with a partly transparent color.
