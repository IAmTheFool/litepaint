# Architecture

How Paint is put together and the rules that keep it that way. For one entry per file see [headers.md](headers.md); for the tests see [testing.md](testing.md); for the saved format see [file-format.md](file-format.md).

## Layout

```
src/
├── main.cpp          only .cpp in the app; defines LITEUI_IMPLEMENTATION
├── app/              App: wires the state, the root view and the window together
├── ui/               everything that touches liteui widgets
│   ├── panels/       one class per screen region or overlay (bars, tool strip, canvas,
│   │                 color popup, dialogs); members of RootView
│   ├── widgets/      reusable widgets, as plain functions returning a View
│   ├── file_commands.hpp, save_flow.hpp   the file commands (buttons, shortcuts, dialog share them)
│   └── root_view.hpp, window_bindings.hpp, color_convert.hpp
├── state/            AppState and the parts it is made of (DocumentSession, ToolState, UiState,
│                     PendingAction), which overlays are open (Overlays), status bar text;
│                     never includes liteui.hpp
├── core/             pure logic, never includes liteui.hpp
│   ├── color/        Rgba8 (core's own color), Hsv and hex text, ColorPicker, RecentColors
│   ├── geometry/     Point, stroke smoothing
│   ├── document/     Stroke (and its mode), Drawing (strokes, page size, revision), History and its commands (undo/redo), page size presets
│   ├── brush/        Brush (color, width, opacity), palette, size presets, slider maths
│   ├── tools/        the Tool interface, Pen, Eraser, Hand, Line, Rect, Ellipse, the tool registry
│   │                 (one table row per tool), ToolSet
│   ├── viewport/     zoom, scroll, scrollbar and pan math
│   └── notice/       short-lived messages
├── io/               .litepaint file format, file names (core only)
└── workers/          background threads (when needed)
tests/                Catch2 tests, one .inc file per domain in cases/
docs/                 this file, headers.md, testing.md, roadmap.md, file-format.md, known-issues.md
third_party/liteui/   liteui.hpp, its CMake wrapper, vendored Wayland protocols
```

## The screen

```
┌ palette bar ────────────────────────────────────────────┐  48   color button, palette, size presets, notice / zoom
├ brush bar ──────────────────────────────────────────────┤  44   preview, Size slider, Opacity slider
├ file / zoom bar ────────────────────────────────────────┤  42   New Open Save Save As Clear Undo Redo Zoom Fit
├ status bar ─────────────────────────────────────────────┤  28   title * size zoom strokes | cursor | hint
├ tool ┬──────────────────────────────────────────────────┤
│strip │  canvas  (fills the rest)                        │
│ 48   │                                                  │
└──────┴──────────────────────────────────────────────────┘
overlays, absolute, above everything:  color popup (100, panel 101) < New dialog (150) < "Save changes?" (200)
```

## Where state lives

All state is in one `AppState`, which is made of parts that each own one kind of state (`DocumentSession`, `ToolState`, `UiState`, a `PendingAction`) plus the `Viewport`. Nothing else owns anything that outlives an event, except the canvas's interaction state (which pointer is in a gesture, whether Space is held) and the popups' own scratch state (the picker's HSV, the dialog's text fields).

| State | Where | Notes |
|---|---|---|
| The picture, page size, undo/redo | `Drawing` | strokes, page size and a command history (`History`); `revision()` changes on every edit |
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

