# Testing

How Paint's unit tests are organized, how to run them, what each case checks, and what is not covered. For what the tested code does, see [headers.md](headers.md); for how the tests are wired into the build, see the `CMakeLists.txt` entry there. Whatever the unit tests cannot reach (everything under `src/ui/`) is checked by hand with `docs/manual-tests.md`.

## Contents

- [What is and is not tested](#what-is-and-is-not-tested)
- [Running the tests](#running-the-tests)
- [How the tests are organized](#how-the-tests-are-organized)
- [Writing a test](#writing-a-test)
- [Test files](#test-files)
- [Cases by file](#cases-by-file)
- [Not covered](#not-covered)

---

## What is and is not tested

The tests cover `core/`, `io/` and `state/`. None of those include `liteui.hpp`, so the test program never opens a window and never links liteui. It links `litepaint_core` and Catch2 only.

The `src/ui/` headers, `app/app.hpp` and `main.cpp` have no unit tests. They are checked by compiling them against `liteui.hpp` and by running the app. This is why logic that can be tested is kept out of the UI: `Viewport` (zoom, scroll, scrollbar and drag math), the tools, the color picker maths, the status text, the unsaved-changes tracking and the file commands' state logic all live in `core/` or `AppState` and are tested through plain function calls, while the panels only forward events to them and show what they return.

363 cases in 20 files. A case carries one or more tags; a case that exercises two domains (a tool and the brush, say) carries both, so the counts below add up to more than 363.

| Tag | Cases | Files | Covers |
|---|---|---|---|
| `drawing` | 20 | `drawing.inc` | `Drawing`, `Stroke` (strokes, undo/redo, `addStroke`), and the changed region |
| `changed` | 11 | `drawing.inc` | `Drawing::takeChanged()`, `ChangedRegion`, `pointsBounds`: where the picture changed, for the retained canvas |
| `history` | 23 | `history.inc` | `History` and its commands through `Drawing`: undoable Clear and page size, step order, the step limit, fresh history on New/Open, `AppState::undo()/redo()` |
| `erase` | 3 | `history.inc` | `StrokeMode::Erase` strokes through draw, undo and redo, and the mode numbers |
| `notice` | 1 | `drawing.inc` | `Notice` |
| `state` | 15 | `state.inc` | the parts of `AppState` alone: `DocumentSession`, `PendingAction`, `UiState`, `ToolState`, and how they fit |
| `overlays` | 16 | `overlays.inc` | which popups and dialogs are open, priority, the "Save changes?" question as an overlay, Escape |
| `layering` | 3 | `layering.inc` | the include rules between `core`, `io`, `state`, `ui` and `app`, and the 300-line limit, checked on the source files |
| `size` | 1 | `layering.inc` | no file under `src/` is longer than 300 lines |
| `brush` | 19 | `brush.inc`, `drawing.inc` | `Brush` (width, opacity, stepping), the slider maths, `kPalette`, `kBrushSizes` |
| `viewport` | 28 | `viewport.inc`, `view_geometry.inc`, `page.inc` | `Viewport`, including `setDocSize`, and the scrollbar geometry |
| `geometry` | 12 | `view_geometry.inc` | `computeViewGeometry` and `scrollbarThumb` on their own |
| `io` | 55 | `litepaint_file.inc`, `litepaint_robust.inc`, `page.inc` | `litepaint::write/read/save/load` (all three versions, stroke modes), `baseName`, damaged and hostile files, locales |
| `robust` | 25 | `litepaint_robust.inc` | the reader against cut-off, damaged, hostile and unusual files; the writer and reader under other locales; write/read round trips |
| `textnum` | 12 | `text_numbers.inc` | `io/text_numbers.hpp`: strict numbers and tokens, and writing without a locale |
| `app` | 54 | `app_state.inc`, `page.inc`, `tools.inc`, `shapes.inc`, `hsv.inc`, `brush.inc`, `history.inc`, `state.inc`, `overlays.inc` | `AppState` |
| `dirty` | 26 | `app_state.inc`, `state.inc`, `overlays.inc` | unsaved changes and `guard()` |
| `status` | 11 | `app_state.inc`, `state.inc` | hover, `cursorText`, `zoomText`, `statusText` (free functions of `state/status_text.hpp`) |
| `path` | 10 | `app_state.inc`, `state.inc` | the remembered path, Save and Save As |
| `tools` | 34 | `tools.inc`, `hsv.inc`, `brush.inc`, `state.inc` | the `Tool` interface, `PenTool`, `EraserTool`, `HandTool`, `ToolSet`, `kAllTools` |
| `registry` | 7 | `tools.inc` | the tool table (`kToolInfos`), `toolName` / `toolKey`, and what `ToolSet` builds from it |
| `shapes` | 24 | `shapes.inc`, `brush.inc` | `shape::` geometry, `ShapeTool`, `LineTool`, `RectTool`, `EllipseTool` |
| `color` | 21 | `hsv.inc` | `Hsv`, `toHex`/`parseHex`, `ColorPicker`, `RecentColors` |
| `smoothing` | 12 | `smoothing.inc` | `smoothPath` |
| `page` | 26 | `page.inc` | `parsePageSize`, the presets, `Drawing` page size, `Viewport::setDocSize`, file format v2, New document |
| `workers` | 24 | `workers.inc`, `file_jobs.inc` | `WorkerPool` and the background save and open jobs (see [Workers and background file jobs](#workers-and-background-file-jobs-workersinc-file_jobsinc)) |
| `file_jobs` | 18 | `file_jobs.inc` | `saveFileAsync`, `openFileAsync`, `openDroppedAsync` and how they meet the document |
| `stress` | 1 | `workers.inc` | many jobs from several threads |
| `ports` | 8 | `ports.inc` | `RasterImage`, the null codec and clipboard, `Ports` and installing a port |

---

## Running the tests

With the presets (see `CMakePresets.json`). The Windows presets must be run from a shell where `cl.exe` is on `PATH` (an x64 Native Tools or Developer prompt):

```
cmake --preset gcc-debug
cmake --build --preset gcc-debug
ctest --preset gcc-debug
```

Use `msvc-debug` instead of `gcc-debug` on Windows; the `-release` presets work the same way. Tests are on by default (`LITEPAINT_TESTS` is ON). When Catch2 v3 is not installed, the configure step downloads v3.8.1, which needs `git` and network access once.

**Through CTest.** Every Catch2 case is registered as its own CTest test named `litepaint_<case name>`, each with a 120-second timeout, and every case's tags become CTest labels:

```
ctest -N                        list the registered tests
ctest -L color                  one tag: drawing, changed, notice, brush, viewport, io, app, dirty,
                                status, path, tools, shapes, color, smoothing, page, workers, ports
ctest -L "tools|shapes"         several tags
ctest -R "undo"                 by name: matches "Drawing undo and redo" and
                                "Drawing cannot undo while a stroke is open"
ctest -R "^litepaint_Drawing"   every case whose name starts with "Drawing"
```

The test presets make `ctest` fail when no tests are found (for example in a build configured with `LITEPAINT_TESTS=OFF`) and print the output of failing tests.

**Directly.** The executable is `litepaint_test` (`litepaint_test.exe` on Windows) in the preset's build directory, for example `build/debug/`. It takes Catch2's own command line:

```
litepaint_test                          run everything
litepaint_test "[shapes]"               one tag
litepaint_test "[tools],[shapes]"       either tag
litepaint_test "Drawing undo and redo"  one case by exact name
litepaint_test --list-tests             names and tags
litepaint_test -s                       also print passing assertions
```

**Sanitizers.** Configure with `-DLITEPAINT_SANITIZE=ON`, or use the `gcc-debug-asan` / `msvc-debug-asan` presets, to build the tests with AddressSanitizer (and UBSan on GCC and Clang). CI runs `gcc-debug-asan`. All the cases pass under it.

**Warnings.** The tests are built with the same strict warnings as the app (`LITEPAINT_WARNINGS`, on by default), and with `-Werror` under the `gcc-release-strict` preset, so a conversion or a copy in a test fails CI like one in the app. See "Checks" in [architecture.md](architecture.md).

---

## How the tests are organized

All tests are one translation unit. `tests/litepainttests.cpp` includes Catch2, the headers under test, and a small helper, and then `#include`s every `tests/cases/*.inc`. The `.inc` files are not compiled on their own; CMake lists them in the executable only so IDEs show them, in a "cases" group.

Consequences of the single translation unit:
- A case file has no `#include`s of its own. Whatever it uses must be included at the top of `litepainttests.cpp`.
- The helper `near` and any helper in an anonymous namespace inside an `.inc` are visible to every `.inc` included after it, so helper names must be unique across all case files. Two files rely on that today: `page.inc` uses `drawOneStroke` from `app_state.inc`, so **`app_state.inc` must stay included before `page.inc`**.
- Case names must be unique across all files. Catch2 rejects duplicates, and the name becomes the CTest name.
- Cases are independent of each other and of order: each builds its own `Drawing`, `Viewport`, `ToolSet` or `AppState` from scratch. CTest runs each case in its own process, possibly in parallel.

Cases use `REQUIRE` and `REQUIRE_FALSE`, so a case stops at its first failed assertion. Floating-point results that come out of arithmetic are compared with `near`; exact `==` is used for values that are exact by construction (constants, clamp results, the shape tools' table-based directions, numbers written by the file format, which read back bit for bit).

Tests that touch the disk write to `std::filesystem::temp_directory_path()` under a file name unique to that case, and delete the file at the end. Since `REQUIRE` aborts the case, a failure before the cleanup line leaves the file behind in the temp folder; the next run overwrites it.

---

## Writing a test

1. Pick the file for the domain (or create `tests/cases/<domain>.inc`, one file per domain). In a new file, start with a one-line comment saying what it covers.
2. Add `#include "cases/<domain>.inc"` to `tests/litepainttests.cpp`, after the existing ones. Nothing changes in `CMakeLists.txt`.
3. If the code under test comes from a header that `litepainttests.cpp` does not include yet, add that include at the top. The header must be no-UI: a test that pulls in `liteui.hpp` would break the "no window, no liteui" rule. If the logic you want to test is stuck inside a UI class, move it into `core/` (or `AppState`) first.
4. Write the case: `TEST_CASE("<Subject> <what it does>", "[tag]")`. Start the name with the thing under test (`Drawing …`, `Viewport …`, `litepaint …`), use the domain's tag (add a second tag only when the case really exercises two domains), and keep the name unique.
5. Compare computed floats with `near(a, b)` (default tolerance 0.01; pass a third argument for another one). Do not assert on a value that sits exactly on a rounding tie (for example 52.5 percent): float arithmetic can land on either side.
6. For files, use a temp path with a name no other case uses, and remove the file at the end.
7. Drive tools the way the canvas does: build a `ToolContext{drawing, brush, pxScale}` per event and call `pointerDown`, `pointerMove`, `pointerUp` (see `ToolRig` and `ShapeRig`).
8. Add the case to the tables below.

---

## Test files

### `tests/litepainttests.cpp`
The single translation unit of the unit tests.

**Includes:** `<catch2/catch_test_macros.hpp>`; std `<algorithm>`, `<array>`, `<atomic>`, `<bit>`, `<chrono>`, `<cmath>`, `<cstdint>`, `<filesystem>`, `<fstream>`, `<iterator>`, `<limits>`, `<locale>`, `<map>`, `<memory>`, `<random>`, `<set>`, `<sstream>`, `<string>`, `<thread>`, `<type_traits>`, `<typeinfo>`; project headers `state/app_state.hpp`, `state/background_state.hpp`, `state/file_jobs.hpp`, `state/document_session.hpp`, `state/overlays.hpp`, `state/pending_action.hpp`, `state/status_text.hpp`, `state/tool_state.hpp`, `state/ui_state.hpp`, `core/brush/brush.hpp`, `core/color/color_picker.hpp`, `core/color/hsv.hpp`, `core/color/recent_colors.hpp`, `core/document/changed_region.hpp`, `core/document/drawing.hpp`, `core/document/history.hpp`, `core/document/page_size.hpp`, `core/document/stroke.hpp`, `core/geometry/smoothing.hpp`, `core/notice/notice.hpp`, every header under `core/tools/`, `core/viewport/view_geometry.hpp`, `core/viewport/viewport.hpp`, `io/file_name.hpp`, `io/litepaint_file.hpp`, `io/text_numbers.hpp`, `workers/worker_pool.hpp`, and for the ports `<span>`, `state/ports.hpp`, `core/clipboard/clipboard_port.hpp`, `core/image/image_codec.hpp`, `core/image/raster_image.hpp`. Then, in this order, `cases/drawing.inc`, `cases/history.inc`, `cases/viewport.inc`, `cases/view_geometry.inc`, `cases/text_numbers.inc`, `cases/litepaint_file.inc`, `cases/litepaint_robust.inc`, `cases/app_state.inc`, `cases/state.inc`, `cases/overlays.inc`, `cases/layering.inc`, `cases/tools.inc`, `cases/shapes.inc`, `cases/hsv.inc`, `cases/brush.inc`, `cases/smoothing.inc`, `cases/page.inc`, `cases/workers.inc`, `cases/file_jobs.inc`, `cases/ports.inc`. The order matters only where a file uses another's helper (see above).

**Functions**

**`bool near(float a, float b, float eps = 0.01f)`** (anonymous namespace): returns `|a − b| <= eps`. The cases use it instead of exact float comparison wherever arithmetic is involved.

---

## Cases by file

### `tests/cases/drawing.inc`
`Drawing` (including the changed region), `Notice` and `Brush`'s presets. Headers: `core/document/drawing.hpp`, `core/document/changed_region.hpp`, `core/notice/notice.hpp`, `core/brush/brush.hpp`.

| Case | Tag | What it checks |
|---|---|---|
| Drawing starts a stroke and extends it | `drawing` | after `beginStroke` a stroke is open and there is one stroke; `extendStroke` returns true; after `endStroke` the stroke is closed and holds 2 points, with the given second x, color and width |
| Drawing skips points closer than minDist | `drawing` | a point 0.5 from the last is rejected with `minDist` 1; a point 2 away is accepted; the stroke has 2 points |
| Drawing ignores extend without an open stroke | `drawing` | `extendStroke` returns false on an empty drawing and again after the only stroke was ended |
| Drawing undo and redo | `drawing` | with 3 strokes, two undos leave 1 and `canRedo()` is true; redo brings back 2, and the restored stroke is the same one (first point x == 1) |
| Drawing: a new stroke discards redo history | `drawing` | after undo `canRedo()` is true; starting and ending a new stroke makes `canRedo()` and `redo()` false |
| Drawing cannot undo while a stroke is open | `drawing` | `canUndo()` and `undo()` are false while open; `canUndo()` is true after `endStroke` |
| Drawing clear empties the page as one undo step | `drawing` | after strokes, an undo and another stroke, `clear()` leaves no strokes, `canUndo()` is true, `canRedo()` is false (the redo history was discarded), and `undo()` brings the stroke back |
| Drawing revision changes on every edit | `drawing` | the revision changes on `beginStroke`, on an accepted `extendStroke`, and on `undo`; it does not change when `extendStroke` skips a point |
| Notice shows text until it expires | `notice` | a new notice is empty; `set("hello", 60 s)` shows `hello`; `set("gone", 0 s)` is empty at once |
| Brush defaults and presets | `brush` | default width is 4.0; `kPalette` has 10 entries; some `kBrushSizes` entry has the default width, so the initially selected size has a button |
| Drawing addStroke adds a finished stroke as one undo step | `drawing` | after an undo (redo available), `addStroke` bumps the revision, adds 1 stroke with its points, color and width, leaves no stroke open, discards the redo history, and one `undo` removes it |
| Drawing reports nothing changed before any edit | `drawing`, `changed` | a fresh drawing's `takeChanged()` has neither `any()` nor `all()` |
| Drawing: a new stroke reports its box grown by half the width | `drawing`, `changed` | `beginStroke({10, 20}, ..., 4)` reports a box, not "all", of exactly (8, 18) to (12, 22) |
| Drawing: takeChanged forgets what it returned | `drawing`, `changed` | a second read is empty |
| Drawing: extending a stroke reports only its last three points | `drawing`, `changed` | after points at x 0, 100, 200, adding (300, 10) reports x 99 to 301 and y -1 to 11: the first point (x 0) is not in the box |
| Drawing: a skipped point changes nothing | `drawing`, `changed` | an `extendStroke` rejected for being too close leaves `takeChanged()` empty |
| Drawing: changes between two reads merge into one box | `drawing`, `changed` | two strokes begun before one read give the union (-1, -1) to (51, 61), not "all" |
| Drawing: addStroke reports the box of the whole stroke | `drawing`, `changed` | a 2-point stroke of width 6 reports (2, 2) to (28, 48) |
| Drawing: undo, redo, clear, size and replacing the document report all | `drawing`, `changed` | each of `undo`, `redo`, `clear`, `setSize`, `setStrokes`, `setDocument` and `reset` gives `all()` |
| Drawing: a no-op size change and clearing an empty page report nothing | `drawing`, `changed` | `setSize` to the current size and `clear` on an empty page leave `any()` false |
| Drawing: once all is reported a later box does not narrow it | `drawing`, `changed` | after `reset`, a `beginStroke` still reads as `all()` |
| pointsBounds covers the points from `first` and nothing before | `drawing`, `changed` | from index 1 of three points, with margin 1, the box ignores the first point (-100, -100); `first` equal to the size, and an empty list, give no box |

### `tests/cases/history.inc`
`History` and its commands, seen through `Drawing`; `StrokeMode::Erase`; `AppState::undo()` / `redo()`. Headers: `core/document/history.hpp`, `core/document/stroke.hpp`, `core/document/drawing.hpp`, `state/app_state.hpp`. Defines the helper `dot(x, mode)` (a one-point stroke) in an anonymous namespace.

| Case | Tag | What it checks |
|---|---|---|
| Drawing clear can be undone and redone, and keeps the stroke order | `history` | 3 strokes, `clear()`, `undo()` brings back all 3 in order, `redo()` clears again |
| Drawing clear on an empty page is not an edit | `history` | no revision change and nothing to undo |
| Drawing clear in the middle of a stroke takes the whole stroke with it | `history` | the open stroke is closed and cleared, later `extendStroke` adds nothing; `undo()` brings back the half-drawn stroke whole, and a second `undo()` removes it (its own step under the Clear) |
| Drawing setSize can be undone and redone, and keeps the strokes | `history` | the old size comes back on `undo()`, the new one on `redo()`, the stroke stays |
| Drawing setSize to the same size is not an edit | `history` | nothing to undo |
| Drawing setSize records its own step even when sizes are clamped | `history` | `setSize(100000, 0)` clamps to 8192 x 1, and `undo()` returns to the real old size |
| Drawing undoes a mix of edits in reverse order | `history` | live stroke, `addStroke`, resize, clear: four undos in reverse order and four redos forward |
| Drawing: any new edit discards the redo history | `history` | after an undo, `setSize` and `clear` each make `canRedo()` false |
| Drawing: a stroke that is still open is not undoable and blocks redo | `history` | `canUndo()` and `canRedo()` are false while open; after `endStroke` only `canUndo()` |
| Drawing endStroke without an open stroke records nothing | `history` | extra `endStroke` calls (the pen's `pointerUp` after a Clear) add no step |
| Drawing revision changes on clear, resize, undo and redo | `history` | each changes `revision()` |
| Drawing setStrokes and setDocument start a fresh history | `history` | neither undo nor redo is possible afterwards |
| Drawing replacing the document while a stroke is open closes it | `history` | no open stroke, no history, no strokes |
| History keeps at most kMaxSteps undo steps and drops the oldest | `history` | `kMaxSteps + 25` commands leave `kMaxSteps` steps; undoing all of them leaves the 25 oldest strokes on the page |
| Drawing keeps working past the history limit | `history` | `kMaxSteps + 5` strokes: exactly `kMaxSteps` undos succeed and 5 strokes remain |
| Drawing owns its history, so it moves but does not copy | `history` | `static_assert`s: not copy-constructible, nothrow move-constructible; a moved-to drawing keeps its history |
| A stroke is a normal stroke unless it says otherwise | `history` `erase` | strokes from `beginStroke` and `addStroke` have mode `Normal` |
| An erase stroke keeps its mode through draw, undo and redo | `history` `erase` | also through Clear and its undo |
| The StrokeMode numbers are the file format's | `history` `erase` | `Normal` is 0 and `Erase` is 1 |
| AppState undo and redo re-sync the viewport after a resize | `history` `app` | `viewport.docW()/docH()` follow the page back and forth |
| AppState undo and redo say whether they did anything | `history` `app` | false on an empty history, true after an edit |
| AppState: undoing Clear makes the document differ from the saved one again | `history` `app` | dirty after Clear and still dirty after undoing it (revisions only grow) |
| AppState: Open and New start a fresh history | `history` `app` | after Open nothing can be undone; an edit made after opening can; New resets again |

### `tests/cases/state.inc`
The parts `AppState` is made of, each used alone. Headers: `state/document_session.hpp`, `state/pending_action.hpp`, `state/ui_state.hpp`, `state/tool_state.hpp`. Defines the helpers `addDot(session, x)` and `stateTempFile(name)` in an anonymous namespace.

| Case | Tag | What it checks |
|---|---|---|
| DocumentSession starts clean and Untitled | `state` `dirty` | title `Untitled`, no path, not dirty |
| DocumentSession is dirty after an edit until markSaved | `state` `dirty` | an edit and a `clear()` make it dirty, `markSaved()` makes it clean |
| DocumentSession resetDocument gives a clean, nameless page of the size | `state` | no strokes or history, the size, `Untitled`, no path, clean |
| DocumentSession saveTo and loadFrom round trip, and name the document | `state` `path` | the file's base name and path are set, both sides clean, the loaded document has a fresh history |
| DocumentSession: a failed load or save changes nothing | `state` `path` | strokes, title, path and saved revision stay; it is still dirty |
| PendingAction runs the action at once when nothing needs asking | `state` `dirty` | ran once, not waiting |
| PendingAction holds the action until proceed, then runs it once | `state` `dirty` | waiting; `proceed()` runs it once; a second `proceed()` does nothing |
| PendingAction cancel drops the action | `state` `dirty` | not waiting, and `proceed()` runs nothing |
| PendingAction: the newest request replaces one that is waiting | `state` `dirty` | only the second action runs |
| PendingAction: the action may ask again while it runs | `state` `dirty` | the new question is waiting after `proceed()`, not lost |
| UiState counts how often each dialog was opened | `state` | `openOverlay` / `closeOverlay` and `overlays().isOpen/openings` for the picker and the New dialog; closing does not count |
| UiState remembers the hover position until it is cleared | `state` `status` | `hoverX()`, `hoverY()`, `hoverValid()` |
| ToolState starts on the pen and currentTool follows activeTool | `state` `tools` | the pen first, then the eraser's object |
| AppState is the document, tool and ui parts side by side | `state` | `static_assert`s on the base classes; a part used through its own reference is the same object |
| AppState file operations tell the user and re-fit the view, the session does not | `state` `app` | `saveFile` and `openFile` set the notice and the viewport's size; a bare `DocumentSession` loads the same file with neither |

### `tests/cases/overlays.inc`
`Overlays` and `Overlay` (`state/overlays.hpp`), `UiState::openOverlay/closeOverlay`, and through `AppState` the "Save changes?" question as an overlay and `dismissTopOverlay()` (Escape). Defines the helper `makeDirty(state)` in an anonymous namespace.

| Case | Tag | What it checks |
|---|---|---|
| Overlay order is the priority: later is shown over earlier | `overlays` | `ColorPicker < NewDialog < ConfirmSave`, three overlays |
| Overlays start with nothing open | `overlays` | no overlay open, no top, no dialog, every opening count 0 |
| Overlays open and close independently and count every opening | `overlays` | opening twice counts twice, closing does not count, closing a closed one is harmless |
| Overlays: the one with the highest priority is on top | `overlays` | `top()` follows the opens and closes, and the one underneath shows again |
| Overlays: a popup alone is not a dialog, the New dialog is | `overlays` | `dialogOpen()` is false with only the picker open |
| Overlays: ConfirmSave cannot be opened or closed by hand | `overlays` | `openOverlay` / `closeOverlay` ignore it; only a waiting action opens it |
| AppState: a guarded action that has to ask opens ConfirmSave | `overlays` `dirty` | open, on top, counted once, `dialogOpen()` |
| AppState: a guarded action with nothing to lose opens no overlay | `overlays` `dirty` | the action ran, nothing open |
| AppState: proceed and cancelPending close ConfirmSave | `overlays` `dirty` | proceed runs the action, cancel does not; both close it |
| AppState: a newer question replaces the waiting one without reopening | `overlays` `dirty` | still open, opened once, only the second action runs |
| AppState: an action that asks again keeps ConfirmSave open | `overlays` `dirty` | after the first `proceed()` the new question is open |
| AppState: ConfirmSave is open exactly when a question waits | `overlays` `dirty` | `askingToSave() == isOpen(ConfirmSave)` after every step of a mixed sequence |
| AppState: closing the window over the New dialog stacks the question on top | `overlays` `dirty` | both open, the question on top; after the answer the dialog is still open and on top |
| dismissTopOverlay does nothing when no overlay is open | `overlays` | returns false |
| dismissTopOverlay closes the color picker | `overlays` | returns true, then false |
| dismissTopOverlay closes one overlay at a time, the top first | `overlays` | question (as Cancel, the action does not run), then the dialog, then the picker |

### `tests/cases/layering.inc`
The include rules of `architecture.md` rule 1, checked on the source files themselves (the path to `src/` comes from `__FILE__`; the case skips itself if `src/` is not next to `tests/`). Defines `layerMayInclude`, `layerMayUseLiteui`, `sourceRoot` and `layeringViolations` in an anonymous namespace.

| Case | Tag | What it checks |
|---|---|---|
| Layering: the checker flags what a layer may not include | `layering` | on small texts: `core` including `io` or `liteui.hpp`, `state` including `ui` or `app`, `ui` including `app` are flagged; the allowed ones are not |
| Layering: every source file includes only what its layer may | `layering` | every `.hpp` and `.cpp` under `core`, `io`, `state`, `ui` and `app` includes only layers at or below its own; `liteui.hpp` only from `ui` and `app`. It also checks that each layer was found and has files, so it cannot pass by scanning nothing. A failure lists each offending include |
| Source size: no file under `src/` is longer than 300 lines | `layering` `size` | every `.hpp` and `.cpp` under `src/` has at most 300 lines (counted by newlines). It also checks that it found more than 50 files. A failure lists each file and its length |

### `tests/cases/viewport.inc`
`Viewport`. All cases build `Viewport(kPageW, kPageH)`. Header: `core/viewport/viewport.hpp`.

| Case | Tag | What it checks |
|---|---|---|
| Viewport fit shrinks the page to the view | `viewport` | the first `setViewSize(1000, 700)` runs the pending fit: zoom is `(700 − 2 x kViewMargin) / kPageH` (the height is the tighter axis, tolerance 0.001) and no scrollbar shows |
| Viewport fit never enlarges past 100% | `viewport` | a 5000 x 5000 view gives zoom exactly 1.0 |
| Viewport centers the page on an axis that fits | `viewport` | in a 5000 x 5000 view `offX` is half the spare width, `maxX` is 0, and `toDoc` of the page's top-left corner is (0, 0) |
| Viewport zoomAbout keeps the anchored document point fixed | `viewport` | the document point under (100, 80) is the same before and after zooming to 2.0 (tolerance 0.01); then a zoom-out step about (300, 200), from 0.7 to 0.9, keeps that point's document position (tolerance 0.05) |
| Viewport zoom is clamped | `viewport` | 1000 gives exactly `kMaxZoom`; 0.00001 gives exactly `kMinZoom` |
| Viewport wheel: notch steps, +dy zooms out | `viewport` | from zoom 1, `dy` −1 multiplies by `kWheelZoomStep`; `dy` +1 divides back; `dy` 0 leaves the revision unchanged. Notched wheel only |
| Viewport pan moves the scroll against the pointer and stays clamped | `viewport` | at zoom 4 both bars show; dragging the pointer left/up by (30, 20) grows the scroll by that much (capped at the maximum); far right/down clamps the scroll to 0; far left/up clamps it to `maxX`/`maxY`; `endDrag` returns to `None`; zooming out afterwards keeps the scroll within the new maximum |
| Viewport scrollbar: track click pages, thumb click starts a drag | `viewport` | a press on the page is not consumed; a press on the vertical track below the thumb is consumed, starts no drag and scrolls one page (`availH`); a press on the thumb starts a `VThumb` drag and moving down 50 scrolls further. Vertical bar only |
| Viewport thumb is at least the minimum length | `viewport` | at `kMaxZoom` both thumbs are at least `kMinThumbLen` long |
| Viewport dpr: pending fit runs once the scale is known | `viewport` | with `setDpr(2)` called before the first `setViewSize(1000, 700)`, the pending fit runs at dpr 2: zoom is exactly 1.0 and `pxScale()` is 0.5. This is the paint-before-layout order only |
| Viewport dpr change keeps the scrolled point | `viewport` | after scrolling at dpr 1, `setDpr(2)` halves `scrollX` (tolerance 0.5) |
| Viewport revision changes on every state change | `viewport` | the revision changes on the first `setViewSize` and on `zoomAboutCenter`; the same `setViewSize` again, with no fit pending, leaves it unchanged |

### `tests/cases/view_geometry.inc`
`computeViewGeometry` and `scrollbarThumb` (`core/viewport/view_geometry.hpp`) on their own, without a `Viewport`. Uses the helper `near` from an earlier `.inc`.

| Case | Tag | What it checks |
|---|---|---|
| computeViewGeometry: a page that fits has no bars and is centered | `viewport` `geometry` | content size, no bars, the offsets are half the spare room, nothing scrolls |
| computeViewGeometry: an axis that overflows scrolls and is not centered | `viewport` `geometry` | a wide page gets a horizontal bar that takes `kScrollbarSize` of the height; the other axis stays centered |
| computeViewGeometry: a bar can make the other bar necessary | `viewport` `geometry` | a page that just fits the height still gets both bars once the horizontal one takes space (the second pass) |
| computeViewGeometry: half a pixel of slack stops a bar appearing from rounding | `viewport` `geometry` | exactly fitting and 0.4 over: no bar; 0.6 over: a bar |
| computeViewGeometry: pxScale scales the page, not the margin | `viewport` `geometry` | at 0.5 and 2.0 the content is the scaled page plus two margins |
| computeViewGeometry: an empty or tiny view gives sizes of zero, never negative or NaN | `viewport` `geometry` | views of 0 x 0, 5 x 5, 0 x 300 and 300 x 1: every size is finite, at least 0, and no larger than the view |
| computeViewGeometry: the visible area plus what scrolls is always the content | `viewport` `geometry` | over scales and widths: `availW + maxX` is `max(cw, availW)`, and an axis is centered or scrolling, never both |
| Viewport geometry is computeViewGeometry of its own state | `viewport` `geometry` | after a dpr, a view size and a zoom, `Viewport::geometry()` equals the function on the viewport's own values |
| scrollbarThumb: the thumb is proportional to what is visible | `viewport` `geometry` | half the content visible gives half the track |
| scrollbarThumb: the thumb moves from the start to the end of the track | `viewport` `geometry` | at 0 it is at the start, in the middle it is centered, at the maximum it is flush with the end |
| scrollbarThumb: never shorter than kMinThumbLen, never longer than the track | `viewport` `geometry` | huge content, content smaller than the track, a track shorter than the minimum |
| scrollbarThumb: nothing to scroll puts the thumb at the start | `viewport` `geometry` | `maxScroll` 0 gives position 0 and the full track; an empty track gives 0, not NaN |

### `tests/cases/text_numbers.inc`
`textnum::TokenReader` and the `put*` functions. Defines, in an anonymous namespace, two locales that would break the iostream operators (`TnCommaDecimal`, `TnGrouping`) and the helpers `tnTokens`, `tnInt`, `tnSize` and `tnFloat`.

| Case | Tag | What it checks |
|---|---|---|
| TokenReader splits on every kind of ASCII whitespace and skips runs | `textnum` | space, tab, LF, CRLF, VT, FF |
| TokenReader has no token in an empty or blank input | `textnum` | `next()` is false |
| TokenReader does not treat a non-ASCII space or a NUL as whitespace | `textnum` | NBSP and NUL stay inside the word |
| TokenReader readInt takes whole, plain integers only | `textnum` | `0`, `-5`, the `int` limits and `007` are read; `+5`, `0x10`, `12abc`, `5.0`, `1e2`, `-`, `--5`, overflow, Arabic-Indic digits and an empty input are not |
| TokenReader readSize takes whole, unsigned integers only | `textnum` | `0` and the largest `size_t` are read; a sign, `0x1`, `1.0`, `1e2`, overflow and `12abc` are not |
| TokenReader readFloat takes whole, finite numbers only | `textnum` | `-0` keeps its sign, a denormal and `3.4e38` are read; `nan`, `inf`, `infinity`, `1e999`, `1,5`, `0x1p3`, `+1.5`, `1.5f` and `1.5.2` are not |
| TokenReader refuses a token longer than kMaxTokenLength | `textnum` | 64 characters are fine, 65 and a ten-million-character word are refused |
| TokenReader says whether the last token was followed by whitespace | `textnum` | `lastTokenTerminated()` for `5 6\n`, `5 6 `, `5 6\r\n`, `5 6`, `5` |
| TokenReader reads the same under any locale | `textnum` | a decimal comma and digit grouping change nothing |
| TokenReader on a stream that has already failed reads nothing | `textnum` | `next()` is false |
| textnum writes plain digits under any locale | `textnum` | `1234567 -8192 1000 1234.5` under a grouping locale, `0.25` under a decimal comma |
| textnum putFloat writes a non-finite value as 0 and every float back exactly | `textnum` | NaN and infinity give `0`; zero of both signs, denormals, the smallest and largest floats and awkward values come back with the same bits |

### `tests/cases/litepaint_file.inc`
The `.litepaint` format, version 1 reading and writing, and `baseName`. Headers: `io/litepaint_file.hpp`, `io/file_name.hpp`. The format is specified in [file-format.md](file-format.md); the "format lock" cases at the end compare against its exact text.

It defines one helper in an anonymous namespace: **`Drawing sampleDrawing()`** returns a drawing with two strokes: a one-point dot at (1.5, 2.25), red `(255, 0, 0, 255)`, width 4, and a three-point stroke (10, 10), (20, 15.5), (30, 40), color `(0, 128, 255, 200)`, width 8.

| Case | Tag | What it checks |
|---|---|---|
| litepaint round trip through a stream | `io` | `write` into a `stringstream` and `read` back: 2 strokes, the dot keeps its exact point (1.5, 2.25), the second stroke keeps 3 points, `pts[1].y` 15.5, its color and width 8 |
| litepaint rejects garbage and leaves the drawing alone | `io` | a wrong magic, a truncated stroke (3 points promised, 1 given) and an empty stream all return false, and the drawing keeps its 2 strokes and its revision |
| litepaint clamps out-of-range colors | `io` | `999 -5 300 255` is read as `(255, 0, 255, 255)` |
| litepaint save and load on disk | `io` | `save` to `paint_test_roundtrip.litepaint` in the temp folder, `load` gives 2 strokes; after the file is deleted `load` returns false |
| baseName handles both separators | `io` | a Windows path, a POSIX path and a bare name all give `pic.litepaint` |
| litepaint file round trip keeps the alpha of translucent strokes and shapes | `io` | a stroke with alpha 128 and a 5-point rectangle with alpha 13 come back with the same alpha, the same colors and 5 points |
| litepaint writes exactly the documented text | `io` | a 640 x 480 page with one 2-point stroke is written as exactly `LITEPAINT3\n640 480\n1\n0 10 20 30 255 4 2\n1.5 2\n3 4.25\n` |
| litepaint writes an empty page as just the header | `io` | a new drawing writes `LITEPAINT3\n816 1056\n0\n` |
| litepaint writes an erase stroke with mode 1 | `io` | an `Erase` stroke is written as `1 255 255 255 255 8 2` followed by its points |
| litepaint v3 round trip keeps every stroke's mode | `io` | normal, erase and normal again come back in that order with their widths and colors |
| litepaint still reads version 2: every stroke is a normal stroke | `io` | a `LITEPAINT2` file loads with page size and colors intact and every mode `Normal`, including a white stroke |
| litepaint v3 rejects a mode it does not know, or a missing one | `io` | modes 2, -1 and `x`, and a v2-style stroke line under a v3 magic, all fail and leave the drawing untouched |
| litepaint reads the documented text | `io` | the same text is read back: 640 x 480, 1 stroke, `pts[1].y` 4.25, width 4 |
| litepaint round trip is exact for awkward floats | `io` | `0.1`, `1/3`, `1234.5678`, `8191.99`, `-0.0001`, `1e-7`, `3.4e10` and a 0.7 width all read back bit for bit (`==`, not `near`) |
| litepaint writing twice gives identical bytes (open and save changes nothing) | `io` | write, read, write again: the two texts are equal |
| litepaint reads Windows line endings | `io` | a file with `\r\n` line endings reads: 320 wide, `pts[1].x` 7 |
| litepaint accepts the smallest and largest page | `io` | `1 1`, `8192 8192` and `1 8192` all read |
| litepaint refuses text after the last stroke, but not blank space | `io` | trailing words after a 0-stroke file are refused; blank lines, spaces, tabs and CRLF are fine |
| litepaint rejects non-finite numbers and leaves the drawing alone | `io` | `nan` and `inf` as a width or a coordinate all fail, and the revision is unchanged |
| litepaint clamps out-of-range colors on read | `io` | `-5 300 128 999` becomes `(0, 255, 128, 255)` |
| litepaint writes a non-finite coordinate as 0 so the file stays readable | `io` | a NaN x is written as 0 and the file reads back with the other points intact |
| litepaint save replaces an existing file and leaves no temporary file | `io` | two saves to the same path: the second contents win (2 strokes) and `<path>.tmp` does not exist |
| litepaint failed save keeps the old file and returns false | `io` | with a directory sitting at `<path>.tmp` the save returns false, and the old file still loads with its 1 stroke |
| litepaint save into a missing folder fails cleanly | `io` | `save` to a path in a folder that does not exist returns false |

### `tests/cases/litepaint_robust.inc`
The `.litepaint` reader against damaged, hostile and unusual input, and the writer and reader under other locales. The promise under test: a file is either refused with the drawing left exactly as it was, or read into a drawing that is sound (finite numbers, valid sizes and modes) and writes and reads back unchanged; a file that stops short anywhere is refused; what is written can always be read back. Defines helpers in an anonymous namespace: `rbPicture()` (a small picture with both stroke modes), `kRbV1`, `kRbV2`, `kRbV3` (that picture as each version wrote it), `rbWrite`, `rbRead`, `rbSame` (bit for bit), `rbSound`, `rbReadChecked` (reads into an open picture and checks both outcomes) and `rbTokenSpans`, and two locales (`RbCommaDecimal`, `RbGrouping`).

| Case | Tag | What it checks |
|---|---|---|
| litepaint reads each version it ever wrote | `io` `robust` | versions 1, 2 and 3 give the right strokes, colors, widths, modes and page (version 1: the default page) |
| litepaint: what each version has is fixed for good | `io` `robust` | `kOldestVersion` 1, `kCurrentVersion` 3, the feature table row by row, and that a later version only adds |
| litepaint refuses a magic word that is not exactly a known version | `io` `robust` | `LITEPAINT0`, `4`, `10`, `03`, `3x`, `+3`, `-3`, `3.0`, no number, lower case, a space, an overflowing number, a stray prefix, `3` alone and nothing |
| litepaint refuses a file cut off anywhere, in every version | `io` `robust` | every proper prefix of the version 1, 2 and 3 files, byte by byte, is refused and leaves the picture alone |
| litepaint refuses a file cut inside its last number even when that is still a number | `io` `robust` | the final newline missing, and a cut count (`10` to `1`) |
| litepaint refuses anything but blank space after the last stroke | `io` `robust` | notes, binary junk, a lone `0`, a NUL and a five-million-character word are refused; blank lines are fine; a count one too small leaves a stroke over, one too large runs out of file |
| litepaint refuses a file with its count or page line missing | `io` `robust` | the missing count turns the first stroke's mode into a count of 0: refused, where it used to open as an empty picture |
| litepaint refuses a stroke count that is not a plain unsigned integer | `io` `robust` | `-1`, `-0`, `+1`, `0x1`, `1.0`, `1e0`, empty, `abc`, `1abc`, overflow and counts far past the file |
| litepaint refuses a page size that is not a plain whole number in range | `io` `robust` | `0`, `-1`, `8193`, `100.5`, `1e2`, `+100`, `0x64`, one number, overflow; `1 1` and `8192 8192` are fine |
| litepaint refuses colors, modes and counts that are not plain integers | `io` `robust` | `1.0`, `+1`, `0x1`, `1e0`, empty, `x` and an overflowing number, in the mode, a color and the point count |
| litepaint refuses numbers that are not finite, or that no float can hold | `io` `robust` | `nan`, `inf`, `1e999`, `3.5e38`, `1,5`, `0x1p3`, `+1.5`, `1.5f` as a coordinate and as a width; `-0`, a denormal and `3.4e38` are fine |
| litepaint clamps colors that are out of range but refuses nothing else about them | `io` `robust` | `-5 300 128 1000` becomes `0 255 128 255` |
| litepaint refuses counts far larger than the file, without trying to hold them | `io` `robust` | the largest `size_t`, billions of strokes and trillions of points, and 5000 strokes that each claim 65536 points |
| litepaint refuses one endless word | `io` `robust` | five million digits as the magic, the count and a coordinate |
| litepaint reads a large drawing | `io` `robust` | a stroke of 200,000 points and 2,000 more strokes come back bit for bit |
| litepaint accepts any ASCII whitespace between numbers and reads the same picture | `io` `robust` | tabs, CRLF, and runs of blanks and blank lines |
| litepaint does not take a non-ASCII space or a NUL for whitespace | `io` `robust` | refused |
| litepaint: replacing any one token with a bad value never gives an unsound drawing | `io` `robust` | every word of each version's file replaced by each of 27 bad values (empty, signs, hex, `nan`, overflows, non-ASCII, a 100-digit word, another magic...): refused with the picture untouched, or sound; some of each |
| litepaint: removing or doubling any one token never gives an unsound drawing | `io` `robust` | the same for every word dropped and every word repeated |
| litepaint survives a few thousand random byte mutations of a real file | `io` `robust` | 4000 seeded mutations (changed, deleted, inserted and repeated bytes, cuts): over 1000 refused and over 100 accepted, always sound or untouched |
| litepaint writes the same bytes under any locale | `io` `robust` | a grouping locale and a decimal-comma locale write the same bytes as the classic one; the page line is `1056 2048` |
| litepaint reads the same bytes under any locale | `io` `robust` | the same file read through both locales |
| litepaint save and load work while the program's own locale is not the classic one | `io` `robust` | `save` and `load` through the disk with a grouping locale set as the global locale |
| litepaint: any drawing that is written is read back bit for bit | `io` `robust` | 300 seeded random drawings (page sizes, modes, colors, widths, points from awkward floats: zero of both signs, denormals, the extremes) read back identical and write identical bytes |
| litepaint refuses a file, leaves the open picture alone, and the next good file still opens | `io` `robust` | revision and strokes unchanged after a refusal; the next read works |

### `tests/cases/app_state.inc`
`AppState`: files, unsaved changes, the status bar and the remembered path. Headers: `state/app_state.hpp`, `state/status_text.hpp`.

It defines two helpers in an anonymous namespace: **`void drawOneStroke(AppState&)`** adds one closed one-point stroke (`page.inc` uses it too), and **`std::string tempLitepaint(const char* name)`** is a path for `name` in the temp folder.

| Case | Tag | What it checks |
|---|---|---|
| AppState open of a missing file fails and says so | `app` | `openFile` on a missing path returns false; the notice is `Could not open x.litepaint`; the title is still `Untitled`; the existing stroke is untouched |
| AppState save then open round trip sets the title | `app` | `saveFile` returns true, sets the title and the notice `Saved paint_test_state.litepaint`; a second `AppState` opens the file, gets the same title and 1 stroke |
| AppState dropped files | `app` | an empty list gives a non-empty notice; two missing paths give `None of the 2 dropped files could be opened`; a missing path followed by a real file opens the real one, leaving 1 stroke |
| AppState starts clean | `dirty` | `dirty()` and `askingToSave()` are false |
| AppState becomes dirty on an edit and clean on save | `dirty` | a stroke makes it dirty; `saveFile` makes it clean; another stroke makes it dirty again |
| AppState is dirty again after an undo past the save point | `dirty` | save, then undo: dirty; redo back to the same picture is **still** dirty (revisions only grow: the safe direction) |
| AppState clear and every other drawing change make it dirty | `dirty` | save, then `clear()`: dirty |
| AppState open leaves the new document clean | `dirty` | a dirty document that opens a file is clean afterwards |
| AppState failed open or save does not change the dirty state | `dirty` | a failed `openFile` and a failed `saveFile` leave it dirty |
| AppState guard runs the action at once when there is nothing to lose | `dirty` | on a clean document the action runs immediately and `askingToSave()` stays false |
| AppState guard waits for the answer when dirty | `dirty` | the action does not run, `askingToSave()` is true; `proceed()` runs it once and clears the question; a second `proceed()` runs nothing |
| AppState cancel drops the waiting action and keeps the work | `dirty` | after `cancelPending()` the question is gone, `proceed()` runs nothing, the drawing is still dirty with its stroke |
| AppState the newest guarded action replaces one still waiting | `dirty` | `guard(open)` then `guard(close)`: `proceed()` runs only the close |
| AppState save then proceed runs the waiting action | `dirty` | after `saveFile` and `proceed()` the waiting action ran and the document is clean; a new `guard` then runs at once |
| AppState dropped files are guarded | `dirty` | on a clean document a drop opens at once (2 strokes, clean); on a dirty one it waits (the 1 stroke stays), Cancel keeps it, and Don't save (`proceed`) opens the file |
| AppState has no hover until the pointer is over the canvas | `status` | `hoverValid()` is false and `cursorText()` is empty |
| AppState hover reports the document point under the pointer | `status` | at the page's top-left corner `hoverDoc().x` is 0 and the text is `0, 0`; 10.5 / 20.9 units in gives `10, 20` (rounded down) |
| AppState hover outside the page shows negative or past-the-edge numbers | `status` | 5 units left and half a unit above the page gives `-5, -1`; 900 units right gives a text starting `900, ` |
| AppState clearHover removes the position | `status` | after `setHover` the text is non-empty; after `clearHover()` it is empty |
| AppState hover position follows a zoom under a still pointer | `status` | zooming changes the text for the same screen point, and it equals `toDoc` of that point (rounded down) |
| AppState hover changes no revision, so it never repaints the canvas | `status` | 20 `setHover` calls and a `clearHover` leave the drawing, viewport and tool-preview revisions unchanged and the document clean |
| AppState zoomText is a rounded percentage | `status` | zoom 1, 0.5, 2 and 0.756 give `100%`, `50%`, `200%`, `76%` |
| AppState statusText describes the document | `status` | exactly `Untitled  -  816 x 1056 px  -  100%  -  0 strokes`; after one stroke `* Untitled  -  816 x 1056 px  -  100%  -  1 stroke`; after two `… 2 strokes` |
| AppState statusText follows a new document and the title | `status` | after `newDocument(300, 200)` it contains `300 x 200 px` and `100%`, starts with `Untitled` and has no `*` |
| AppState statusText does not contain the cursor position | `status` | the hover text is not part of the status text |
| AppState has no current path until the first save or open | `path` | `currentPath` is empty and `saveToCurrent()` returns false |
| AppState remembers the path of a successful save | `path` | `currentPath` equals the path saved to |
| AppState saveToCurrent writes to the remembered path without asking | `path` | save, draw more, `saveToCurrent()` is true and the document is clean; a fresh `AppState` opening that file sees both strokes |
| AppState remembers the path of a successful open | `path` | after `openFile` the path is set; drawing and `saveToCurrent()` writes back into the opened file (2 strokes on reopening) |
| AppState a failed save or open keeps the old path | `path` | a failed `saveFile` and a failed `openFile` leave `currentPath` as it was |
| AppState Save As to a new path changes the remembered path | `path` | saving to a second path makes it the current path and the title its base name |
| AppState a new document has no path, so Save asks where | `path` | after `newDocument` the path is empty and `saveToCurrent()` returns false (so it cannot overwrite the earlier file) |
| AppState a dropped file sets the remembered path too | `path` | `openDroppedGuarded(state, ...)` on a clean document sets `currentPath` |

### `tests/cases/tools.inc`
The `Tool` interface, `PenTool`, `EraserTool`, `HandTool`, `ToolSet`, and the tool fields of `AppState`. Headers: `core/tools/tool.hpp`, `tool_registry.hpp`, `pen_tool.hpp`, `eraser_tool.hpp`, `hand_tool.hpp`, `tool_set.hpp`, `state/app_state.hpp`.

It defines one helper in an anonymous namespace: **`struct ToolRig`** holds a `Drawing`, a `Brush`, a `pxScale` (1), a `PenTool` and a `PointerInfo`, and `down`, `move`, `up` and `cancel` build a fresh `ToolContext` for each call, the way the canvas does.

| Case | Tag | What it checks |
|---|---|---|
| PenTool draws one stroke from press, move and release | `tools` | one closed stroke of 2 points at the given positions, with the brush's color and width |
| PenTool click without moving makes a one-point stroke | `tools` | press and release at one point: a stroke with 1 point |
| PenTool spacing is in screen units, so it follows the zoom | `tools` | at `pxScale` 1 a point 1 away is skipped and one 2 away is kept; at `pxScale` 4 a point 1 away is kept |
| PenTool uses the brush as it was at press time | `tools` | changing the brush width and color after the press does not change the stroke |
| PenTool cancel keeps the stroke and closes it | `tools` | after `cancel` the stroke is closed, has its 2 points, and `canUndo()` is true |
| PenTool adds nothing after Clear in the middle of a stroke | `tools` | `clear()` between press and move: later moves add nothing and the drawing stays empty |
| PenTool can be driven through the Tool interface | `tools` | the same gesture through a `Tool&` makes 1 stroke |
| PointerInfo defaults to a left-button mouse press | `tools` | button `Left`, pressure 0.5, no modifiers, pointer id 1 |
| AppState starts with the pen and its tool | `tools` `app` | `activeTool` is `Pen` and `currentTool()` is `tools.get(ToolId::Pen)` |
| AppState tool draws into the state's drawing with the state's brush | `tools` `app` | a press and release through `currentTool()` makes 1 stroke with the state's brush width |
| EraserTool draws an erase stroke with the brush width | `tools` | with a red brush, the stroke has mode `Erase`, color `kPageColor`, width 12, 2 points, and is closed |
| EraserTool is undoable like any stroke | `tools` | `canUndo()` is true and `undo()` removes it |
| EraserTool inherits the pen's spacing and cancel | `tools` | a point 1 away is skipped, one 3 away kept; `cancel` closes the stroke |
| kPageColor is opaque white | `tools` | `kPageColor == Rgba8{255, 255, 255, 255}` |
| AppState picks the tool from activeTool | `tools` `app` | switching to the eraser and back changes `currentTool()` to the matching object |
| AppState: the eraser adds an erase stroke over a pen stroke | `tools` `app` | a pen stroke then an eraser stroke: 2 strokes, the first `Normal` in the brush color, the second `Erase` with `kPageColor` |
| kAllTools lists every tool once, with a tool for each | `tools` | `kToolCount` distinct ids, and `ToolSet::get` gives that many distinct objects |
| Tool letters are the documented ones and unique | `tools` | B, E, L, R, O, H for Pen, Eraser, Line, Rectangle, Ellipse, Hand; no two equal |
| Every tool has a name | `tools` | every name is longer than 2 characters, and `Rect` is `Rectangle` |
| Tool registry has one row per tool, in ToolId order | `tools` `registry` | `kToolInfos`, `kAllTools` and `kToolCount` agree; each row's id is its position and has a `make` |
| Tool registry: names are unique, keys are distinct capital letters | `tools` `registry` | no two tools share a name or a letter, every letter is `A` to `Z` |
| toolName and toolKey read the registry and say nothing for a non-tool | `tools` `registry` | both equal the row's fields; `ToolId::Count` gives `""` and `'\0'` |
| ToolSet makes each tool with its row's factory | `tools` `registry` | `typeid` of `get(id)` equals that of a tool made by the row's `make` (no tool class is named in the test) |
| ToolSet keeps one instance per tool, even when it is moved | `tools` `registry` | the same address on every call, and the same after `std::move`, so a `Tool&` stays valid |
| ToolSet gives the pen for a value that is not a tool | `tools` `registry` | `get(ToolId::Count)` is `get(ToolId::Pen)` |
| ToolSet previewRevision follows a gesture even after another tool is selected | `tools` `registry` | a rectangle gesture, the pen selected mid-drag: moving the rectangle still changes `previewRevision()` |
| Only the Hand tool pans the view | `tools` | `pansView()` is true for `Hand` and false for the other five |
| The Hand tool paints nothing and is not a color the user drew with | `tools` | all four events leave the drawing empty with nothing to undo; no preview; `usesColor()` is false |
| AppState can select the Hand tool | `tools` `app` | `currentTool().pansView()` is true for `Hand`, false again for `Pen` |

### `tests/cases/shapes.inc`
The shape geometry and the line, rectangle and ellipse tools. Headers: `core/tools/shape_geometry.hpp`, `shape_tool.hpp`, `line_tool.hpp`, `rect_tool.hpp`, `ellipse_tool.hpp`.

It defines two helpers in an anonymous namespace: **`PointerInfo withMods(bool shift, bool alt)`**, and **`struct ShapeRig`** (a `Drawing`, a `Brush` and a `pxScale`, with `drag(tool, from, to, shift, alt)`, which presses, moves once and releases at the end point).

| Case | Tag | What it checks |
|---|---|---|
| shape::constrainLine snaps to multiples of 45 degrees and keeps the length | `shapes` | near-horizontal, near-vertical, near-diagonal, negative and down-left drags snap to the right direction with the same length; the horizontal and vertical results have exactly 0 in the other coordinate |
| shape::constrainLine works from any start and with no length | `shapes` | a start away from the origin works; `a == b` returns `b` |
| shape::makeBox normalizes a drag in any direction | `shapes` | dragging up-left gives the same box with `x0 <= x1`, `y0 <= y1` |
| shape::makeBox square uses the longer side toward the pointer | `shapes` | a 10 x 4 drag gives a 10 x 10 box; dragging left keeps the sign |
| shape::makeBox from the center grows both ways | `shapes` | center (5, 5) to (8, 9) gives (2, 1)–(8, 9); with square, center (0, 0) to (3, -7) gives ±7 |
| shape::rectPoints is a closed outline of 5 points | `shapes` | the 4 corners in order, then the first again |
| shape::ellipsePoints lies on the ellipse and closes exactly | `shapes` | 65 points, each on the ellipse (within 0.0001), first and last exactly equal; rightmost, bottom, leftmost and top points at their quarter positions |
| LineTool makes one 2-point stroke from press to release | `shapes` | one closed stroke with the start and end points, the brush color and width |
| LineTool Shift snaps the end, Alt draws from the center | `shapes` | Shift gives a horizontal line from a slightly sloped drag; Alt mirrors the start around the press point |
| Shape tools: the release event's modifiers decide the final shape | `shapes` | Shift held while dragging but not at release gives a non-square rectangle |
| RectTool makes one closed 5-point stroke | `shapes` | a drag up-left gives the normalized rectangle |
| RectTool Shift makes a square and Alt grows from the center | `shapes` | a 30 x 10 drag with Shift is 30 x 30; Alt grows both ways around the press point |
| EllipseTool makes one closed stroke; Shift makes a circle | `shapes` | 65 points; with Shift the rightmost and bottom points are the same distance from the center |
| Shape tools: a click or a tiny drag draws nothing | `shapes` | for all three tools a click and a 2-pixel drag leave the drawing empty with nothing to undo |
| Shape tools: the minimum drag is in screen units | `shapes` | at `pxScale` 4 a drag of 1 document unit makes a line |
| Rect and ellipse need both sides, a flat drag draws nothing | `shapes` | a horizontal-only rectangle drag and a vertical-only ellipse drag draw nothing |
| ShapeTool preview follows the drag and is gone after release | `shapes` | no preview before a drag; after a move a 5-point preview with the brush width and a changed revision; the document stays empty while dragging; after release no preview, a changed revision and 1 stroke |
| ShapeTool moves that stay too small do not bump the preview revision | `shapes` | a 1-unit move leaves `previewRevision()` unchanged |
| ShapeTool cancel adds nothing and clears the preview | `shapes` | the preview disappears, the revision changes, the drawing stays empty and no stroke is open |
| ShapeTool uses the brush as it was at press time | `shapes` | changing the width after the press leaves the stroke's width as it was |
| A shape is one undo step | `shapes` | two rectangles; one undo leaves 1, one redo brings 2 back |
| ShapeTool events without a press are ignored | `shapes` | a move, a release and a cancel without a press change nothing |
| ToolSet has a tool for every id and sums the preview revisions | `shapes` `app` | Line, Rect, Ellipse and Pen are distinct objects, and a rectangle preview changes `ToolSet::previewRevision()` |

### `tests/cases/hsv.inc`
Colors: `Hsv`, hex text, `ColorPicker`, `RecentColors`, and the color-related fields of `AppState` and the tools. Headers: `core/color/hsv.hpp`, `color_picker.hpp`, `recent_colors.hpp`.

| Case | Tag | What it checks |
|---|---|---|
| toHsv gives the primary and secondary hues | `color` | red, yellow, green, cyan, blue, magenta give hues 0, 60, 120, 180, 240, 300 with `s` and `v` 1; orange `(255, 128, 0)` is about 30.1 |
| toHsv: grays and black have no saturation and hue 0 | `color` | white, black and mid-gray have `s` 0 and `h` 0; `v` is 1, 0 and 128/255 |
| toRgba converts known colors and wraps the hue | `color` | the six hues, orange `(255, 128, 0)` and gray 0.5 → 128; hue 360, -60 and 840 wrap; `s` and `v` are clamped; the alpha argument is kept |
| RGB to HSV and back is exact for every gray and a sweep of colors | `color` | all 256 grays, a 52³ grid of colors and every combination of the edge values 0, 1, 2, 127, 128, 253, 254, 255 come back exactly |
| toHex writes #RRGGBB in upper case and ignores alpha | `color` | `#FF0080`, `#000000`, `#01ABFE` |
| parseHex reads 6 and 3 digit forms, with or without # | `color` | `#FF0080`, `ff0080`, `#f08` (→ `#FF0088`), `F08`, surrounding spaces, mixed case |
| parseHex rejects anything else | `color` | empty, `#`, wrong lengths, `GG`, `##…`, an inner space, `0x…`, 8 digits |
| toHex and parseHex round-trip | `color` | a grid of colors survives `parseHex(toHex(c))` |
| ColorPicker pickSquare maps corners, center and clamps outside | `color` | top-left is `s` 0 / `v` 1; bottom-right is `s` 1 / `v` 0; the center is 0.5 / 0.5; positions outside clamp |
| ColorPicker pickHue maps the bar to 0..360 and clamps | `color` | 0, half and full width give 0, 180, 360; beyond the ends clamps |
| ColorPicker ignores a square or bar with no size | `color` | zero width or height changes neither the hue nor the revision |
| ColorPicker keeps the hue while the color is a gray or black | `color` | after picking white and then black, `follow(color())` leaves the hue at 100 |
| ColorPicker follow takes over a different outside color | `color` | following pure blue gives hue 240 and that color, and bumps the revision |
| ColorPicker follow does nothing for the color it already has | `color` | the same RGB with a different alpha changes nothing |
| ColorPicker revision changes on every pick | `color` | `pickSquare` and `pickHue` each bump it |
| RecentColors starts empty and puts the newest first | `color` | empty at first; after two `use` calls the newest is first |
| RecentColors moves a reused color to the front without duplicating it | `color` | reusing the oldest of 3 moves it to the front (size stays 3); reusing the front changes nothing |
| RecentColors keeps at most kMax and drops the oldest | `color` | after 12 distinct colors there are 10, the newest first and colors 1 and 2 gone |
| Tools say whether they paint with the brush color | `color` `tools` | `usesColor()` is true for Pen, Line, Rect, Ellipse and false for Eraser |
| AppState starts with the color picker closed and no recent colors | `color` `app` | the picker is not open, no recent colors |
| AppState opens and closes the color picker and counts the openings | `color` `app` | `openOverlay(ColorPicker)` opens it and changes `openings(ColorPicker)` each time; `closeOverlay` closes it |

### `tests/cases/brush.inc`
`Brush`, the slider maths, and how the tools use opacity. Headers: `core/brush/brush.hpp`, the tools.

| Case | Tag | What it checks |
|---|---|---|
| Brush starts opaque with the default width | `brush` | opacity 1, width 4, `strokeColor() == color` |
| Brush setWidth clamps to 1..100 | `brush` | 0, a negative and 250 clamp to 1 and 100; 37 stays |
| Brush setOpacity clamps to 5%..100% | `brush` | 0, a negative and 3 clamp to 0.05 and 1; 0.5 stays |
| Brush strokeColor puts the opacity in the alpha and keeps the color | `brush` | 0.5 gives alpha 128 (127.5 rounds up), 1 gives 255, 0.05 gives 13; the picked color's own alpha is untouched |
| Brush stepWidth going up: 1 below 10, 5 to 50, 10 above | `brush` | from 1 the exact sequence 2…10, 15, 20…50, 60…100 |
| Brush stepWidth going down retraces the same stops | `brush` | from 100 the exact sequence 90…50, 45…10, 9…1 |
| Brush stepWidth holds at both ends | `brush` | up at 100 and down at 1 change nothing |
| Brush stepWidth from a width between stops lands on the next stop | `brush` | 12 → 15 up and 10 down; 53 → 60 up and 50 down; 7.5 → 8 up |
| Brush stepWidth with direction 0 changes nothing | `brush` | width stays |
| The size slider covers 1..100 and favors small sizes | `brush` | 0 → 1, 1 → 100, out-of-range positions clamp, the middle is under 50, and the mapping never goes backward over 101 positions |
| The size slider round-trips every whole width | `brush` | all of 1..100 survive `sliderToWidth(widthToSlider(w))` exactly; out-of-range widths clamp |
| The opacity slider covers 5%..100% in whole percent | `brush` | 0 → 0.05, 1 → 1, out-of-range clamps, position 0.6 → 0.62 |
| The opacity slider round-trips every whole percent from 5 to 100 | `brush` | each percent survives the round trip; out-of-range clamps |
| PenTool writes the brush opacity into the stroke alpha | `brush` `tools` | at 50% the stroke color is the brush color with alpha 128 |
| Opacity is read at press time, like the color and width | `brush` `tools` | lowering the opacity after the press keeps alpha 204 (0.8) |
| Shape tools use the brush opacity, in the preview and in the stroke | `brush` `shapes` | at 25% the rectangle's preview and final stroke both have alpha 64 |
| EraserTool ignores the opacity and stays fully opaque | `brush` `tools` | at 20% the eraser stroke is exactly `kPageColor` |
| Recent colors record the picked color, not the translucent stroke color | `brush` `app` | with opacity 0.3 the recent color is the opaque picked color |

### `tests/cases/smoothing.inc`
`smoothPath`. Header: `core/geometry/smoothing.hpp`.

It defines two helpers in an anonymous namespace: **`struct PathLog`** records the `moveTo`, `lineTo` and `quadTo` calls (and counts each kind), and **`PathLog smooth(const std::vector<Point>&)`** runs `smoothPath` into one.

| Case | Tag | What it checks |
|---|---|---|
| smoothPath emits nothing for no points or a dot | `smoothing` | 0 and 1 points give no steps |
| smoothPath of two points is one straight line | `smoothing` | a move and one line to the second point |
| smoothPath of three points curves through the midpoint of the last two | `smoothing` | a 90-degree turn stays a line; a gentle turn gives a quad with the middle point as control and the midpoint of the last two as its end, then a line to the last point |
| smoothPath starts and ends exactly on the first and last point | `smoothing` | the first step is a move to the first point, the last step ends on the last point |
| smoothPath curves a gentle freehand stroke | `smoothing` | 11 points on a sine give 1 move, 9 quads and 1 line |
| smoothPath keeps the corners of a rectangle sharp | `smoothing` | a 5-point rectangle gives no quads, 4 lines through every corner in order |
| smoothPath smooths an ellipse outline and keeps it closed | `smoothing` | 65 points give 63 quads, and the path ends on the closing point |
| smoothPath keeps a deliberate sharp turn in a freehand stroke | `smoothing` | in a V the straight vertices are quads and the 90-degree vertex is a line at its exact point |
| smoothPath corner threshold: a 45 degree turn is smooth, 90 is sharp | `smoothing` | 45 gives a quad, 90 gives a line |
| smoothPath survives repeated points without NaN | `smoothing` | repeated points give only finite numbers and end on the last point |
| smoothPath never leaves the bounding box of the points | `smoothing` | every end point of a 40-point sine path stays inside the box of the samples |
| smoothPath does not change the stroke it reads | `smoothing` | the input points are the same afterwards |

### `tests/cases/page.inc`
Variable page size, New document and file format v2. Headers: `core/document/page_size.hpp`, `drawing.hpp`, `viewport.hpp`, `io/litepaint_file.hpp`, `state/app_state.hpp`.

| Case | Tag | What it checks |
|---|---|---|
| parsePageSize accepts whole numbers from 1 to 8192 | `page` | `1`, `816`, `8192`, `  640 `, `0042` |
| parsePageSize rejects everything else | `page` | empty, spaces only, `0`, `8193`, `99999`, `100000`, `12a`, `-5`, `+5`, `1e3`, `3.5`, `1 2`, a non-ASCII digit |
| The page presets are in range and Letter is the default page | `page` | all four presets are within 1..8192, and the first is 816 x 1056 |
| Drawing starts with the default page | `page` | 816 x 1056 |
| Drawing setSize changes the page, keeps the strokes and bumps the revision | `page` | a stroke at (900, 1200) is not moved or clipped by `setSize(400, 300)` |
| Drawing setSize to the same size does nothing | `page` | the revision is unchanged |
| Drawing clamps the page size to 1..8192 | `page` | `0, -4` gives 1 x 1; `100000, 9000` gives 8192 x 8192 |
| Drawing reset gives an empty page of the new size with no history | `page` | no strokes, neither undo nor redo possible, the new size, no stroke open |
| Drawing setDocument replaces strokes and size together | `page` | 1 stroke and 500 x 400 |
| Viewport setDocSize fits the new page | `page` `viewport` | a small page shows at exactly 100% with scroll 0; a 4000 x 3000 page gets the zoom at which its height fits |
| Viewport setDocSize resets a scrolled view | `page` `viewport` | after scrolling, a new page size resets both scrolls to 0 |
| Viewport setDocSize to the same size keeps the user's zoom | `page` `viewport` | the zoom and the revision are unchanged |
| Viewport maps the page corner to document 0,0 for a non-default page | `page` `viewport` | on a 1920 x 1080 page the corners map to (0, 0) and (1920, 1080) |
| litepaint writes the current version with the page size | `page` `io` | the first tokens are `LITEPAINT3`, 1920, 1080 |
| litepaint v2 round trip keeps the page size and the strokes | `page` `io` | size, stroke point and a color with alpha 100 survive |
| litepaint still reads version 1 files as the default page | `page` `io` | a `LITEPAINT1` file loads as 816 x 1056 even when a 2000 x 2000 page was open |
| litepaint v2 rejects a bad page size and leaves the drawing alone | `page` `io` | sizes `0`, `8193`, `-5`, `abc`, a missing height and a missing size line all fail and leave the revision, strokes and size unchanged |
| litepaint v2 rejects a truncated stroke list | `page` `io` | a stroke promising 3 points with 1 given fails and leaves the page size alone |
| litepaint file on disk keeps the page size | `page` `io` | save and load a 1024 x 768 drawing through a file |
| AppState newDocument makes an empty clean page of the chosen size | `page` `app` | after a stroke, `newDocument(1920, 1080)` leaves no strokes or undo, the new size, a clean document, the title `Untitled` and the viewport page size |
| AppState newDocument re-fits the view to the new page | `page` `app` | a 300 x 200 page shows at 100%; going back to Letter gives the original fit |
| AppState open updates the page size and the view | `page` `app` | opening a 640 x 480 file sets the drawing size, the viewport page size and a clean document |
| AppState a failed open leaves the page size alone | `page` `app` | size and viewport page size stay |
| AppState New goes through the unsaved-changes question first | `page` `app` | with unsaved work, the New dialog does not open until `proceed()`; Cancel never opens it; a clean document opens it at once |
| AppState opens and closes the New dialog and counts the openings | `page` `app` | `openOverlay(NewDialog)` opens it and changes `openings(NewDialog)`; `closeOverlay` closes it |
| Strokes drawn on one page size survive a resize and stay saveable | `page` `app` | after `setSize(100, 100)` the stroke is kept, the document is dirty, and a save and open round trip keeps size and stroke |

---

## Not covered

Behavior that is described in [headers.md](headers.md) but that no case asserts today. These are the first places to add tests.

**`Drawing`, `Notice`, `Brush`**
- The revision change on `setStrokes` (`history.inc` covers its history reset; the revision change on `clear` and `redo` is covered too).
- That `endStroke` leaves the revision alone.
- A point exactly `minDist` away (accepted), and `minDist` 0.
- `beginStroke` while another stroke is still open (it now records the open one as its own step first).
- The default 4-second lifetime of `Notice::set`, and clearing with an empty string.
- That the default brush color equals `kPalette[0]`, and the palette values.
- The changed region for a stroke with no points (`addStroke` of an empty stroke bumps the revision but reports no box; the canvas then treats it as "all"), for `beginStroke` while another stroke is open, and for `Erase` strokes (they use the same box as `Normal` ones).

**`Viewport`**
- The startup order that the real app uses: layout first, then the first paint. The fit then runs with dpr 1 and is not repeated when `setDpr` reports the real scale (see "Known issue" under `requestFit` in [headers.md](headers.md)). The existing dpr case only covers the opposite order, so a test for the layout-first order would currently fail.
- The precise (trackpad) wheel path.
- The horizontal scrollbar: press, thumb drag, and track clicks towards the top or left; the corner square not being a hit.
- A thumb on a track shorter than `kMinThumbLen`.
- `geometry()` before the first layout (both bars reported) and the two-pass bar decision.
- `requestFit` while the view size is still unknown, and `setDpr` ignoring values `<= 0` and repeats.
- `zoomAbout` with an anchor outside the visible area.
- `setDocSize` while the view size is still unknown (the fit stays pending).

**Color, brush and tools**
- `ColorPicker::setHue` and `setSaturationValue` called directly, and `RecentColors` treating two colors that differ only in alpha as different.
- That `kPagePresets` A4, HD and Square have exactly their documented sizes.
- `Brush::stepWidth` from a fractional width other than 7.5, and a brush set to an out-of-range width by direct assignment (the setters clamp; the field does not).
- A shape drag with Shift and Alt together at the tool level (only `makeBox` is tested with both), and the Line tool's Alt together with Shift.
- A tool switch in the middle of a gesture: the routing is in `CanvasPanel`, which is not unit-tested.

**`litepaint` file format**
- A stroke with 0 points.
- Very large stroke or point counts (the reservation caps).
- A directory that cannot be renamed over (a failed rename after a successful write).

**`AppState`**
- A failed `saveFile`'s notice text (`Could not save <n>`) and that the title stays; the dirty state is covered.
- `openDropped` with exactly one failing path (its own `Could not open <n>` notice stays) and the exact text of the empty-drop notice.
- A guarded action that itself calls `guard` or `proceed`.
- A drop of an invalid file onto a dirty document (it asks first, then reports the failure).
- That Open leaves the redo history empty.

**UI.** Nothing under `src/ui/` is unit-tested; see [What is and is not tested](#what-is-and-is-not-tested). The behaviors that only show in the running app (popup and dialog stacking and clicks, canvas focus and Space-to-pan, the tool strip, the sliders, the hover text, the layout at different window sizes) are on the checklist in `docs/manual-tests.md`.

The retained canvas (`DamagePoller`, `CanvasDamageTracker`, `pageGeometry`, `strokeOutside`) is in this group: only the box arithmetic under it (`[changed]`) is tested. What to look at by hand: a stroke leaves no gap or trace at its ends or at the page edge (the fringe), a dragged line, rectangle or ellipse leaves no remnant when it moves or is released, a very wide brush is not cut off at the edge of its box, and zoom, pan, window resize, undo, redo, Clear, New and a file drop each repaint the whole canvas.

### `tests/cases/ports.inc`
The ports of `core/image`, `core/clipboard` and `state/ports.hpp`. Headers: `core/image/raster_image.hpp`, `core/image/image_codec.hpp`, `core/clipboard/clipboard_port.hpp`, `state/ports.hpp`, `state/app_state.hpp`. Defines in an anonymous namespace `FakeCodec` (a trivial format: a letter, the two sizes, the pixels; remembers the last JPEG quality), `FakeClipboard` (a variable; `os` says whether the "system" takes a copy; the newest copy wins) and `portsImage(w, h)`.

| Case | Tag | What it checks |
|---|---|---|
| RasterImage is valid only when its byte count matches its size | `ports` | a good one, an empty one, a missing byte, a zero height and a negative width |
| The null codec refuses to decode and to encode, and says why | `ports` | both fail with a reason; `out` is left as it was |
| The null clipboard holds nothing and accepts nothing | `ports` | no image, `Failed` on set, text is not kept |
| Ports start as the null objects, so nothing has to check for a missing one | `ports` | a fresh `Ports` refuses and stores nothing |
| Ports use what is installed and go back to the null objects on nullptr | `ports` | installed objects are returned; `nullptr` puts the null ones back |
| AppState carries the ports, and an installed fake is what its users get | `ports` `app` | encode then decode through `state.ports` is the identity |
| The fake codec: a cut-off or unknown file is refused with a reason, a good one round trips | `ports` | every proper prefix of an encoded file is refused with a reason; the JPEG quality reaches the codec |
| The fake clipboard keeps only the newest copy and reports where it went | `ports` | `System`, `ProcessOnly` and `Failed`; a refused copy leaves the last good one |

## Workers and background file jobs (`workers.inc`, `file_jobs.inc`)

Tags: `[workers]`, `[file_jobs]`, `[stress]`. These use real threads, so every wait has a deadline (a hang fails instead of stalling the build) and the races are made deterministic: a completion only runs when the test drains it, so "the user does X while the job runs" is "the test does X between the call and the drain". Run them under ThreadSanitizer as well as the usual ASan/UBSan: `-fsanitize=thread` on GCC/Clang (not combinable with ASan).

| Case | What it checks |
|---|---|
| WorkerPool runs the work on another thread and the completion on the draining one | thread identity of work and completion |
| ...delivers a completion only when drained, in submission order | nothing is delivered by itself; order; `outstanding()` |
| ...turns an exception into an error result and keeps working | `std::exception` and non-`std` throws; the thread survives |
| workers::runCaught does the same on the calling thread | the no-pool path |
| ...tells the UI through the notify callback, from a worker thread | one notify per completion |
| ...with one thread runs jobs one at a time, in order | serial lane |
| ...with several threads runs jobs at the same time | real overlap, with a deadline |
| ...a completion may submit the next job | chaining |
| ...accepts work and completions that own move-only things | `std::unique_ptr` captures |
| ...destructor finishes the running job and drops the rest | joins a blocked job; unstarted jobs and undelivered completions are dropped |
| ...survives many jobs from several threads | 2000 jobs on 4 threads |
| Async save with no pool writes the same bytes as the plain save | equivalence with `saveFile` |
| Async save that fails / open of a missing or invalid file | notices, nothing changed, not left busy |
| Async dropped files | first that loads wins; same notices as `openDropped` |
| Save on a worker: busy until drained; a second job is refused | state during the job; `onDone` not called when refused |
| Drawing while a save runs | the file holds the snapshot; new strokes stay dirty |
| A save that ends after New | title, path and dirty state of the new document untouched |
| Open on a worker / discarded after drawing / discarded after New | document replaced only if unchanged |
| A dropped file chain stops at a discard | no second file tried |
| Save, then go on with the waiting action | proceed only after a successful write; a failed save keeps the question |
| A completion may start the next job | save then open through `proceed()` |
| A guarded drop asks first, then opens in the background | |
| Destroying the pool with a job in flight | the state is left untouched |

