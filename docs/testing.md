# Testing

How Paint's unit tests are organized, how to run them, what each case checks, and what is not covered. For what the tested code does, see [headers.md](headers.md); for how the tests are wired into the build, see the `CMakeLists.txt` entry there.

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

The tests cover `core/`, `io/` and `app/app_state.hpp`. None of those include `liteui.hpp`, so the test program never opens a window and never links liteui. It links `litepaint_core` and Catch2 only.

The `src/ui/` headers, `app/app.hpp` and `main.cpp` have no unit tests. They are checked by compiling them against `liteui.hpp` and by running the app. This is why logic that can be tested is kept out of the UI: `Viewport` (zoom, scroll, scrollbar and drag math) lives in `core/` as pure arithmetic and is tested through plain function calls, while `CanvasPanel` only forwards pointer events to it.

| Tag | File | Cases | Covers |
|---|---|---|---|
| `drawing` | `drawing.inc` | 8 | `Drawing`, `Stroke` |
| `notice` | `drawing.inc` | 1 | `Notice` |
| `brush` | `drawing.inc` | 1 | `Brush`, `kPalette`, `kBrushSizes` |
| `viewport` | `viewport.inc` | 12 | `Viewport` |
| `io` | `litepaint_file.inc` | 5 | `litepaint::write/read/save/load`, `baseName` |
| `app` | `app_state.inc` | 3 | `AppState::openFile`, `saveFile`, `openDropped` |

30 cases in total.

---

## Running the tests

With the presets (see `CMakePresets.json`). The Windows presets must be run from a shell where `cl.exe` is on `PATH` (an x64 Native Tools or Developer prompt):

```
cmake --preset gcc-debug
cmake --build --preset gcc-debug
ctest --preset gcc-debug
```

Use `msvc-debug` instead of `gcc-debug` on Windows; the `-release` presets work the same way. Tests are on by default (`LITEPAINT_TESTS` is ON). When Catch2 v3 is not installed, the configure step downloads v3.8.1, which needs `git` and network access once.

**Through CTest.** Every Catch2 case is registered as its own CTest test named `litepaint_<case name>`, each with a 120-second timeout, and every case's tag becomes a CTest label:

```
ctest -N                        list the registered tests
ctest -L viewport               one tag: viewport, drawing, notice, brush, io, app
ctest -R "undo"                 by name: matches "Drawing undo and redo" and
                                "Drawing cannot undo while a stroke is open"
ctest -R "^litepaint_Drawing"   every case whose name starts with "Drawing"
```

The test presets make `ctest` fail when no tests are found (for example in a build configured with `LITEPAINT_TESTS=OFF`) and print the output of failing tests.

**Directly.** The executable is `litepaint_test` (`litepaint_test.exe` on Windows) in the preset's build directory, for example `build/debug/`. It takes Catch2's own command line:

```
litepaint_test                          run everything
litepaint_test "[viewport]"             one tag
litepaint_test "Drawing undo and redo"  one case by exact name
litepaint_test --list-tests             names and tags
litepaint_test -s                       also print passing assertions
```

**Sanitizers.** Configure with `-DLITEPAINT_SANITIZE=ON` to build the tests with AddressSanitizer (and UBSan on GCC and Clang). The `*-asan` presets are meant for this, but they currently set a differently named variable and so build without sanitizers; see the "Mismatches" note under `CMakePresets.json` in [headers.md](headers.md).

---

## How the tests are organized

All tests are one translation unit. `tests/litepainttests.cpp` includes Catch2, the headers under test, and a small helper, and then `#include`s every `tests/cases/*.inc`. The `.inc` files are not compiled on their own; CMake lists them in the executable only so IDEs show them, in a "cases" group.

Consequences of the single translation unit:
- A case file has no `#include`s of its own. Whatever it uses must be included at the top of `litepainttests.cpp`.
- The helper `near` and any helper in an anonymous namespace inside an `.inc` are visible to every `.inc` included after it, so helper names must be unique across all case files. (`sampleDrawing()` from `litepaint_file.inc` is, for example, visible to `app_state.inc` as well.)
- Case names must be unique across all files. Catch2 rejects duplicates, and the name becomes the CTest name.
- Cases are independent of each other and of order: each builds its own `Drawing`, `Viewport` or `AppState` from scratch. CTest runs each case in its own process, possibly in parallel.