1. Dependencies point one way: `main → app → ui → state → core`. `io` depends on `core` only; `state` may use `io`; `workers` (when they exist) depend on `core` only. `core/`, `io/` and `state/` never include `liteui.hpp`. A file in a layer includes only layers below it (and its own), and `tests/cases/layering.inc` fails the build's tests if one does not.
2. `core/` and `io/` never include `liteui.hpp`, so they stay testable without a window.
3. Organize by domain (`core/viewport/`, `core/document/`), not by type. No `utils/` folder.
4. One `AppState`, one `App`. Panels receive state by reference and never own global state.
5. Modules start header-only (`.hpp`, everything defined in-class or `inline`), and `src/` is the include root: `#include "ui/widgets/button.hpp"`. When a header passes roughly 300 lines, move its definitions into a `.cpp` beside it; any `.cpp` under `src/` is picked up by the CMake glob. Headers over that line today: `core/viewport/viewport.hpp` (346) and `ui/panels/color_popup.hpp` (323); move them the next time they are touched. `ui/panels/canvas_panel.hpp` (297) is next.
6. `#define LITEUI_IMPLEMENTATION` appears in exactly one `.cpp`, `main.cpp`.
7. UI changes the app through named operations (`drawing.beginStroke()`, `drawing.addStroke()`, `state.undo()`, `state.newDocument()`, `state.openFile()`), never by editing core data structures field by field, and never through globals.
8. Repaint is driven by revision counters (`Drawing::revision()`, `Viewport::revision()`, `ToolSet::previewRevision()`): a canvas compares revisions in its dirty source, with `!=`. Handlers never set a dirty flag. The one exception is the hover position, which has no revision on purpose: the status bar reads it live, so moving the mouse never repaints the canvas.
9. liteui copies a `View` when it is added to a parent, so widgets are functions returning a `View`, not classes. A class (and `= delete` copy) is only for objects whose lambdas capture `this`: `RootView`, the panels, the popup and the dialogs.
10. Any `static_assert` tying a core constant to liteui (e.g. `kScrollbarSize == kScrollbarThickness`) lives in `ui/`, not `core/`.
11. **Tools.** A tool is a class in `core/tools/` that turns pointer events into changes of the document. The canvas converts each event to document units, builds a `ToolContext` (drawing, brush, current `pxScale`) and calls the tool. A tool changes the document only through `Drawing`'s named operations, and keeps no liteui types. A whole gesture (`pointerDown`, moves, then `pointerUp` or `cancel`) goes to the tool that got the press, even if the selected tool changes in the middle. A tool that only moves the view (Hand) says so through `pansView()` and never receives events: view changes stay in the canvas, because they are not document changes.
12. **A stroke is the only document primitive.** The pen, the eraser and the shape tools (a line is 2 points, a rectangle 5, an ellipse 65) all produce `Stroke`s, so undo, the file format and the renderer have nothing to special-case. A stroke's `mode` says how it combines with what is under it: `Normal` paints its color, `Erase` removes what is under it. The eraser makes `Erase` strokes (they carry `kPageColor`, which is only what a renderer without real erasing paints). How `Erase` *looks* is decided in one place, `paintColor()` in `ui/panels/canvas_paint.hpp`: today the page color, and real transparency once strokes are drawn into their own layer. Smoothing happens only when strokes are drawn (`core/geometry/smoothing.hpp`), never in the stored points. The bitmap plans of Phase 2 change this rule, so change it on purpose, in `architecture.md`, not by adding a second primitive on the side.
13. **Anything that can throw work away goes through `AppState::guard()`.** New, Open, a file drop and closing the window call it; it asks "Save changes?" first when `dirty()`, and runs the action at once otherwise. The file commands (`ui/file_commands.hpp`) are shared by the buttons, the shortcuts and the dialog so they cannot drift apart.
14. **The viewport follows the drawing's page size.** Whatever replaces the page (`newDocument`, `openFile`) calls `syncViewportToDrawing()`; the canvas never assumes a size. Undo and redo can change the page size too (a Resize step), so the UI calls `state.undo()` / `state.redo()`, which re-sync the viewport, and never `drawing.undo()` directly.
15. **Overlays.** A popup or dialog is a full-window `Position::Absolute` view added last to the root, shown while it is open in `state.overlays()`, read through a live `Style::display`. It swallows presses and the wheel (so nothing underneath reacts) and, for a popup, closes on a press outside its panel. **liteui's `zIndex` is global, not per parent:** every absolute view in the tree is one layer in a single list sorted by `zIndex`, used for painting and for hit-testing alike, and the topmost layer with a handler under the pointer wins. Two consequences: an absolute view nested inside an overlay needs a *higher* `zIndex` than the overlay, or the overlay would sit on top of it and take its presses; and a dialog's panel is simpler as an ordinary child of its overlay (the confirm and New dialogs do this) than as a second absolute view (the color popup, whose panel is at 101 over its overlay at 100). Overlay `zIndex` values: 100/101, 150, 200. **Overlays can stack** (closing the window while the New dialog is open puts the "Save changes?" question over it), so `Overlays` is a set with a fixed priority, not a single value: the order of `enum class Overlay` (`state/overlays.hpp`) is the priority, and it must match the `zIndex` order. What Escape closes (`AppState::dismissTopOverlay()`: the overlay on top), and whether the tool and file shortcuts may run (`overlays().any()`, `overlays().dialogOpen()`), are decided there, in `state/`, never by a panel or by `window_bindings.hpp` looking at flags.
16. **Changing the file format** means raising `kCurrentVersion` (now 3, so the next change writes `LITEPAINT4`), adding a line for the new version to `detail::featuresOf` and nothing else to the versions before it, keeping the reader for every older version, and updating `file-format.md` and its golden tests in the same change. Never write "is this the current version" in the reader: it is how an old file gets read as a new one when the current version moves on. The writer is atomic (temporary file, then rename) and writes numbers that read back exactly. **Numbers in files go through `io/text_numbers.hpp`** (`std::to_chars` / `std::from_chars`), never through `<<` and `>>`, which follow the stream's locale. The reader is strict, and the file must be exactly what its counts say (see `file-format.md`); a file is either refused with the open document untouched, or read into a drawing that writes and reads back unchanged.
17. **Every edit of the document is a command.** An edit is a `Command` (`core/document/history.hpp`: `apply()` and `revert()`), run through `Drawing`, and one user action is one undo step: a stroke (pen: recorded when it ends), a shape, Clear, a page-size change. A command owns what it removed (it moves strokes, never copies them), and `revert()` must leave the page exactly as it was. A new kind of edit adds a command and a named operation on `Drawing`; it never reaches around the history. Any edit discards the redo steps, and `History` keeps at most `History::kMaxSteps` (1000) undo steps, dropping the oldest. Replacing the whole document (New, Open: `setDocument`, `reset`, `setStrokes`) starts a fresh history: the loaded picture is the starting point, not a series of steps. `Drawing` owns its commands, so it moves but cannot be copied.

