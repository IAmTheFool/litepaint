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

The `src/ui/` headers, `app/app.hpp` and `main.cpp` have no unit tests. (pointer-ownership rule in `CanvasViewInput` was checked with a throwaway program that feeds it two pointers and then deleted: a second pointer's move, release and cancel change nothing, the owner's end the drag. That stays a manual check, see *Tablet and HiDPI* in [manual-tests.md](manual-tests.md).) They are checked by compiling them against `liteui.hpp` and by running the app. This is why logic that can be tested is kept out of the UI: `Viewport` (zoom, scroll, scrollbar and drag math), the tools, the color picker maths, the status text, the unsaved-changes tracking and the file commands' state logic all live in `core/` or `AppState` and are tested through plain function calls, while the panels only forward events to them and show what they return.

916 cases in 48 files (`transparency.inc`: 13 cases, tag `transparency`). A case carries one or more tags; a case that exercises two domains (a tool and the brush, say) carries both, so the counts below add up to more than 623. (The per-tag table below predates new tags: `colors` 8, `wheel` 9, `lifecycle` 9, `hsl`/`palette`/`popup`/`zoom`/`status`/`ribbon` 19, in `colors.inc`, `wheel.inc`, `tool_lifecycle.inc`, `ribbon.inc`. The old `drawing.inc` and `litepaint_file.inc` are gone.)

