# Architecture

How Paint is put together and the rules that keep it that way. For one entry per file see [headers.md](headers.md); for the tests see [testing.md](testing.md); for the saved format see [file-format.md](file-format.md).

## Layout

```
src/
├── main.cpp          the entry point
├── liteui_impl.cpp   compiles liteui's implementation: the one place that defines LITEUI_IMPLEMENTATION
├── app/              App: wires the state, the root view and the window together
├── ui/               everything that touches liteui widgets
│   ├── panels/       one class per screen region or overlay (bars, tool strip, canvas,
│   │                 color popup, dialogs); members of RootView. The canvas is seven files:
│   │                 canvas_panel (wires liteui's events to the parts), canvas_view_input
│   │                 (pan, scrollbars, wheel, Space), canvas_gesture (events to the active
│   │                 tool), canvas_drop (file drop), canvas_paint (drawing), canvas_damage
│   │                 (what to repaint), page_geometry (where the page sits)
│   ├── platform/     liteui implementations of the ports (image codec, clipboard)
│   ├── widgets/      reusable widgets, as plain functions returning a View
│   ├── file_commands.hpp, save_flow.hpp   the file commands (buttons, shortcuts, dialog share them)
│   └── root_view.hpp, window_bindings.hpp, color_convert.hpp,
│       damage_poller.hpp   the once-per-frame "has my picture gone stale?" checks (rule 19)
├── state/            AppState and the parts it is made of (DocumentSession, ToolState, UiState,
│                     PendingAction, Ports), which overlays are open (Overlays), status bar text;
│                     never includes liteui.hpp
├── core/             pure logic, never includes liteui.hpp
│   ├── color/        Rgba8 (core's own color), Hsv and hex text, ColorPicker, RecentColors
│   ├── geometry/     Point, stroke smoothing
│   ├── document/     Stroke (and its mode), Drawing (strokes, page size, revision, changed region), ChangedRegion (where the picture changed), History and its commands (undo/redo), page size presets
│   ├── brush/        Brush (color, width, opacity), palette, size presets, slider maths
│   ├── tools/        the Tool interface, Pen, Eraser, Hand, Line, Rect, Ellipse, the tool registry
│   │                 (one table row per tool), ToolSet
│   ├── viewport/     Viewport (zoom, scroll, pan: viewport.hpp, viewport.cpp, viewport_drag.cpp)
│   │                 and the scrollbar geometry it uses (view_geometry.hpp/.cpp)
│   ├── image/        RasterImage (a picture at the edge of a port) and the ImageCodec port
│   ├── clipboard/    the ClipboardPort
│   └── notice/       short-lived messages
├── io/               .litepaint file format, file names (core only)
└── workers/          WorkerPool: background threads, jobs finish on the UI thread (standard library only)
tests/                Catch2 tests, one .inc file per domain in cases/
docs/                 this file, headers.md, testing.md, roadmap.md, file-format.md, known-issues.md
third_party/liteui/   liteui.hpp, its CMake wrapper, vendored Wayland protocols
```

## The screen

```
┌ top bar ────────────────────────────────────────────────┐  36   File Edit View Tool | title (drag) | - [] x
├ palette bar ────────────────────────────────────────────┤  48   color button, palette, size presets, notice / zoom
├ brush bar ──────────────────────────────────────────────┤  44   preview, Size slider, Opacity slider
├ tool ┬──────────────────────────────────────────────────┤
│strip │  canvas  (fills the rest)                        │
│ 48   │                                                  │
├──────┴──────────────────────────────────────────────────┤
├ status bar ─────────────────────────────────────────────┤  28   title * size zoom strokes | cursor | hint
└─────────────────────────────────────────────────────────┘
overlays, absolute, above everything:  menu backdrop (90) < menu dropdowns (100) < color popup (100, panel 101) < New dialog (150) < "Save changes?" (200)
```

## Where state lives