Cases use `REQUIRE` and `REQUIRE_FALSE`, so a case stops at its first failed assertion. Floating-point results that come out of arithmetic are compared with `near`; exact `==` is used only for values that are exact by construction (constants, clamp results, values that survive 6-digit text formatting).

Tests that touch the disk write to `std::filesystem::temp_directory_path()` under a file name unique to that case, and delete the file at the end. Since `REQUIRE` aborts the case, a failure before the cleanup line leaves the file behind in the temp folder; the next run overwrites it.

---

## Writing a test

1. Pick the file for the domain (or create `tests/cases/<domain>.inc`, one file per domain). In a new file, start with a one-line comment saying what it covers.
2. Add `#include "cases/<domain>.inc"` to `tests/litepainttests.cpp`, after the existing ones. Nothing changes in `CMakeLists.txt`.
3. If the code under test comes from a header that `litepainttests.cpp` does not include yet, add that include at the top. The header must be no-UI: a test that pulls in `liteui.hpp` would break the "no window, no liteui" rule. If the logic you want to test is stuck inside a UI class, move it into `core/` first.
4. Write the case: `TEST_CASE("<Subject> <what it does>", "[tag]")`. Start the name with the thing under test (`Drawing …`, `Viewport …`, `litepaint …`), use one tag per domain, and keep the name unique.
5. Compare computed floats with `near(a, b)` (default tolerance 0.01; pass a third argument for another one).
6. For files, use a temp path with a name no other case uses, and remove the file at the end.
7. Add the case to the tables below.

---

## Test files

### `tests/litepainttests.cpp`
The single translation unit of the unit tests.

**Includes:** `<catch2/catch_test_macros.hpp>`; std `<chrono>`, `<cmath>`, `<filesystem>`, `<sstream>`, `<string>`; project headers `app/app_state.hpp`, `core/brush/brush.hpp`, `core/document/drawing.hpp`, `core/notice/notice.hpp`, `core/viewport/viewport.hpp`, `io/file_name.hpp`, `io/litepaint_file.hpp`. Then, in this order, `cases/drawing.inc`, `cases/viewport.inc`, `cases/litepaint_file.inc`, `cases/app_state.inc`.

**Functions**

**`bool near(float a, float b, float eps = 0.01f)`** (anonymous namespace): returns `|a − b| <= eps`. The cases use it instead of exact float comparison wherever arithmetic is involved.

---

## Cases by file

### `tests/cases/drawing.inc`
`Drawing`, `Notice` and `Brush`. Headers: `core/document/drawing.hpp`, `core/notice/notice.hpp`, `core/brush/brush.hpp`.

| Case | Tag | What it checks |
|---|---|---|
| Drawing starts a stroke and extends it | `drawing` | after `beginStroke` a stroke is open and there is one stroke; `extendStroke` returns true; after `endStroke` the stroke is closed and holds 2 points, with the given second x, color and width |
| Drawing skips points closer than minDist | `drawing` | a point 0.5 from the last is rejected with `minDist` 1; a point 2 away is accepted; the stroke has 2 points |
| Drawing ignores extend without an open stroke | `drawing` | `extendStroke` returns false on an empty drawing and again after the only stroke was ended |
| Drawing undo and redo | `drawing` | with 3 strokes, two undos leave 1 and `canRedo()` is true; redo brings back 2, and the restored stroke is the same one (first point x == 1) |
| Drawing: a new stroke discards redo history | `drawing` | after undo `canRedo()` is true; starting and ending a new stroke makes `canRedo()` and `redo()` false |
| Drawing cannot undo while a stroke is open | `drawing` | `canUndo()` and `undo()` are false while open; `canUndo()` is true after `endStroke` |
| Drawing clear empties everything | `drawing` | after strokes, an undo and another stroke, `clear()` leaves no strokes and neither undo nor redo is possible |
| Drawing revision changes on every edit | `drawing` | the revision changes on `beginStroke`, on an accepted `extendStroke`, and on `undo`; it does not change when `extendStroke` skips a point |
| Notice shows text until it expires | `notice` | a new notice is empty; `set("hello", 60 s)` shows `hello`; `set("gone", 0 s)` is empty at once |
| Brush defaults and presets | `brush` | default width is 4.0; `kPalette` has 10 entries; some `kBrushSizes` entry has the default width, so the initially selected size has a button |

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