| Tag | Cases | Files | Covers |
|---|---|---|---|
| `raster` | 65 | `raster.inc` | `IRect`, `Bitmap`, blending, stamps, lines, the rectangle and ellipse rasterizers: all of `core/geometry/irect.hpp` and `core/raster/` |
| `blend` | 7 | `raster.inc` | the one rounding rule, `over` against an exact rational reference |
| `stamp` | 9 | `raster.inc` | `Stamp` shapes and symmetry, `Stamper` (same pixels as pressing every time, far fewer plots) |
| `lines` | 22 | `raster.inc` | Bresenham, stamped lines, the fixed-point `capsule`, `CapsulePath`, `flattenQuad`, `pixelOf` |
| `shape` | 11 | `raster.inc` | `fillRect`, `outlineRect`, `fillEllipse`, `outlineEllipse` |
| `artwork` | 33 | `artwork.inc` | `Artwork`: edits, undo and redo, abort, Clear, size limits, replacing the document |
| `edit` | 13 | `artwork.inc` | an edit is one undo step; a no-op edit; the model-based fuzz; memory per square |
| `clear` | 4 | `artwork.inc` | Clear as one step, mid-edit, on a blank page |
| `changed` | 8 | `artwork.inc` | `Artwork::takeChanged()` and `ChangedRegion` (where the picture changed) |
| `replace` | 5 | `artwork.inc` | `reset`, `setBitmap`, `snapshot`, painters stopping when the document is replaced |
| `painter` | 10 | `artwork.inc` | `Painter`: coverage, one coat per stroke, `restore`, `alive()`, plain surfaces |
| `golden` | 7 | `golden.inc` | the exact pixels of every tool, as hashes |
| `history` | 15 | `history.inc` | `History` (steps, bytes, budget), `PixelBlock`, `PixelDeltaCommand`, `AppState::undo()/redo()` |
| `notice` | 1 | `state.inc` | `Notice` |
| `state` | 15 | `state.inc` | the parts of `AppState` alone: `DocumentSession`, `PendingAction`, `UiState`, `ToolState`, and how they fit |
| `overlays` | 17 | `overlays.inc` | which popups and dialogs are open, priority, the "Save changes?" question as an overlay, Escape, the About dialog |
| `cmdline` | 11 | `command_line.inc` | the command line: files, `--help`, `--version`, `--`, relative to absolute paths |
| `appinfo` | 1 | `command_line.inc` | the program's version is the one CMake sets |
| `packaging` | 2 | `packaging.inc` | the `.desktop` file and the installer cover every type the program opens |
| `layering` | 3 | `layering.inc` | the include rules between `core`, `io`, `state`, `ui` and `app`, and the 300-line limit, checked on the source files |
| `size` | 1 | `layering.inc` | no file under `src/` is longer than 300 lines |
| `brush` | 19 | `brush.inc` | `Brush` (width, opacity, stepping), the slider maths, `kPalette`, `kBrushSizes`, opacity through the tools |
| `viewport` | 35 | `viewport.inc`, `view_geometry.inc`, `page.inc` | `Viewport`, including `setDocSize`, and the scrollbar geometry |
| `bmp` | 26 | `bmp.inc` | the BMP reader and writer: bytes of each depth, round trips, files from other programs (top-down, 16 and 32 bits, bit fields, old header), every shorter file, corrupted and hostile files (`[robust]`), the routing codec (`[codec]`), `.bmp` names (`[imagefile]`) |
| `saveas` | 18 | `save_as.inc` | Save As: the settings (`[settings]`: quality clamp, BMP type, slider mapping), which names a picture is written to (`[path]`: `canSaveTo`, `saveKindFor`, `suggestedSaveName`, Ctrl+S on an old `.litepaint`), the type lists against the real formats (`[filetypes]`), and the flow through the options dialog (`[flow]`) |
| `recent` | 15 | `recent_files.inc` | the recent list, its file and its location (`[file]`), and AppState keeping it (`[app]`) |
| `settingsfile` | 23 | `settings_file.inc`, `settings_store.inc` | the settings file: its text and tolerant reading (`[file]`), `CustomColors::restore` (`[colors]`), `folderOf`, the location and the file on disk, and `AppState` remembering and writing it (`[app]`) |
| `recovery` | 34 | `recovery_files.inc`, `recovery.inc`, `recovery_commands.inc` | crash recovery: the meta file (`[meta]`: round trip, forgiving reading, unsafe image names, 4000 damaged texts), the folder (`[folder]`: orphans, working windows, stale heartbeats, old and half-made sets, other files untouched), process ids (`[process]`), `AutoSave` (`[autosave]`: first copy, clean documents, timing, failure told once, size limit, deleted copies, inherited sets; `[pool]`: on a worker, the exit race, a Save never refused) and the start-up question (`[commands]`: offer, Escape, Discard, Recover, unreadable copies, a document changed meanwhile, the words; `[e2e]`: a whole crash, and a crash right after recovering) |
| `tiff` | 18 | `tiff.inc` | the TIFF writer and reader: the exact bytes and tag table, strips, round trips, files from other programs in both byte orders (RGB 8 and 16 bits, grey 1 to 16, palette, alpha, strips in any order, all eight orientations), what is refused and why, every shorter file, corrupted and hostile ones (`[robust]`), the routing codec (`[codec]`), `.tif` names (`[imagefile]`) |
| `gif` | 29 | `gif.inc` | the GIF coder, quantizer, writer and reader: `[lzw]` (the specification's sample, round trips past table resets, bombs), `[quantize]`, files from other programs (interlaced, transparent, local tables, offsets, several frames, extensions), every shorter file and corrupted and hostile ones (`[robust]`), the routing codec (`[codec]`), `.gif` names (`[imagefile]`) |
| `view` | 29 | `view_aids.inc` | the View tab's aids: `[ruler]` ticks and scale, `[grid]`, `[navigator]` layout, mapping and drag, `[viewoptions]` |
| `geometry` | 12 | `view_geometry.inc` | `computeViewGeometry` and `scrollbarThumb` on their own |
| `imagefile` | 17 | `image_file.inc` | `imagefile::open/save` against the fake codec, formats by name, atomic writes |
| `import` | 14 | `litepaint_import.inc` | reading the old format, `looksLikeLitepaint`, and `rasterize` (the strokes as pixels) |
| `rasterize` | 8 | `litepaint_import.inc` | old strokes as pixels: color, width, one coat, erase, order, absurd input, same as the pen |
| `io` | 23 | `litepaint_robust.inc` | the old-format reader against damaged, hostile and unusual files, and locales |
| `robust` | 23 | `litepaint_robust.inc` | cut-off, mutated, hostile files; reading under other locales; float round trips |
| `textnum` | 12 | `text_numbers.inc` | `io/text_numbers.hpp`: strict numbers and tokens, and writing without a locale |
| `app` | 54 | `app_state.inc`, `page.inc`, `tools.inc`, `shapes.inc`, `hsv.inc`, `brush.inc`, `history.inc`, `state.inc`, `ports.inc` | `AppState` |
| `dirty` | 26 | `app_state.inc`, `state.inc`, `overlays.inc` | unsaved changes and `guard()` |
| `status` | 11 | `app_state.inc`, `state.inc` | hover, `cursorText`, `zoomText`, `statusText` (free functions of `state/status_text.hpp`) |
| `path` | 10 | `app_state.inc`, `state.inc` | the remembered path, Save and Save As |
| `tools` | 46 | `tools.inc`, `hsv.inc`, `brush.inc`, `state.inc` | the `Tool` interface, `PenTool`, `EraserTool`, `HandTool`, `ToolSet`, `kAllTools` |
| `pen` | 15 | `tools.inc` | `PenTool`: one stroke one step, width, dot, smoothing, spacing, one coat, cancel, Clear and New mid-stroke |
| `eraser` | 5 | `tools.inc` | `EraserTool`: page color, undo, hard and smooth edges, the stamp's exact pixels |
| `registry` | 8 | `tools.inc` | the tool table (`kToolInfos`), `toolName` / `toolKey`, what `ToolSet` builds, a gesture following its own tool |
| `shapes` | 34 | `shapes.inc`, `brush.inc` | `shape::` geometry and the line, rectangle and ellipse tools, painted on the picture |
| `line` `rect` `ellipse` | 4 / 4 / 2 | `shapes.inc` | one tool each: exact pixels, modifiers, smooth variants |
| `catalog` | 8 | `shape_catalog.inc` | every box shape: exact bounds, fill never leaks, symmetry, outline and fill colors, undo, golden picture |
| `color` | 21 | `hsv.inc` | `Hsv`, `toHex`/`parseHex`, `ColorPicker`, `RecentColors` |
| `smoothing` | 16 | `smoothing.inc` | `smoothPath` and `PathSmoother` (incremental equals batch) |
| `page` | 16 | `page.inc` | `parsePageSize`, the presets, the artwork's size, `Viewport::setDocSize`, New document |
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
ctest -R "undo"                 by name: matches "Artwork cannot undo or redo while an edit is open" ...
ctest -R "^litepaint_Artwork"   every case whose name starts with "Artwork"
```

The test presets make `ctest` fail when no tests are found (for example in a build configured with `LITEPAINT_TESTS=OFF`) and print the output of failing tests.

**Directly.** The executable is `litepaint_test` (`litepaint_test.exe` on Windows) in the preset's build directory, for example `build/debug/`. It takes Catch2's own command line:

```
litepaint_test                          run everything
litepaint_test "[shapes]"               one tag
litepaint_test "[tools],[shapes]"       either tag
litepaint_test "Artwork: an edit is one undo step, and undo and redo restore the pixels exactly"   one case by exact name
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
- `cases/helpers.inc` comes first and holds what several files share (`FakeCodec`, `testCodec()`, `drawDot`, `drawOneStroke`, `dotCount`, `inkedPixels`, `isBlank`, `tempPath`). The helper `near` and any helper in an anonymous namespace inside an `.inc` are visible to every `.inc` included after it, so helper names must be unique across all case files. Two files rely on that today: `page.inc` uses `drawOneStroke` from `app_state.inc`, so **`app_state.inc` must stay included before `page.inc`**.
- Case names must be unique across all files. Catch2 rejects duplicates, and the name becomes the CTest name.
- Cases are independent of each other and of order: each builds its own `Artwork`, `Viewport`, `ToolSet` or `AppState` from scratch. CTest runs each case in its own process, possibly in parallel.

Cases use `REQUIRE` and `REQUIRE_FALSE`, so a case stops at its first failed assertion. Floating-point results that come out of arithmetic are compared with `near`; exact `==` is used for values that are exact by construction (constants, clamp results, the shape tools' table-based directions, numbers written by the file format, which read back bit for bit).

Tests that touch the disk write to `std::filesystem::temp_directory_path()` under a file name unique to that case, and delete the file at the end. Since `REQUIRE` aborts the case, a failure before the cleanup line leaves the file behind in the temp folder; the next run overwrites it.

---

## Writing a test

1. Pick the file for the domain (or create `tests/cases/<domain>.inc`, one file per domain). In a new file, start with a one-line comment saying what it covers.
2. Add `#include "cases/<domain>.inc"` to `tests/litepainttests.cpp`, after the existing ones. Nothing changes in `CMakeLists.txt`.
3. If the code under test comes from a header that `litepainttests.cpp` does not include yet, add that include at the top. The header must be no-UI: a test that pulls in `liteui.hpp` would break the "no window, no liteui" rule. If the logic you want to test is stuck inside a UI class, move it into `core/` (or `AppState`) first.
4. Write the case: `TEST_CASE("<Subject> <what it does>", "[tag]")`. Start the name with the thing under test (`Artwork …`, `Viewport …`, `imagefile …`), use the domain's tag (add a second tag only when the case really exercises two domains), and keep the name unique.
5. Compare computed floats with `near(a, b)` (default tolerance 0.01; pass a third argument for another one). Do not assert on a value that sits exactly on a rounding tie (for example 52.5 percent): float arithmetic can land on either side.
6. For files, use a temp path with a name no other case uses, and remove the file at the end.
7. Drive tools the way the canvas does: build a `ToolContext{artwork, brush, pxScale, smoothEdges}` per event and call `pointerDown`, `pointerMove`, `pointerUp` (see `ToolRig` and `ShapeRig`), then assert on **pixels** (`artwork.bitmap().at(x, y)`), on undo steps and on the revision. Prefer a model: compare with the picture a different route would give (the shape dragged around equals the shape dragged straight, an incremental smoother equals the batch one). A tool that draws something new gets a scene in `golden.inc`.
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

### `tests/cases/helpers.inc`
Shared helpers, no cases. **`FakeCodec`** (a trivial `ImageCodec`: a letter for the format, width and height as 4 bytes each, then the RGBA pixels; it remembers the last JPEG quality), **`testCodec()`** (one for every `AppState` a test makes), **`drawDot`** (a dot made by the real pen tool: one edit, one step), **`drawOneStroke(AppState&)`** (one more dot, placed apart from the others so `dotCount` counts the calls), **`dotCount`** (separate blobs of ink), **`inkedPixels`**, **`isBlank`**, **`tempPath`**.

### `tests/cases/raster.inc`
The pixel arithmetic, with no document in sight: `core/geometry/irect.hpp` and everything in `core/raster/`. A sink that collects `(x, y) -> coverage` stands in for the Painter.

| Group | Tag | What it checks |
|---|---|---|
| `IRect` | `raster` | half-open boxes, `intersect`, `united`, `grown`, every empty box equal |
| `Bitmap` | `raster` | size, bounds, row-major with no padding, `fillRect`, `extract`, `blit`, `copyRect` (random rectangles and offsets against "extract then blit"), `uniform`, conversion to and from the ports' RGBA bytes |
| blend | `raster` `blend` | `div255` equals real rounding for every input; `mul255`; `over`: opaque and clear identities, known values, **equal to the exact rational formula rounded once, half up, for 20,000 random pixel pairs**, an opaque destination stays opaque |
| stamps | `raster` `stamp` | round stamp pixel counts 1, 4, 9, 12, 21 and about the circle's area, mirror symmetry for every size to 60, centering (odd centered, even leans right and down), square stamps, `stampOutside`, rows as runs |
| `Stamper` | `raster` `stamp` | the same pixels as pressing the stamp at every point of a random walk, about 20 times fewer plots on a line, skipped presses keep their place |
| Bresenham and stamped lines | `raster` `lines` | the classic pixels of a known line, horizontal, vertical, diagonal; no gaps, both ends, the same pixels from either end (500 random lines); a 1-pixel stamp is exactly Bresenham; thick lines; clipping skips work |
| `capsule` | `raster` `lines` | a 1-pixel line through centers is one pixel, a 3-pixel line has a solid core and a soft edge, half-covered edges between pixels, a point is a mirror-symmetric disc, the same coverage from either end, coverage 1..255 and monotone in width, clipped, no overflow at absurd positions |
| helpers | `raster` `lines` | `toFixed`, `pixelOf`, `capsuleRadius` (NaN and huge values), `flattenQuad` (ends exactly, stays on the curve, piece count), `CapsulePath` (continues across calls, round joins) |
| rectangles and ellipses | `raster` `shape` | `fillRect`, `outlineRect` (a border of the right count, square corners with a square stamp), `fillEllipse` (exact small ellipses, symmetric, in its box, the center-in-ellipse equation holds for every pixel), `outlineEllipse` (the thin closed ring: exactly the pixels that touch the outside, one 8-connected loop), clip and huge boxes |

### `tests/cases/artwork.inc`
The document. Headers: `core/document/artwork.hpp`, `painter.hpp`, `paint_surface.hpp`, `pixel_delta.hpp`, `changed_region.hpp`. Helpers `paintRect` and `editRect` paint rectangles through a real `Painter`.

| Group | Tag | What it checks |
|---|---|---|
| new artwork | `artwork` | a white 816 x 1056 page, nothing to undo; size clamped to 1..8192; moves but does not copy |
| edits | `artwork` `edit` | an edit is one undo step and undo/redo restore exact pixels; no undo or redo while an edit is open; `beginEdit` commits an open one; an edit that changes nothing is no step, restores the revision and keeps the redo steps; a new step discards redo; `abortEdit`; **150 random edits, undos, redos and clears always match a model**; keeps working past 50 steps |
| memory | `artwork` `edit` | only the 128 x 128 squares an edit reached are saved; a one-color "before" costs nothing; a square an edit put back is dropped from the step |
| Clear | `artwork` `clear` | one step; saves only squares that are not blank; not an edit on a blank page; mid-edit it takes the edit with it and the painter stops |
| revision and changed region | `artwork` `changed` | revision changes on every edit, undo, redo and clear; a stroke reports a box that holds what changed and is not a whole square; `takeChanged` forgets and merges; undo and redo report the step's box, not "all"; an abort reports what it took back; a new picture reports all; `ChangedRegion` itself |
| replacing | `artwork` `replace` | `reset` and `setBitmap` start a fresh history, refuse an empty bitmap, close an open edit and stop painters; `snapshot` is an independent copy |
| `Painter` | `painter` | full coverage is opaque color; partial coverage and opacity blend once; **overlaps do not darken a translucent stroke**; the largest coverage wins, painted from the pixel as it was; outside the picture ignored; `restore` and `restoreAll` put back exactly what was under the paint; `painted()`; a stale painter does nothing; `draw` reports once; works on a plain bitmap |

### `tests/cases/golden.inc`
The exact pixels of each tool, as a 64-bit hash of a 200 x 150 picture. Hard lines (width 1, 5, 12), hard rectangles and ellipses, smooth lines, rectangles and ellipses, the pen (solid and 40% opacity), the eraser (hard and smooth), filled shapes through a `Painter`, and an old `.litepaint` file. The engine is integer arithmetic, so the hashes are the same on every compiler; they were also run at `-O3 -march=native -ffp-contract=fast` to check that the smooth lines' few floating-point operations do not depend on contraction. **A hash that changes means the picture changed**: render the scene, look at it, then update the number and say why in the commit.

### `tests/cases/history.inc`
`History` (`core/document/history.hpp`), `PixelBlock` and `PixelDeltaCommand` (`core/document/pixel_delta.hpp`), and how `AppState` keeps the view in step. A `CountCmd` command that adds to a counter and reports bytes stands in for real commands.

| Case | Tag | What it checks |
|---|---|---|
| History executes, undoes and redoes in order, and returns the box | `history` | execute, undo, redo order; the box each returns; nothing left to undo |
| History record adds an edit that is already on the page | `history` | `record` does not apply |
| History: a new command discards the redo steps | `history` | |
| History keeps at most kMaxSteps undo steps and drops the oldest | `history` | 50 steps; the oldest 25 of 75 cannot be undone |
| History counts bytes and drops the oldest steps over the budget | `history` | a 1000-byte budget with 400-byte steps keeps two |
| History never drops the newest step, even when it alone is over the budget | `history` | the last action can always be undone |
| History byte count follows undo and redo | `history` | |
| History starts with a 256 MiB budget and owns its commands | `history` | not copyable, nothrow movable |
| PixelBlock keeps a one-color square as that color, for free | `history` | solid detection, `bytes()`, `toBitmap` |
| PixelBlock writeTo puts its pixels at a place, solid or not | `history` | solid and not, clipped |
| PixelDeltaCommand applies the after pixels and reverts the before pixels | `history` | exact both ways, the box, the byte count |
| PixelDeltaCommand with several squares reports the box that holds them all | `history` | |
| AppState undo and redo say whether they did anything | `history` `app` | |
| AppState: undoing Clear makes the document differ from the saved one again | `history` `app` | dirty after undo (revisions only grow: it asks once too often, never too rarely) |
| AppState: Open and New start a fresh history | `history` `app` | the opened picture is the starting point, edits after it undo normally |

### `tests/cases/state.inc`
The parts `AppState` is made of, each used alone. Headers: `state/document_session.hpp`, `state/pending_action.hpp`, `state/ui_state.hpp`, `state/tool_state.hpp`. Defines the helpers `addDot(session, x)` and `stateTempFile(name)` in an anonymous namespace.

| Case | Tag | What it checks |
|---|---|---|
| DocumentSession starts clean and Untitled | `state` `dirty` | title `Untitled`, no path, not dirty |
| DocumentSession is dirty after an edit until markSaved | `state` `dirty` | an edit and a `clear()` make it dirty, `markSaved()` makes it clean |
| DocumentSession resetDocument gives a clean, nameless page of the size | `state` | a blank page and no history, the size, `Untitled`, no path, clean |
| DocumentSession saveTo and loadFrom round trip, and name the document | `state` `path` | the file's base name and path are set, both sides clean, the loaded document has a fresh history |
| DocumentSession: a failed load or save changes nothing | `state` `path` | the picture, title, path and saved revision stay; it is still dirty |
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
| Viewport dpr: layout first, then the first paint, fits at the real scale | `viewport` `dpr` | `setViewSize(1000, 628)` then `setDpr(2)` (the real app's order) gives the same zoom, geometry and bars as `setDpr(2)` then `setViewSize`: exactly 1.0, `pxScale()` 0.5, scroll 0 (it was 0.549) |
| Viewport dpr: the redone fit still shrinks a page too big for the view | `viewport` `dpr` | in a 400 x 300 view at dpr 2 the zoom is below 1 and equals `(300 − 2 x margin) x 2 / page height`: the refit uses device pixels |
| Viewport dpr: a first report of 1 leaves the startup fit as it was | `viewport` `dpr` | zoom and scroll are unchanged |
| Viewport dpr: a view the user has already zoomed is not fitted again | `viewport` `dpr` | after `zoomAboutCenter(3)`, `setDpr(2)` leaves the zoom at exactly 3 |
| Viewport dpr: only the first report refits; a later change keeps the zoom | `viewport` `dpr` | after a first `setDpr(1)`, `setDpr(2)` leaves the zoom and `pxScale()` becomes zoom / 2 |
| Viewport dpr: a New or Open before the first paint also fits at the real scale | `viewport` `dpr` | a 1500 x 1000 page in a 1000 x 628 view is shrunk (below 0.7) at dpr 1 and is exactly 1.0 after `setDpr(2)` |
| Viewport dpr: the first report changes the revision | `viewport` `dpr` | the canvas is told to repaint at the new zoom |
| Viewport dpr change keeps the scrolled point | `viewport` | after scrolling at dpr 1, `setDpr(2)` halves `scrollX` (tolerance 0.5) |
| Viewport revision changes on every state change | `viewport` | the revision changes on the first `setViewSize` and on `zoomAboutCenter`; the same `setViewSize` again, with no fit pending, leaves it unchanged |

### `tests/cases/bmp.inc`
26 cases. Files are made by hand (`bmpHand`: any header size, palette or masks, bottom-up or top-down) so the reader is held to what other programs write, not only to what our writer makes. The writer is held to exact bytes for a 2 x 2 picture, to the header fields at every depth, and to round trips (exact for 24 bits and for pictures made of palette colors; nearest-color for the rest). The robustness cases: every strict prefix of a file of each depth is refused, 6000 files with a few random bytes changed (many in the headers) never crash and never give an invalid picture (this is what ASan and UBSan are for), and hostile headers (huge, negative, zero or INT_MIN sizes, impossible depths, RLE, bad masks, palette overruns) are each refused with a reason before anything is made. Checked once by hand against Pillow in both directions (not part of the suite): see decisions.md D15.

### `tests/cases/save_as.inc`
18 cases. **Needs `cases/bmp.inc` first** (`Bytes`). `SaveRig` is an `AppState` writing through the real BMP/GIF/TIFF codec over the fake PNG/JPEG one, so a saved BMP can be read back for its depth and the fake records the JPEG quality it was given. With no worker pool a save runs before the call returns, so the whole flow is checked: a PNG, GIF or TIFF name saves at once; a JPEG or BMP name opens the options (nothing written, the document still unsaved), Save writes with the answer and remembers it, Ctrl+S reuses it without asking; Cancel and Escape write nothing and do not call back; a junk answer (quality 9999, a non-BMP type) is kept inside what a codec takes. The interplay with the "Save changes?" question is tested end to end: the options open over it, Escape leaves it up, and an answered save lets the waiting action go on. The safety cases open an old `.litepaint` file and check that Ctrl+S refuses to write into it and that its bytes are unchanged.

### `tests/cases/recent_files.inc`
15 cases: the list (order, dedupe, the cap, `onChange` and `revision` only on a real change, `load` cleaning, labels, UTF-8-safe cutting at every length), the text format (round trip, tolerant reading, hostile lines, 3000 random byte strings that must never crash), the config location for a Windows, an XDG and a HOME environment and for none, the file on disk (folders made, a damaged or oversized file is an empty list, a blocked folder is a false and not a crash), and AppState keeping the list through open, save, the background jobs and a failed open or save. Open recent: a missing file is taken off the list with a notice, and unsaved work is asked about first.

### `tests/cases/settings_file.inc`
13 cases. `CustomColors::restore` (the slots and the slot to fill next come back; a next slot that is no slot becomes the first empty one, or the first when all are full; a ring that wrapped carries on), `folderOf` (both separators, roots, a bare name, UTF-8), the exact text for the defaults and for a sample (so the format cannot change by accident), a round trip of settings with sparse custom slots, paths with spaces and `=` and non-ASCII letters, and the header rules (it must be the whole first line; another version, a prefix, a leading blank line, the old `LITEPAINT-RECENT` header: not a settings file; a header alone: the defaults). Reading is checked line by line: CRLF, no final newline, unknown keys, lines without `=`, a bad value leaving only its own key at the default, keys that are exact (case and spaces), a key given twice (the last valid value wins and a later broken one does not undo it), every kind of bad `custom.N` line and bad `custom_next`. Hostile input: a path that is too long, with a NUL or a stray CR, a key that is no key, 50 recent files (10 kept); writing leaves out what a line cannot hold. A property test feeds 4000 random and cut-off texts (valid keys with broken values, random bytes, over-long lines) and checks that what is understood is within every limit and writes out as text that reads back as the same settings, with the same text again. The location for a Windows, an XDG, a HOME and an empty environment, next to `recent.txt` in every one. On disk: folders made, no `.tmp` left, overwrite, a damaged file is no settings, a file damaged only in the middle still gives its good lines, a 2 MB file is refused, an empty file, a blocked folder is a false, a folder where the file should be.

### `tests/cases/recovery_files.inc`, `recovery.inc` and `recovery_commands.inc`
Crash recovery (decisions.md D22), 34 cases, tag `recovery`. `recovery_files.inc` is the `io/` half and holds the helpers (`rc` prefix) the other two use: `RcDir` (a made-up configuration folder), `rcWrite`, `rcMeta`, `rcSameLayers`. `recovery.inc` drives `AutoSave` with made-up times (`tick(state, 1015)`), with no pool (the write finishes inside the call) and with a real one (`[pool]`); a deliberately slow codec makes the exit race real, and removing the wait from `AutoSave::finish` makes that case fail. `recovery_commands.inc` answers the question and replays two crashes from one `AppState` to the next. Run under ThreadSanitizer and AddressSanitizer/UBSan; the dialog, the timer and the real kill are in manual-tests.md.

### `tests/cases/command_line.inc`
11 cases, tags `cmdline` and `appinfo` (the last case is both). The parser (files in order, empty arguments dropped, `-h`/`-v` long and short, unknown options and which one is reported, `--`), the help text, `makeAbsolute` with POSIX, Windows, UNC and UTF-8 paths, the OS part (a folder, and `argv` after the program name; the second only off Windows), and that `appinfo::kVersion` is what `CMakeLists.txt` sets (reads the file next to `tests/`, skipped when it is not there).

### `tests/cases/packaging.inc`
2 cases, tag `packaging`. Reads `packaging/linux/litepaint.desktop` and `packaging/windows/litepaint.iss` from the source tree and checks them against `openFileTypes()`: the desktop file's `MimeType` is exactly the MIME types of the extensions the program opens (and `Exec` takes `%f`, `Icon` and `StartupWMClass` are `litepaint`); the installer has an `OpenWithProgids` and a `SupportedTypes` entry for every extension, the `"<exe>" "%1"` command, `ChangesAssociations=yes`, every registry line under the `openwith` task, and the documents it ships exist. Both were checked by deleting a type from each file and watching the case fail. A new format added to Open but not to these files fails here first.

### `tests/cases/settings_store.inc`
10 cases. **Needs `cases/settings_file.inc` first** (`seSample`). What is captured from one `AppState` is what is put into another, through the real text; applying the defaults takes everything away; applying does not call the recent list's `onChange`. `lastFolder`: set by a save, an open and `noteRecent` (both kinds of path, a bare name or an empty one leaves it alone); a failed open or save leaves it alone, and a recent file that is gone is taken off the list but its folder stays. `SettingsStore`: nothing is written until something differs from what was just read; a toggle, a recent file, a custom color and a removed recent file each write once; toggling and toggling back writes nothing; deleting the file does not make it write; a new run starts from what the last one left and does not write it back. With no file nothing is read or written. Not fatal: a damaged file gives the defaults and is replaced after the next change, a folder where the file should be and a file where its folder should be give a false and no exception, and a failed write is not tried again every second but is tried again after a change. The old `recent.txt`: carried over once and written at once; ignored when the settings file is good (even if the old file changed), never deleted; used when the settings file is damaged; not used when a good file has an empty list.

### `tests/cases/tiff.inc`
18 cases. **Needs `cases/bmp.inc` included first** (it uses `Bytes`, `bmpNoise`, `bmpMade` and `samePixels`). `tiffHand` builds a file of any shape from a list of tags and strips (either byte order, any tag value, strips stored in any order with their offsets saying where), so the reader is held to what other programs write and not only to what our writer makes; a hostile directory is one more edit to the list. The orientation cases state the eight expected results by hand for a 3 x 2 picture. The robustness cases mirror BMP's and GIF's: every strict prefix of a one-strip and a two-strip file is refused, 6000 corrupted files (half of them with the damage in the directory) never crash or give an invalid picture, and sizes and strips that cannot be right (a picture of 8192 x 8192 or 1 x 67 million with a few bytes of data, strips that run off the file, a colour map of the wrong length) are refused with a reason before anything is made. Checked once by hand against Pillow in both directions, and the eight orientations against Pillow's `exif_transpose` (not part of the suite): see decisions.md D17.

### `tests/cases/gif.inc`
29 cases. **Needs `cases/bmp.inc` included first**: it uses its `Bytes`, `bmpNoise`, `bmpMade`, `samePixels` and `setLe16`. `gifHand` builds a file of any shape (screen, global and local tables, frames with offsets, interlacing, a graphic control extension, other extensions, with or without the trailer) so the reader is held to what other programs write; its interlace order is worked out separately from the reader's. The LZW coder is pinned to the GIF89a specification's own 10 x 10 sample, both ways (decoding its bytes, and writing the very same bytes), and round-tripped for every code size and six kinds of data up to 120000 pixels, which passes the 4096-entry table many times. The robustness cases mirror BMP's: every shorter stream and file is refused (or gives exactly the same picture when only the trailer is missing), 6000 corrupted files and 6000 corrupted streams never crash or give a wrong-sized result, and hostile headers are refused with a reason, among them a frame that claims 8192 x 8192 with four pixels of data, which must be refused as cut off without being allocated. Checked once by hand against Pillow in both directions (not part of the suite): see decisions.md D16.

### `tests/cases/view_aids.inc`
29 cases for the View tab's aids: the ruler scale and ticks (`[ruler]`, including negative pixels and hostile input), the grid (`[grid]`), the thumbnail layout and its mapping (`[navigator]`), `Viewport::centerOn`, `visibleDocBox` and the thumbnail press and drag (`[navigator][viewport]`), and `ViewOptions` (`[viewoptions]`). Tag `[view]` runs them all.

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

### `tests/cases/litepaint_import.inc`
Opening old `.litepaint` files: `litepaint::parse`, `looksLikeLitepaint`, `rasterize` (`io/litepaint_import.hpp`). The reader's strictness is in `litepaint_robust.inc`.

| Group | Tag | What it checks |
|---|---|---|
| reading | `import` | the documented text; version 1 means the default page, 2 has no modes (a white stroke stays normal); version 3 reads each mode; the mode numbers are the format's; `looksLikeLitepaint`; `baseName` |
| `rasterize` | `import` `rasterize` | a white page of the file's size; a stroke's color and width and round cap; a one-point stroke is a dot; one coat where a translucent stroke crosses itself; an erase stroke paints the page color; file order; strokes off the page, empty, and absurd widths and coordinates; **the same pixels as the pen makes through the same points** |

### `tests/cases/image_file.inc`
Opening and saving pictures (`io/image_file.hpp`, `io/atomic_file.hpp`) against the fake codec.

| Group | Tag | What it checks |
|---|---|---|
| formats | `imagefile` | `.jpg`, `.jpeg` in any case are JPEG, everything else PNG; the file written has the right format; JPEG quality 90 |
| round trip | `imagefile` | save then open gives the same picture, as PNG and as JPEG |
| opening | `imagefile` | a missing file; a file the codec cannot read gives the codec's reason; no codec installed; a picture over 8192 is refused; transparent and translucent pixels open over white; an old `.litepaint` is drawn (recognised by content); a damaged one is refused; an empty file |
| saving | `imagefile` | replaces an existing file and leaves no `.tmp`; a failed save keeps the old file and says why; a missing folder; an encoder failure writes nothing; `writeAtomically` with a writer that fails |

### `tests/cases/litepaint_robust.inc`
The old-format reader (`io/litepaint_import.hpp`) against cut-off, damaged, hostile and unusual input. LitePaint no longer writes the format, so the samples are literal text and `rbWrite`, **a writer that exists only in this file** to make well-formed files of any shape. The cases that tested the product's writer (under other locales, round trips of the writer's own output) went with it; the reader's cases are unchanged apart from the types (`litepaint::Loaded`, `litepaint::Stroke`).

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
| litepaint reads the same bytes under any locale | `io` `robust` | the same file read through both locales |
| litepaint: the reader reads any float the test writer can write, bit for bit | `io` `robust` | 300 seeded random pictures (page sizes, modes, colors, widths, points from awkward floats) written by `rbWrite` and read back identically |
| litepaint: a refused file does not affect reading the next one | `io` `robust` | a failed read leaves the destination as it was; the next good file reads |

### `tests/cases/app_state.inc`
`AppState`: files, unsaved changes, the status bar and the remembered path. Headers: `state/app_state.hpp`, `state/status_text.hpp`.

The memory readout is here too, tag `memory`: `byteSizeText` (units, half-up rounding, never `1024 KB` or `1024.0 MB`, zero-padded GB hundredths) and `memoryText` (every layer counted, the undo steps added, a new picture starting over).

It uses `drawOneStroke(AppState&)` and `dotCount` from `helpers.inc`, and defines **`std::string tempLitepaint(const char* name)`** (a path in the temp folder; the name is historical, the files are PNGs written by the fake codec).

| Case | Tag | What it checks |
|---|---|---|
| AppState open of a missing file fails and says so | `app` | `openFile` on a missing path returns false; the notice is `Could not open x.png: The file cannot be read`; the title is still `Untitled`; the existing picture stays |
| AppState save then open round trip sets the title | `app` | `saveFile` returns true, sets the title and the notice `Saved paint_test_state.png`; a second `AppState` opens the file, gets the same title and 1 stroke |
| AppState dropped files | `app` | an empty list gives a non-empty notice; two missing paths give `None of the 2 dropped files could be opened`; a missing path followed by a real file opens the real one, leaving 1 stroke |
| AppState starts clean | `dirty` | `dirty()` and `askingToSave()` are false |
| AppState becomes dirty on an edit and clean on save | `dirty` | an edit makes it dirty; `saveFile` makes it clean; another stroke makes it dirty again |
| AppState is dirty again after an undo past the save point | `dirty` | save, then undo: dirty; redo back to the same picture is **still** dirty (revisions only grow: the safe direction) |
| AppState clear and every other change to the picture make it dirty | `dirty` | save, then `clear()` of a picture with ink: dirty |
| AppState open leaves the new document clean | `dirty` | a dirty document that opens a file is clean afterwards |
| AppState failed open or save does not change the dirty state | `dirty` | a failed `openFile` and a failed `saveFile` leave it dirty |
| AppState guard runs the action at once when there is nothing to lose | `dirty` | on a clean document the action runs immediately and `askingToSave()` stays false |
| AppState guard waits for the answer when dirty | `dirty` | the action does not run, `askingToSave()` is true; `proceed()` runs it once and clears the question; a second `proceed()` runs nothing |
| AppState cancel drops the waiting action and keeps the work | `dirty` | after `cancelPending()` the question is gone, `proceed()` runs nothing, the picture is still dirty with its dot |
| AppState the newest guarded action replaces one still waiting | `dirty` | `guard(open)` then `guard(close)`: `proceed()` runs only the close |
| AppState save then proceed runs the waiting action | `dirty` | after `saveFile` and `proceed()` the waiting action ran and the document is clean; a new `guard` then runs at once |
| AppState dropped files are guarded | `dirty` | on a clean document a drop opens at once (2 dots, clean); on a dirty one it waits (the 1 dot stays), Cancel keeps it, and Don't save (`proceed`) opens the file |
| AppState has no hover until the pointer is over the canvas | `status` | `hoverValid()` is false and `cursorText()` is empty |
| AppState hover reports the document point under the pointer | `status` | at the page's top-left corner `hoverDoc().x` is 0 and the text is `0, 0`; 10.5 / 20.9 units in gives `10, 20` (rounded down) |
| AppState hover outside the page shows negative or past-the-edge numbers | `status` | 5 units left and half a unit above the page gives `-5, -1`; 900 units right gives a text starting `900, ` |
| AppState clearHover removes the position | `status` | after `setHover` the text is non-empty; after `clearHover()` it is empty |
| AppState hover position follows a zoom under a still pointer | `status` | zooming changes the text for the same screen point, and it equals `toDoc` of that point (rounded down) |
| AppState hover changes no revision, so it never repaints the canvas | `status` | 20 `setHover` calls and a `clearHover` leave the artwork and viewport revisions unchanged and the document clean |
| AppState zoomText is a rounded percentage | `status` | zoom 1, 0.5, 2 and 0.756 give `100%`, `50%`, `200%`, `76%` |
| AppState statusText describes the document | `status` | exactly `Untitled  -  816 x 1056 px  -  100%`; after an edit `* Untitled  -  816 x 1056 px  -  100%`; after New the size and zoom change |
| AppState statusText follows a new document and the title | `status` | after `newDocument(300, 200)` it contains `300 x 200 px` and `100%`, starts with `Untitled` and has no `*` |
| AppState statusText does not contain the cursor position | `status` | the hover text is not part of the status text |
| AppState has no current path until the first save or open | `path` | `currentPath` is empty and `saveToCurrent()` returns false |
| AppState remembers the path of a successful save | `path` | `currentPath` equals the path saved to |
| AppState saveToCurrent writes to the remembered path without asking | `path` | save, draw more, `saveToCurrent()` is true and the document is clean; a fresh `AppState` opening that file sees both strokes |
| AppState remembers the path of a successful open | `path` | after `openFile` the path is set; drawing and `saveToCurrent()` writes back into the opened file (2 dots on reopening) |
| AppState a failed save or open keeps the old path | `path` | a failed `saveFile` and a failed `openFile` leave `currentPath` as it was |
| AppState Save As to a new path changes the remembered path | `path` | saving to a second path makes it the current path and the title its base name |
| AppState a new document has no path, so Save asks where | `path` | after `newDocument` the path is empty and `saveToCurrent()` returns false (so it cannot overwrite the earlier file) |
| AppState a dropped file sets the remembered path too | `path` | `openDroppedGuarded(state, ...)` on a clean document sets `currentPath` |

### `tests/cases/tools.inc`
The `Tool` interface, `PenTool`, `EraserTool`, `HandTool`, `ToolSet`, and the tool fields of `AppState`. Headers: `core/tools/tool.hpp`, `tool_registry.hpp`, `pen_tool.hpp`, `eraser_tool.hpp`, `hand_tool.hpp`, `tool_set.hpp`, `state/app_state.hpp`.

It defines one helper in an anonymous namespace: **`struct ToolRig`** holds an `Artwork` (200 x 200), a `Brush`, a `pxScale` (1), the smoothing flag, a `ToolSet` and one tool, and forwards `down`, `move`, `up` and `cancel` with a `ToolContext` built the way the canvas builds it; `at(x, y)` and `inked(x, y)` read the picture.

| Case | Tag | What it checks |
|---|---|---|
| PenTool draws one stroke, one undo step, from press, move and release | `tools` `pen` | the edit is open while drawing, one step after, pixels at both ends and in the middle, undo leaves a blank page |
| PenTool paints a round line as wide as the brush | `tools` `pen` | a 9-wide line is 9 rows through the middle, with a round cap |
| PenTool click without moving leaves a dot of the brush width | `tools` `pen` | a 7-wide dot is about 38 pixels; a 1-wide dot on a pixel center is exactly one hard pixel |
| PenTool edges are anti-aliased | `tools` `pen` | soft pixels between ink and page |
| PenTool spacing is in screen units, so it follows the zoom | `tools` `pen` | at zoom 1 a move of 1 is dropped and 2 kept; zoomed in 4x the 1 is kept |
| PenTool uses the brush as it was at press time | `tools` `pen` | changing width and color after the press does not change the stroke |
| PenTool: a translucent stroke is not darker where it crosses itself | `tools` `pen` | out, back over itself and across: every pixel is the same single coat |
| PenTool cancel keeps the stroke and closes the edit | `tools` `pen` | |
| PenTool adds nothing after Clear (or a new document) in the middle of a stroke | `tools` `pen` | later moves and the release draw nothing and leave no edit open |
| PenTool: a second press starts a second step; a press with no release is closed by the next | `tools` `pen` | |
| PenTool follows the smooth path through the points it is given | `tools` `pen` | |
| PenTool can be driven through the Tool interface | `tools` `pen` | |
| AppState tool draws into the state's artwork with the state's brush | `tools` `app` | width and color from the state; dirty afterwards |
| AppState: the smoothing flag starts off | `tools` `app` | |
| EraserTool paints the page color over ink, whatever the pen color or opacity | `tools` `eraser` | fully white at 30% opacity and with a blue brush; ink outside the eraser stays red |
| EraserTool is undoable like any stroke | `tools` `eraser` | white on white is no edit; erasing ink undoes back to the ink |
| EraserTool has hard edges unless smoothing is on | `tools` `eraser` | no gray pixel without the flag, many with it |
| EraserTool's hard line is a round stamp pressed along a Bresenham line | `tools` `eraser` | exactly 63 + 3 x 65 + 63 pixels for a width-5 line of 61 steps |
| EraserTool inherits the pen's spacing and cancel | `tools` `eraser` | |
| kPageColor is opaque white | `tools` | |
| AppState: the eraser takes a pen stroke off the page | `tools` `app` | pen then eraser (a little wider than the pen's soft edge) leaves a blank page, two steps |
| The eraser is not a color the user drew with | `tools` | `usesColor()` is false for the eraser, true for the pen |
| A gesture goes on with the tool that started it, even after another is selected | `tools` `registry` | a rectangle drag continues while the active tool changes to the pen; the shape is on the picture |
| The Hand tool paints nothing and is not a color the user drew with | `tools` | all four events leave the picture blank, no edit, no step |
| PointerInfo defaults to a left-button mouse press | `tools` | button `Left`, pressure 0.5, no modifiers, pointer id 1 |
| AppState starts with the pen and its tool | `tools` `app` | `activeTool` is `Pen` and `currentTool()` is `tools.get(ToolId::Pen)` |
| AppState picks the tool from activeTool | `tools` `app` | switching to the eraser and back changes `currentTool()` to the matching object |
| kAllTools lists every tool once, with a tool for each | `tools` | `kToolCount` distinct ids, and `ToolSet::get` gives that many distinct objects |
| Tool letters are the documented ones and unique | `tools` | B, E, L, R, O, H for Pen, Eraser, Line, Rectangle, Ellipse, Hand; no two equal |
| Every tool has a name | `tools` | every name is longer than 2 characters, and `Rect` is `Rectangle` |
| Tool registry has one row per tool, in ToolId order | `tools` `registry` | `kToolInfos`, `kAllTools` and `kToolCount` agree; each row's id is its position and has a `make` |
| Tool registry: names are unique, keys are distinct capital letters | `tools` `registry` | no two tools share a name or a letter, every letter is `A` to `Z` |
| toolName and toolKey read the registry and say nothing for a non-tool | `tools` `registry` | both equal the row's fields; `ToolId::Count` gives `""` and `'\0'` |
| ToolSet makes each tool with its row's factory | `tools` `registry` | `typeid` of `get(id)` equals that of a tool made by the row's `make` (no tool class is named in the test) |
| ToolSet keeps one instance per tool, even when it is moved | `tools` `registry` | the same address on every call, and the same after `std::move`, so a `Tool&` stays valid |
| ToolSet gives the pen for a value that is not a tool | `tools` `registry` | `get(ToolId::Count)` is `get(ToolId::Pen)` |
| Only the Hand tool pans the view | `tools` | `pansView()` is true for `Hand` and false for the other five |
| AppState can select the Hand tool | `tools` `app` | `currentTool().pansView()` is true for `Hand`, false again for `Pen` |

### `tests/cases/basic_tools.inc`
`raster::floodFill` (region, 4-connectivity, corridor, snake, checkerboard, outside), `FillTool`, `PencilTool`, the Eraser's Color 2 and the color eraser, `PickerTool` and `MagnifierTool` (the requests they leave), `nextMagnifierZoom`, `Viewport::toLocal`, and `AppState::applyToolRequests` (color set, slot activated, back to the previous tool, a request is carried out once, the zoom keeps the point under the pointer). Uses `ToolRig` from `tools.inc`. Headers: `core/tools/{pencil,fill,picker,magnifier,eraser}_tool.hpp`, `core/raster/flood_fill.hpp`, `core/viewport/zoom_steps.hpp`, `state/app_state.hpp`.

### `tests/cases/fill_runs.inc`
The run-based fill. `raster::floodFill` against a plain queue fill, by pixel and by run, over noisy pictures that include fully transparent pixels of different RGB; `Painter::plotRun` against the same fill through single `plot` calls (pixels, painted box, undo, also after a weaker coat and a `restore`, in the opaque, translucent and Erase modes, with and without earlier coverage); `plotRun` at the picture's edges and across a chunk border. Tag `runs`. 4 cases. Helpers in an anonymous namespace: `PixelOnlyPainter`, `MarkSink`, `MarkRunSink`, `noisyPicture`, `referenceRegion`, `samePixels`, `fillPathsAgree`.

### `tests/cases/pen_cost.inc`
A guard on the Pen's CPU cost, tag `perf`. It fails when a move's cost starts to depend on the page instead of the move. Four cases, on a 1500-point spiral of 6-pixel steps: the box a move changes is about as big as the brush on a 4096 x 4096 page (no move marks the whole page changed); the stroke's undo step holds the squares it crossed (at most 24 of 128 x 128, never the page); a small and a 4096 x 4096 page get the same pixels; and a move costs the same on both pages, at most 3 ms, with the release at most 20 ms. **The first three are exact and run in every build. The timing case skips** in a Debug build (`NDEBUG` not set) and under AddressSanitizer or ThreadSanitizer (`LITEPAINT_TIMING_UNRELIABLE`), because wall-clock limits mean nothing there; it uses the best of three strokes and a ratio to the small page, so a slow machine does not fail it. Helpers (anonymous namespace): `penSpiral`, `PenRun`, `penMovesMs`; it uses `ToolRig` from `tools.inc`.

### `tests/cases/shapes.inc`
The shape geometry and the line, rectangle and ellipse tools. Headers: `core/tools/shape_geometry.hpp`, `shape_tool.hpp`, `line_tool.hpp`, `rect_tool.hpp`, `ellipse_tool.hpp`.

It defines helpers in an anonymous namespace: **`withMods`** (a `PointerInfo` with Shift and Alt), **`inkBox`** and **`inkSet`** (the box and the set of pixels that are not the page color), **`struct ShapeRig`** (an artwork, a brush of width 1, the zoom and the smoothing flag, and `drag(tool, from, to, shift, alt)`), and **`bresenhamSet`**.

| Case | Tag | What it checks |
|---|---|---|
| shape::constrainLine snaps to multiples of 45 degrees and keeps the length | `shapes` | near-horizontal, near-vertical, near-diagonal, negative and down-left drags snap to the right direction with the same length; the horizontal and vertical results have exactly 0 in the other coordinate |
| shape::constrainLine works from any start and with no length | `shapes` | a start away from the origin works; `a == b` returns `b` |
| shape::makeBox normalizes a drag in any direction | `shapes` | dragging up-left gives the same box with `x0 <= x1`, `y0 <= y1` |
| shape::makeBox square uses the longer side toward the pointer | `shapes` | a 10 x 4 drag gives a 10 x 10 box; dragging left keeps the sign |
| shape::makeBox from the center grows both ways | `shapes` | center (5, 5) to (8, 9) gives (2, 1)–(8, 9); with square, center (0, 0) to (3, -7) gives ±7 |
| shape::rectPoints is a closed outline of 5 points | `shapes` | the 4 corners in order, then the first again |
| shape::ellipsePoints lies on the ellipse and closes exactly | `shapes` | 65 points, each on the ellipse (within 0.0001), first and last exactly equal; rightmost, bottom, leftmost and top points at their quarter positions |
| LineTool draws a one pixel line exactly as Bresenham, as one undo step | `shapes` `line` | the pixels equal the Bresenham set; both ends; one step; undo blanks |
| LineTool with a wide brush has hard edges; with smoothing on, soft ones | `shapes` `line` | only color and page without the flag; gray with it |
| LineTool Shift snaps the end, Alt draws from the center | `shapes` `line` | a horizontal row; ink mirrored about the press point |
| Shape tools: the release event's modifiers decide the final shape | `shapes` | Shift while dragging, released without: not a square |
| RectTool draws a hollow one pixel outline, whichever way it is dragged | `shapes` `rect` | the box, the border's pixel count, an empty inside |
| RectTool with a wide brush has the brush as its thickness | `shapes` `rect` | the outer box grows by the stamp's reach |
| RectTool Shift makes a square and Alt grows from the center; smooth rectangle | `shapes` `rect` | |
| EllipseTool draws the closed ring of the box; Shift makes a circle; smooth ellipse | `shapes` `ellipse` | equals `outlineEllipse` of the box; a circle is as wide as tall |
| Shape tools: a click or a tiny drag draws nothing and is not an edit | `shapes` | blank, no step, same revision, edit closed; a click keeps the redo steps |
| Shape tools: the minimum drag is in screen units; rect and ellipse need both sides | `shapes` | |
| ShapeTool paints on the picture while dragging, with no ghost of where it was | `shapes` | **dragging around and ending at a point gives exactly the picture of dragging straight there**, for every shape, hard and smooth |
| ShapeTool restores what was under the shape, exactly, as it moves | `shapes` | a translucent ellipse over a red band: back to the original when it shrinks below the minimum and on cancel |
| ShapeTool cancel puts every pixel back and records nothing | `shapes` | pixels, revision and step count as before |
| ShapeTool: a translucent outline is one coat, corners and all | `shapes` | every inked pixel has the same color |
| ShapeTool uses the brush as it was at press time; a shape is one undo step | `shapes` | |
| ShapeTool events without a press are ignored; nothing is drawn after Clear in the middle of a drag | `shapes` | |
| ShapeTool: a shape off the page, or hanging over its edge, is clipped; drags thousands of pixels off the page survive | `shapes` | no hang, no overflow |
| ToolSet has a tool for every id | `shapes` `app` | |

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
| PenTool paints with the brush opacity | `brush` `tools` | at 50% a pixel in the middle of a line is the brush color at alpha 128 over the page |
| Opacity is read at press time, like the color and width | `brush` `tools` | lowering the opacity after the press keeps alpha 204 (0.8) |
| Shape tools use the brush opacity | `brush` `shapes` | at 25% the rectangle's outline is the same coat while dragging and after the release |
| EraserTool ignores the opacity and stays fully opaque | `brush` `tools` | at 20% the erased pixel is exactly `kPageColor` |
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
| PathSmoother gives exactly the steps smoothPath gives for the whole list | `smoothing` | 300 random point lists (with repeated points and sharp turns): the same steps in the same order |
| PathSmoother emits nothing for a single point, and a path only once there are two | `smoothing` | |
| PathSmoother runs one step behind the pointer until finish | `smoothing` | the vertex is drawn only when its next point is known |
| PathSmoother can be reused after finish or reset | `smoothing` | |

### `tests/cases/page.inc`
Variable page size, New document and file format v2. Headers: `core/document/page_size.hpp`, `drawing.hpp`, `viewport.hpp`, `io/litepaint_file.hpp`, `state/app_state.hpp`.

| Case | Tag | What it checks |
|---|---|---|
| The new picture is the default page, white | `page` | 816 x 1056, blank |
| Artwork reset sets the size, clamped to 1..8192 | `page` | `0, -4` gives 1 x 1; `100000, 9000` gives 8192 x 8192 |
| The biggest picture is 8192 x 8192, 268 MB of pixels | `page` | |
| parsePageSize accepts whole numbers from 1 to 8192 | `page` | `1`, `816`, `8192`, `  640 `, `0042` |
| parsePageSize rejects everything else | `page` | empty, spaces only, `0`, `8193`, `99999`, `100000`, `12a`, `-5`, `+5`, `1e3`, `3.5`, `1 2`, a non-ASCII digit |
| The page presets are in range and Letter is the default page | `page` | all four presets are within 1..8192, and the first is 816 x 1056 |
| Viewport setDocSize fits the new page | `page` `viewport` | a small page shows at exactly 100% with scroll 0; a 4000 x 3000 page gets the zoom at which its height fits |
| Viewport setDocSize resets a scrolled view | `page` `viewport` | after scrolling, a new page size resets both scrolls to 0 |
| Viewport setDocSize to the same size keeps the user's zoom | `page` `viewport` | the zoom and the revision are unchanged |
| Viewport maps the page corner to document 0,0 for a non-default page | `page` `viewport` | on a 1920 x 1080 page the corners map to (0, 0) and (1920, 1080) |
| AppState newDocument makes an empty clean page of the chosen size | `page` `app` | after a stroke, `newDocument(1920, 1080)` leaves no strokes or undo, the new size, a clean document, the title `Untitled` and the viewport page size |
| AppState newDocument re-fits the view to the new page | `page` `app` | a 300 x 200 page shows at 100%; going back to Letter gives the original fit |
| AppState open updates the page size and the view | `page` `app` | opening a 640 x 480 file sets the drawing size, the viewport page size and a clean document |
| AppState a failed open leaves the page size alone | `page` `app` | size and viewport page size stay |
| AppState New goes through the unsaved-changes question first | `page` `app` | with unsaved work, the New dialog does not open until `proceed()`; Cancel never opens it; a clean document opens it at once |
| AppState opens and closes the New dialog and counts the openings | `page` `app` | `openOverlay(NewDialog)` opens it and changes `openings(NewDialog)`; `closeOverlay` closes it |

---

## Not covered

Behavior that is described in [headers.md](headers.md) but that no case asserts today. These are the first places to add tests.

**The raster engine and `Artwork`**
- The speed targets (pen at 60 fps, undo under 50 ms, open under a second) are measured by hand, not asserted; see "Measurements" in [decisions.md](decisions.md). Unit tests would only be flaky on shared CI machines.
- A memory allocation that fails (`std::bad_alloc` in `Artwork::reset` is reported as "Not enough memory"; the test would need a 64-bit address space it cannot ask for).
- A `Painter` on a surface whose bitmap is replaced under it with a different size (the session changes first, so it stops; covered for a same-size replacement).
- `Artwork::touch` / `changed` called by a tool that writes pixels itself rather than through a `Painter` (no tool does yet selection will).
- Cross-compiler equality of the golden hashes: asserted by the cases, but only run where the cases run (GCC here; MSVC and clang in CI).

**`Notice`, `Brush`**
- The default 4-second lifetime of `Notice::set`, and clearing with an empty string.
- That the default brush color equals `kPalette[0]`, and the palette values.

**`Viewport`**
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

**Old `.litepaint` files and picture files**
- A stroke with 0 points is covered by `rasterize` (skipped) but not by the reader on its own.
- Very large stroke or point counts (the reservation caps).
- A directory that cannot be renamed over (a failed rename after a successful write).
- A real PNG or JPEG: the tests use the fake codec; `LiteuiImageCodec` is only checked by hand ([manual-tests.md](manual-tests.md)).

**`AppState`**
- That the title stays after a failed `saveFile`; the notice text and the dirty state are covered.
- `openDropped` with exactly one failing path (its own `Could not open <n>: <reason>` notice stays) and the exact text of the empty-drop notice.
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

### staged_shapes.inc and curve_polygon.inc  (tags `stage`, `box`, `curve`, `polygon`)

Shapes that stay editable until committed. Box shapes: eight handles in the overlay, settling is one undo step, a press elsewhere settles and starts the next shape, resizing a handle gives exactly the picture of drawing that box from the start (hard and smooth, four shape kinds), flipping, no jump when a handle is taken off center, one pixel minimum, moving leaves no ghost, reach in screen units, Escape and Enter, cancel of a handle drag, a replaced picture or Clear leaves the tool inert, a translucent shape stays one coat. Curve: line, Shift snap, bends, second bend commits, Enter, Escape, cancel, tool change. Polygon: double click, Enter and click-on-first-corner close identically, dragged first side, rubber band without ghosts, Shift, Escape, Backspace, tool change, overlay handle, outline/fill/smooth, replaced picture. AppState: Undo drops pending work first, selecting a tool, `guard`, New, Clear and save settle it.

### image_menu.inc  (tag `image`)

The Image menu on the whole picture. Headers: `core/document/page_transform.hpp`, `state/image_commands.hpp`. Helpers `imgPaint` and `imgCorners` (a 4 x 3 picture with a red, a green and a blue corner pixel).

| Case | What it holds |
|---|---|
| A turn moves the corners; undo and redo bring it back | exact positions after `RotateRight` and `RotateLeft`, size swaps, one step each |
| Four turns are the identity, each its own step | four undos restore the original |
| Flips and a half turn keep the size | `FlipHorizontal`, `FlipVertical`, `Rotate180`: corners and undo |
| Invert twice is the identity, alpha is kept | white page turns black; alpha 200 stays 200 |
| A change that changes nothing records nothing | blank page flipped, blank square turned: no step, same revision; a blank page turned a quarter is a step |
| A same-size change stores only the squares it changed | 1024 x 1024 flip costs under an eighth of the picture; a quarter turn counts one whole bitmap against the budget (D2) |
| An edit left open is committed first, as its own step | two undos: the transform, then the stroke |
| No selection turns the whole picture and the view follows | `state.viewport.docW()/docH()` swap, and swap back on undo |
| With a box selected only the box turns | the page keeps its size; pixels outside the box are untouched |
| An inverted selection cannot turn, but its colors can invert | `canTransformImage` false for Rotate and Flip, true for Invert Colors |
| A shape still being edited is committed before the turn | undo goes back through the turn, then the shape; redo returns both |
| resize: the form links width and height and converts units | keep ratio, percent and pixels |
| resize: whole-number scaling is exact and skew fills the corners | 2x enlargement, 45 degree skew, a result over 8192 is refused |
| canvas handles: hit outside the page, resize fills with Color 2, one undo | hit test and drag clamping only, despite the name |
| properties: units at 96 dpi and the black and white threshold | inches, centimeters, bad text, the threshold keeps alpha |
| history: a size change holds one bitmap through undo and redo | byte count and exact pixels over two round trips |