All state is in one `AppState`, which is made of parts that each own one kind of state (`DocumentSession`, `ToolState`, `UiState`, a `PendingAction`) plus the `Viewport`. Nothing else owns anything that outlives an event, except the canvas's interaction state (which pointer is in a gesture, whether Space is held) and the popups' own scratch state (the picker's HSV, the dialog's text fields).

| State | Where | Notes |
|---|---|---|
| The picture, page size, undo/redo | `Drawing` | strokes, page size and a command history (`History`); `revision()` changes on every edit |
| Where the picture changed | `Drawing::takeChanged()` (a `ChangedRegion`) | one box that grows to hold every change since the last read, or "all"; drained by one reader, the canvas (rule 19) |
| Zoom, scroll, drag | `Viewport` | `revision()` changes on every view change |
| Next stroke's color, width, opacity | `ToolState::brush` (a `Brush`) | the color stays opaque; opacity is merged into a stroke's alpha when it is made |
| Selected tool, tool objects | `ToolState`: `activeTool`, `tools` | tools keep their own preview between events |
| Recent colors | `ToolState::recentColors` | filled when a gesture starts with a tool that uses color |
| Document title, path | `DocumentSession`: `title`, `currentPath` | the path is empty until the first save or open, and after New |
| Unsaved changes | `DocumentSession`: `savedRevision`, `dirty()` | dirty = the drawing's revision moved on since the last save or open |
| A question waiting for an answer | `AppState::guard()` / `PendingAction` | New, Open, drops and closing wait here while "Save changes?" is up |
| Popups and dialogs | `UiState::overlays()` (an `Overlays` set) | which overlays are open, how often each was opened, and which is on top; the overlays read it live. The "Save changes?" question is in the set too, open exactly while an action waits |
| Pointer over the canvas | `UiState::setHover()` | canvas-local coordinates; no revision, never repaints |

## Rules