### `tests/cases/litepaint_file.inc`
The `.litepaint` format and `baseName`. Headers: `io/litepaint_file.hpp`, `io/file_name.hpp`.

It defines one helper in an anonymous namespace: **`Drawing sampleDrawing()`** returns a drawing with two strokes: a one-point dot at (1.5, 2.25), red `(255, 0, 0, 255)`, width 4, and a three-point stroke (10, 10), (20, 15.5), (30, 40), color `(0, 128, 255, 200)`, width 8.

| Case | Tag | What it checks |
|---|---|---|
| litepaint round trip through a stream | `io` | `write` into a `stringstream` and `read` back: 2 strokes, the dot keeps its exact point (1.5, 2.25), the second stroke keeps 3 points, `pts[1].y` 15.5, its color and width 8 |
| litepaint rejects garbage and leaves the drawing alone | `io` | a wrong magic, a truncated stroke (3 points promised, 1 given) and an empty stream all return false, and the drawing keeps its 2 strokes and its revision |
| litepaint clamps out-of-range colors | `io` | `999 -5 300 255` is read as `(255, 0, 255, 255)` |
| litepaint save and load on disk | `io` | `save` to `paint_test_roundtrip.litepaint` in the temp folder, `load` gives 2 strokes; after the file is deleted `load` returns false |
| baseName handles both separators | `io` | a Windows path, a POSIX path and a bare name all give `pic.litepaint` |

### `tests/cases/app_state.inc`
The file commands of `AppState`. Header: `app/app_state.hpp`.

| Case | Tag | What it checks |
|---|---|---|
| AppState open of a missing file fails and says so | `app` | `openFile` on a missing path returns false; the notice is `Could not open x.litepaint`; the title is still `Untitled`; the existing stroke is untouched |
| AppState save then open round trip sets the title | `app` | `saveFile` returns true, sets the title and the notice `Saved paint_test_state.litepaint`; a second `AppState` opens the file, gets the same title and 1 stroke (file `paint_test_state.litepaint` in the temp folder) |
| AppState dropped files | `app` | an empty list gives a non-empty notice; two missing paths give `None of the 2 dropped files could be opened`; a missing path followed by a real file (`paint_test_drop.litepaint`) opens the real one, leaving 1 stroke |

---

## Not covered

Behavior that is described in [headers.md](headers.md) but that no case asserts today. These are the first places to add tests.

**`Drawing`, `Notice`, `Brush`**
- `setStrokes`, and the revision change on `clear`, `setStrokes` and `redo`.
- That `endStroke` leaves the revision alone.
- A point exactly `minDist` away (accepted), and `minDist` 0.
- `beginStroke` while another stroke is still open.
- The default 4-second lifetime of `Notice::set`, and clearing with an empty string.
- That the default brush color equals `kPalette[0]`, and the palette values.

**`Viewport`**
- The startup order that the real app uses: layout first, then the first paint. The fit then runs with dpr 1 and is not repeated when `setDpr` reports the real scale (see "Known issue" under `requestFit` in [headers.md](headers.md)). The existing dpr case only covers the opposite order, so a test for the layout-first order would currently fail.
- The precise (trackpad) wheel path.
- The horizontal scrollbar: press, thumb drag, and track clicks towards the top or left; the corner square not being a hit.
- A thumb on a track shorter than `kMinThumbLen`.
- `geometry()` before the first layout (both bars reported) and the two-pass bar decision.
- `requestFit` while the view size is still unknown, and `setDpr` ignoring values `<= 0` and repeats.
- `zoomAbout` with an anchor outside the visible area.

**`litepaint` file format**
- Trailing data after the last stroke, a stroke with 0 points, `\r\n` line endings.
- A failed `save` (an unwritable path).
- Very large stroke or point counts (the reservation caps).

**`AppState`**
- A failed `saveFile` (notice `Could not save <n>`, title unchanged).
- `openDropped` with exactly one failing path (its own `Could not open <n>` notice stays) and the exact text of the empty-drop notice.
- That Open replaces the redo history and leaves the viewport as it was.

**UI.** Nothing under `src/ui/` is unit-tested; see [What is and is not tested](#what-is-and-is-not-tested).