## Adding things

| To add | Where | Also |
|--------|-------|------|
| Feature logic | `src/core/<domain>/` | test cases in `tests/cases/<domain>.inc` and one `#include` in `tests/litepainttests.cpp` |
| A panel | `src/ui/panels/<name>.hpp`, as a member of `RootView` | a field in the `state/` part that fits (`UiState` for what only matters on screen) if it needs state |
| A reusable widget | `src/ui/widgets/<name>.hpp`, a function returning `View` | follow `makeButton` |
| A tool (eraser, line, ...) | a `Tool` subclass in `src/core/tools/`, a value in `enum class ToolId` (before `Count`), and **one row** in `kToolInfos` (`src/core/tools/tool_registry.hpp`: id, name, letter, factory), in enum order | **one row** in `kToolIcons` (`ui/panels/tool_strip.hpp`) and its icon in `ui/widgets/tool_icons.hpp`. Nothing else: the tool strip, the tooltip, the letter shortcut and the `ToolSet` all come from the tables, and the compiler rejects a missing or misordered row, a missing icon or a reused letter. A shape tool derives from `ShapeTool` and only writes `shapePoints`. No test needs changing |
| A popup or dialog | a panel class in `src/ui/panels/` that builds an absolute overlay | a value in `enum class Overlay` (`state/overlays.hpp`) at the place that matches its priority, a `zIndex` in the same order, `state.overlays().isOpen(...)` in its `display` (and `openings(...)` if it refills); Escape and the shortcut gates follow from `Overlays` (a dialog that must block the file shortcuts is added to `Overlays::dialogOpen()`); added last in `RootView`; mind the global `zIndex` rule. Cases in `tests/cases/overlays.inc` |
| What the status bar says about the state | `src/state/status_text.hpp`, a free function of the state | a case in `tests/cases/app_state.inc` |
| A kind of state | a field in the `state/` part that owns that kind (document, tools, ui); a new part only for a new kind | the part must not include `AppState` (it is tested alone in `tests/cases/state.inc`) |
| A guarded action (anything that may discard work) | call `state.guard(...)` | the question is shown by the existing confirm dialog |
| An edit that changes the document (anything undoable) | a `Command` subclass in `src/core/document/history.hpp` and a named operation on `Drawing` that runs it through the history | cases in `tests/cases/history.inc`: after `apply`, `revert` and `apply` again the page must be identical; see rule 17 |
| A file command | `src/ui/file_commands.hpp` | the button, the shortcut and the dialog call it |
| A shortcut | `src/ui/window_bindings.hpp` | ignore it while a popup or dialog with text fields is open if it is a plain letter |
| Settings / file I/O | `src/io/` | depends on `core/` only; see rule 16 for the file format |
| Background work | `src/workers/` | depends on `core/` only |

Free functions defined in a header must be `inline`.

## Tests

Tests cover `core/`, `io/` and `state/`, because none of them include liteui. Any `.cpp` under `src/core/`, `src/io/` or `src/state/` is compiled into both the app and the test executable, so it must not include `liteui.hpp`. The `src/ui/` headers have no unit tests: they are checked by compiling against `liteui.hpp` and by hand with `docs/manual-tests.md`, which is why logic that can be decided without a window (the picker maths, the status text, the dirty tracking, the tool geometry) lives in `core/` or `state/` and not in a panel.