1. Dependencies point one way: `main → app → ui → state → core`. `io` and `workers` depend on `core` only and not on each other; `state` may use both (it is where a job such as "write this file" is put together from them); `ui` and `app` may use them too. `workers` never includes `liteui.hpp` either. `core/`, `workers/`, `io/` and `state/` never include `liteui.hpp`. A file in a layer includes only layers below it (and its own), and `tests/cases/layering.inc` fails the build's tests if one does not.
2. `core/` and `io/` never include `liteui.hpp`, so they stay testable without a window.
3. Organize by domain (`core/viewport/`, `core/document/`), not by type. No `utils/` folder.
4. One `AppState`, one `App`. Panels receive state by reference and never own global state.
5. Modules start header-only (`.hpp`, everything defined in-class or `inline`), and `src/` is the include root: `#include "ui/widgets/button.hpp"`. When a header passes 300 lines, split it by responsibility (state apart from stateless arithmetic or drawing, as `viewport.hpp` / `view_geometry.hpp` and `color_popup.hpp` / `ui/widgets/color_picker_paint.hpp` were) and, when it helps, move definitions into a `.cpp` beside it; any `.cpp` under `src/` is picked up by the CMake glob. **The limit is enforced:** `tests/cases/layering.inc` fails when a file under `src/` is longer than 300 lines. `core/viewport/view_geometry.cpp` is the first `.cpp` under `core/`, so `litepaint_core` is a real static library; `viewport.hpp` was split the same way in Phase 0 (state and accessors in the header, zoom and fit in `viewport.cpp`, scrollbars and panning in `viewport_drag.cpp`), and `canvas_panel.hpp` into three parts it wires together (`canvas_view_input`, `canvas_gesture`, `canvas_drop`). Keep every file well below the limit so a feature never has to start with a split: today the closest are `io/litepaint_file.hpp` (287, rewritten in Phase 1) and `ui/panels/color_popup.hpp` (281).
6. `#define LITEUI_IMPLEMENTATION` appears in exactly one `.cpp`, `liteui_impl.cpp`, and that file includes nothing of the app. Everything else (`main.cpp` and every header it pulls in) sees only liteui's declarations, so editing the app does not recompile the library's ~19,000 lines and editing the library does not recompile the app. Build options that change liteui's behavior (`LITEUI_CANVAS_GL`, `LITEUI_PROFILE`) are compile definitions of the `liteui` target, so every translation unit sees the same ones.
7. UI changes the app through named operations (`drawing.beginStroke()`, `drawing.addStroke()`, `state.undo()`, `state.newDocument()`, `state.openFile()`), never by editing core data structures field by field, and never through globals.
8. Repaint is driven by revision counters (`Drawing::revision()`, `Viewport::revision()`, `ToolSet::previewRevision()`): a canvas compares them with `!=` in the check it registers with the `DamagePoller` (rule 19), once per frame. Handlers never set a dirty flag. The one exception is the hover position, which has no revision on purpose: the status bar reads it live, so moving the mouse never repaints the canvas.
9. liteui copies a `View` when it is added to a parent, so widgets are functions returning a `View`, not classes. A class (and `= delete` copy) is only for objects whose lambdas capture `this`: `RootView`, the panels, the popup and the dialogs.
10. Any `static_assert` tying a core constant to liteui (e.g. `kScrollbarSize == kScrollbarThickness`) lives in `ui/`, not `core/`.
11. **Tools.** A tool is a class in `core/tools/` that turns pointer events into changes of the document. The canvas converts each event to document units, builds a `ToolContext` (drawing, brush, current `pxScale`) and calls the tool. A tool changes the document only through `Drawing`'s named operations, and keeps no liteui types. A whole gesture (`pointerDown`, moves, then `pointerUp` or `cancel`) goes to the tool that got the press, even if the selected tool changes in the middle. A tool that only moves the view (Hand) says so through `pansView()` and never receives events: view changes stay in the canvas, because they are not document changes.
12. **A stroke is the only document primitive.** The pen, the eraser and the shape tools (a line is 2 points, a rectangle 5, an ellipse 65) all produce `Stroke`s, so undo, the file format and the renderer have nothing to special-case. A stroke's `mode` says how it combines with what is under it: `Normal` paints its color, `Erase` removes what is under it. The eraser makes `Erase` strokes (they carry `kPageColor`, which is only what a renderer without real erasing paints). How `Erase` *looks* is decided in one place, `paintColor()` in `ui/panels/canvas_paint.hpp`: today the page color, and real transparency once strokes are drawn into their own layer. Smoothing happens only when strokes are drawn (`core/geometry/smoothing.hpp`), never in the stored points. The bitmap plans of Phase 2 change this rule, so change it on purpose, in `architecture.md`, not by adding a second primitive on the side.
13. **Anything that can throw work away goes through `AppState::guard()`.** New, Open, a file drop and closing the window call it; it asks "Save changes?" first when `dirty()`, and runs the action at once otherwise. The file commands (`ui/file_commands.hpp`) are shared by the buttons, the shortcuts and the dialog so they cannot drift apart.
14. **The viewport follows the drawing's page size.** Whatever replaces the page (`newDocument`, `openFile`) calls `syncViewportToDrawing()`; the canvas never assumes a size. Undo and redo can change the page size too (a Resize step), so the UI calls `state.undo()` / `state.redo()`, which re-sync the viewport, and never `drawing.undo()` directly.
15. **Overlays.** A popup or dialog is a full-window `Position::Absolute` view added last to the root, shown while it is open in `state.overlays()`, read through a live `Style::display`. It swallows presses and the wheel (so nothing underneath reacts) and, for a popup, closes on a press outside its panel. **liteui's `zIndex` is global, not per parent:** every absolute view in the tree is one layer in a single list sorted by `zIndex`, used for painting and for hit-testing alike, and the topmost layer with a handler under the pointer wins. Two consequences: an absolute view nested inside an overlay needs a *higher* `zIndex` than the overlay, or the overlay would sit on top of it and take its presses; and a dialog's panel is simpler as an ordinary child of its overlay (the confirm and New dialogs do this) than as a second absolute view (the color popup, whose panel is at 101 over its overlay at 100). Overlay `zIndex` values: 100/101, 150, 200. **Overlays can stack** (closing the window while the New dialog is open puts the "Save changes?" question over it), so `Overlays` is a set with a fixed priority, not a single value: the order of `enum class Overlay` (`state/overlays.hpp`) is the priority, and it must match the `zIndex` order. What Escape closes (`AppState::dismissTopOverlay()`: the overlay on top), and whether the tool and file shortcuts may run (`overlays().any()`, `overlays().dialogOpen()`), are decided there, in `state/`, never by a panel or by `window_bindings.hpp` looking at flags.
16. **Changing the file format** means raising `kCurrentVersion` (now 3, so the next change writes `LITEPAINT4`), adding a line for the new version to `detail::featuresOf` and nothing else to the versions before it, keeping the reader for every older version, and updating `file-format.md` and its golden tests in the same change. Never write "is this the current version" in the reader: it is how an old file gets read as a new one when the current version moves on. The writer is atomic (temporary file, then rename) and writes numbers that read back exactly. **Numbers in files go through `io/text_numbers.hpp`** (`std::to_chars` / `std::from_chars`), never through `<<` and `>>`, which follow the stream's locale. The reader is strict, and the file must be exactly what its counts say (see `file-format.md`); a file is either refused with the open document untouched, or read into a drawing that writes and reads back unchanged.
17. **Every edit of the document is a command.** An edit is a `Command` (`core/document/history.hpp`: `apply()` and `revert()`), run through `Drawing`, and one user action is one undo step: a stroke (pen: recorded when it ends), a shape, Clear, a page-size change. A command owns what it removed (it moves strokes, never copies them), and `revert()` must leave the page exactly as it was. A new kind of edit adds a command and a named operation on `Drawing`; it never reaches around the history. Any edit discards the redo steps, and `History` keeps at most `History::kMaxSteps` (1000) undo steps, dropping the oldest. Replacing the whole document (New, Open: `setDocument`, `reset`, `setStrokes`) starts a fresh history: the loaded picture is the starting point, not a series of steps. `Drawing` owns its commands, so it moves but cannot be copied.

18. **Background work.** A worker thread never touches the document, the view, the notice or any `AppState` part. It is handed a copy (`Drawing::snapshot()`, a path) and returns a value; everything that uses the result runs as a *completion* on the UI thread, when the App's wake handler calls `state.background.pump()`. A completion first checks that the document is still the one the job was started for (`DocumentSession::generation()`, `Drawing::revision()`): a save marks the *snapshot's* revision as saved (`markSavedAt`), so edits made meanwhile stay unsaved, and an open whose document changed meanwhile is discarded (`JobResult::Discarded`), never written over the user's work. One file job runs at a time (`BackgroundState`). The "Save changes?" flow continues only from the completion of a save that succeeded. `App` declares its `WorkerPool` **last**, so it is joined first: liteui requires every thread that can call `wake()` to be gone before the window is destroyed. With no pool installed (the unit tests) a job runs to the end inside the call, which is how the async operations are checked against the plain ones.

19. **Repaint is damage, and the damage is reported in one place.** A canvas does not give liteui a dirty source to poll; it gets a `CanvasDamage` from the `DamagePoller` (`ui/damage_poller.hpp`) and assigns it to `View::canvasDamage`. `watch(fn)` is for a canvas that only knows *whether* it is stale (slider, brush preview, color button, the popups): `fn` returns true and the poller invalidates the whole canvas. `track(fn)` is for one that knows *where*: `fn` gets the damage and invalidates all of it or a rectangle. `App` owns one poller (declared before `rootView_` and `ui_`) and runs `poll()` from `ui_.setPollHandler`, once per frame, before liteui reads any source. The main canvas is **retained** (`canvasRetained`): it keeps its pixels, and a repaint redraws only the damaged rectangle, so `paintCanvas` skips strokes that cannot reach that rectangle (`strokeOutside`). What the canvas reports is decided by `CanvasDamageTracker` (`ui/panels/canvas_damage.hpp`): a stroke drawn or extended reports its box only (`Drawing::takeChanged()`, a `ChangedRegion`), a moving shape preview reports the box it left plus the box it fills, and everything else (zoom, pan, resize, undo, redo, clear, a new page, the drop highlight) reports the whole canvas. **The rule is: a repaint may be too big, never too small.** So (a) any new `Drawing` operation must either mark its box (`markStroke`) or call `changed_.addAll()`, and a drawing change that reports nothing is treated as "everything"; (b) a box is in document units and is put on the canvas only through `pageGeometry()` (`ui/panels/page_geometry.hpp`), the same function the painter uses, so the two cannot disagree by a pixel; (c) `takeChanged()` has one reader. Pure region arithmetic (`Bounds`, `pointsBounds`, `ChangedRegion`) lives in `core/document/changed_region.hpp` so it is unit-tested; the tracker and the poller are UI and are checked by hand.

20. **Platform services are ports.** `core/`, `io/` and `state/` cannot include liteui, but liteui owns the PNG/JPEG codecs and the system clipboard. What the program needs from them is an interface in `core/` (`ImageCodec` in `core/image/`, `ClipboardPort` in `core/clipboard/`), exchanging plain data (`RasterImage`) and bytes, never a liteui type. `AppState::ports` (`state/ports.hpp`) holds one of each, starting as a null object that refuses everything, so a caller never checks for a missing port. `App` installs the liteui implementations from `ui/platform/` at start-up (declared before the state that points at them), exactly as it installs the `WorkerPool`; a test installs a fake. A new platform service (a file dialog result, a font list) is a new port the same way: interface and null object in `core/<domain>/`, a field in `Ports`, the real implementation in `ui/platform/`, a fake in `tests/cases/ports.inc`. No layering rule changes for this: the interface is in `core/`, the implementation is in `ui/`, which may include both.

## Adding things

| To add | Where | Also |
|--------|-------|------|
| Feature logic | `src/core/<domain>/` | test cases in `tests/cases/<domain>.inc` and one `#include` in `tests/litepainttests.cpp` |
| A panel | `src/ui/panels/<name>.hpp`, as a member of `RootView` | a field in the `state/` part that fits (`UiState` for what only matters on screen) if it needs state |
| A reusable widget | `src/ui/widgets/<name>.hpp`, a function returning `View` | follow `makeButton`. A widget that repaints when something changes takes a `DamagePoller&` and sets `v.canvasDamage = damage.watch(...)` (rule 19); `RootView` passes the poller down |
| A tool (eraser, line, ...) | a `Tool` subclass in `src/core/tools/`, a value in `enum class ToolId` (before `Count`), and **one row** in `kToolInfos` (`src/core/tools/tool_registry.hpp`: id, name, letter, factory), in enum order | **one row** in `kToolIcons` (`ui/panels/tool_strip.hpp`) and its icon in `ui/widgets/tool_icons.hpp`. Nothing else: the tool strip, the tooltip, the letter shortcut and the `ToolSet` all come from the tables, and the compiler rejects a missing or misordered row, a missing icon or a reused letter. A shape tool derives from `ShapeTool` and only writes `shapePoints`. No test needs changing |
| A popup or dialog | a panel class in `src/ui/panels/` that builds an absolute overlay | a value in `enum class Overlay` (`state/overlays.hpp`) at the place that matches its priority, a `zIndex` in the same order, `state.overlays().isOpen(...)` in its `display` (and `openings(...)` if it refills); Escape and the shortcut gates follow from `Overlays` (a dialog that must block the file shortcuts is added to `Overlays::dialogOpen()`); added last in `RootView`; mind the global `zIndex` rule. Cases in `tests/cases/overlays.inc` |
| What the status bar says about the state | `src/state/status_text.hpp`, a free function of the state | a case in `tests/cases/app_state.inc` |
| A kind of state | a field in the `state/` part that owns that kind (document, tools, ui); a new part only for a new kind | the part must not include `AppState` (it is tested alone in `tests/cases/state.inc`) |
| A guarded action (anything that may discard work) | call `state.guard(...)` | the question is shown by the existing confirm dialog |
| An edit that changes the document (anything undoable) | a `Command` subclass in `src/core/document/history.hpp` and a named operation on `Drawing` that runs it through the history | cases in `tests/cases/history.inc`: after `apply`, `revert` and `apply` again the page must be identical; see rule 17. It must also report what it changed (`markStroke` for a stroke, `changed_.addAll()` otherwise) with a case tagged `[changed]` in `tests/cases/drawing.inc`; see rule 19 |
| A platform service (image codec, clipboard, ...) | an interface and a null object in `src/core/<domain>/`, a field in `Ports` (`src/state/ports.hpp`) | the liteui implementation in `src/ui/platform/`, installed by `App`; a fake and cases in `tests/cases/ports.inc`; see rule 20 |
| A file command | `src/ui/file_commands.hpp` | the button, the shortcut and the dialog call it |
| A shortcut | `src/ui/window_bindings.hpp` | ignore it while a popup or dialog with text fields is open if it is a plain letter |
| Settings / file I/O | `src/io/` | depends on `core/` only; see rule 16 for the file format |
| Background work | the generic machinery in `src/workers/`; the job itself (what to run, what to do with the result) in `src/state/` (see `state/file_jobs.hpp`) | rule 18; cases in `tests/cases/workers.inc` and `file_jobs.inc`, and run them under ThreadSanitizer |

Free functions defined in a header must be `inline`.

## Tests

Tests cover `core/`, `io/` and `state/`, because none of them include liteui. Any `.cpp` under `src/core/`, `src/io/` or `src/state/` is compiled into both the app and the test executable, so it must not include `liteui.hpp`. The `src/ui/` headers have no unit tests: they are checked by compiling against `liteui.hpp` and by hand with `docs/manual-tests.md`, which is why logic that can be decided without a window (the picker maths, the status text, the dirty tracking, the tool geometry) lives in `core/` or `state/` and not in a panel (the changed-region arithmetic behind the retained canvas is one such case: `core/document/changed_region.hpp`).

## Checks

What the build and CI hold litepaint's own code to (liteui and Catch2 are treated as system headers and never judged). Each is a CMake option or preset; the names are in [headers.md](headers.md), under `CMakeLists.txt` and `CMakePresets.json`.

| Check | How to run it | What it catches |
|---|---|---|
| Strict warnings | on by default (`LITEPAINT_WARNINGS`): `-Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wsign-conversion -Wold-style-cast -Wdouble-promotion -Wformat=2 -Wimplicit-fallthrough -Wnon-virtual-dtor -Woverloaded-virtual` on GCC and Clang, `/W4` on MSVC | implicit narrowing, shadowing, C-style casts, copies in range-for loops |
| Warnings as errors | `cmake --preset gcc-release-strict` (`LITEPAINT_WERROR`) | the same, as a failing build. CI runs it as its own job, so a compiler upgrade's new warning cannot block the other builds |
| Sanitizers | `cmake --preset gcc-debug-asan` (`LITEPAINT_SANITIZE`) | memory errors, leaks and undefined behavior in the unit tests (the app is not sanitized) |
| clang-tidy | `-DLITEPAINT_CLANG_TIDY=ON` (config: `.clang-tidy`) | use after move, unchecked optionals, exceptions escaping, and the static analyzer's findings. A curated set that is at zero findings and must stay there |
| Layering and size | the `[layering]` unit tests | an include that points up a layer, `liteui.hpp` in `core/`, `io/` or `state/`, a source file over 300 lines |

Keep new code at zero for all of them: a warning that is not worth fixing is a sign the warning, not the code, should change, and that is a decision for `CMakeLists.txt` or `.clang-tidy`, with a reason written next to it.
