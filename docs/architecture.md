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
│   ├── color/        Rgba8 (core's own color), Hsv and hex text, ColorPicker, RecentColors, ColorState, HSL, palettes, ColorEditor
│   ├── geometry/     Point, IRect (a box of whole pixels), path smoothing
│   ├── raster/       Bitmap (the pixels), blend (source-over in integers), Stamp and Stamper, lines (Bresenham, anti-aliased capsules, path adapter), shape_raster (rectangle and ellipse): pure pixel arithmetic that reports coverage to a sink
│   ├── document/     Artwork (the bitmap, its edits and undo, revision, changed region), Painter (one stroke onto a surface), PaintSurface, ChangedRegion, History and PixelDeltaCommand (undo/redo on pixels), page size presets, page_transform (rotate, flip, invert the whole picture)
│   ├── shapes/       the shape catalog: ShapeKind, outlines as data, flattening to whole-pixel corners
│   ├── brush/        Brush (color, width, opacity), palette, size presets, slider maths
│   ├── tools/        the Tool interface, FreehandTool (Pen, Eraser), Pencil, Fill, Picker, Magnifier, Hand, ShapeTool (Line, BoxShape), the tool registry
│   │                 (one table row per tool), ToolSet
│   ├── viewport/     Viewport (zoom, scroll, pan: viewport.hpp, viewport.cpp, viewport_drag.cpp)
│   │                 and the scrollbar geometry it uses (view_geometry.hpp/.cpp); the View tab's
│   │                 arithmetic: ruler_ticks.hpp, grid.hpp, navigator.hpp (the thumbnail)
│   ├── image/        RasterImage (a picture at the edge of a port) and the ImageCodec port
│   ├── clipboard/    the ClipboardPort
│   └── notice/       short-lived messages
├── io/               opening and saving pictures (image_file), reading old .litepaint files (litepaint_import), atomic writes, file names, number text (core only)
└── workers/          WorkerPool: background threads, jobs finish on the UI thread (standard library only)
tests/                Catch2 tests, one .inc file per domain in cases/
docs/                 this file, headers.md, testing.md, plan.md, decisions.md, manual-tests.md, file-format.md, known-issues.md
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
├ status bar ─────────────────────────────────────────────┤  28   title * size zoom | cursor | hint
└─────────────────────────────────────────────────────────┘
overlays, absolute, above everything:  menu backdrop (90) < menu dropdowns (100) < color popup (100, panel 101) < New dialog (150) < "Save changes?" (200)
```

## Where state lives

All state is in one `AppState`, which is made of parts that each own one kind of state (`DocumentSession`, `ToolState`, `UiState`, a `PendingAction`) plus the `Viewport`. Nothing else owns anything that outlives an event, except the canvas's interaction state (which pointer is in a gesture, whether Space is held) and the popups' own scratch state (the picker's HSV, the dialog's text fields).

| State | Where | Notes |
|---|---|---|
| The picture, its size, undo/redo | `Artwork` | the layers (`Layer`: a `Bitmap` of RGBA8 plus name, visibility, opacity; D20), which one is active, and a command history (`History`); `bitmap()` is the active layer; `revision()` changes on every edit, `layersRevision()` on every layer change |
| Where the picture changed | `Artwork::takeChanged()` (a `ChangedRegion`, in pixels) | one box that grows to hold every change since the last read, or "all"; drained by one reader, the canvas (rule 19) |
| The picture on the GPU | `PageTexture` (canvas panel) | tiled `CanvasTexture`s copied from the artwork's changed box, the layers put together (`flatRegion`); never the source of truth |
| Zoom, scroll, drag | `Viewport` | `revision()` changes on every view change |
| Next stroke's color, width, opacity | `ToolState::brush` (a `Brush`) | the color stays opaque; opacity is merged into the paint's alpha when a stroke starts. `ColorState::transparentBack` (a manual switch) says whether the eraser and friends leave Color 2 or a transparent pixel (D19) |
| Smooth edges | `ToolState::smoothEdges` | anti-alias the eraser and the shapes (D3); the pen always smooths; the Tool menu toggles it |
| Selected tool, tool objects | `ToolState`: `activeTool`, `previousTool`, `tools` | tools keep their own painter between events; `previousTool` is where Pick color goes back to |
| Recent colors | `ToolState::recentColors` | filled when a gesture starts with a tool that uses color |
| Document title, path | `DocumentSession`: `title`, `currentPath` | the path is empty until the first save or open, and after New |
| Unsaved changes | `DocumentSession`: `savedRevision`, `dirty()` | dirty = the artwork's revision moved on since the last save or open |
| A question waiting for an answer | `AppState::guard()` / `PendingAction` | New, Open, drops and closing wait here while "Save changes?" is up |
| Popups and dialogs | `UiState::overlays()` (an `Overlays` set) | which overlays are open, how often each was opened, and which is on top; the overlays read it live. The "Save changes?" question is in the set too, open exactly while an action waits |
| How pictures are written (JPEG quality, BMP type) and a Save As waiting for those answers | `UiState::saveSettings`, `UiState::pendingSave` | remembered for the session; Ctrl+S reuses them; `state/save_commands.hpp` drives the dialog |
| The recent files (10) | `UiState::recent` (`RecentFiles`) | kept in the settings file (next row); read at startup |
| The folder of the file opened or saved last | `UiState::lastFolder` | set by `AppState::noteRecent`; the start folder of the file dialogs |
| What is remembered between runs: the recent files, `lastFolder`, the custom colors (`ToolState::customColors`), `UiState::wheelZooms`, `ToolState::smoothEdges` | those fields | `settings.txt` in the config folder (`io/settings_file.hpp`); `SettingsStore` reads it once and writes it when its text changed, checked once a second and at exit |
| Which view aids show (rulers, gridlines, status bar, thumbnail) | `UiState::viewOptions` (`ViewOptions`) | a view setting, not part of the document; its `revision()` repaints the canvas (rule 8) |
| Pointer over the canvas | `UiState::setHover()` | canvas-local coordinates; no revision, never repaints |

## Rules

1. Dependencies point one way: `main → app → ui → state → core`. `io` and `workers` depend on `core` only and not on each other; `state` may use both (it is where a job such as "write this file" is put together from them); `ui` and `app` may use them too. `workers` never includes `liteui.hpp` either. `core/`, `workers/`, `io/` and `state/` never include `liteui.hpp`. A file in a layer includes only layers below it (and its own), and `tests/cases/layering.inc` fails the build's tests if one does not.
2. `core/` and `io/` never include `liteui.hpp`, so they stay testable without a window.
3. Organize by domain (`core/viewport/`, `core/document/`), not by type. No `utils/` folder.
4. One `AppState`, one `App`. Panels receive state by reference and never own global state.
5. Modules start header-only (`.hpp`, everything defined in-class or `inline`), and `src/` is the include root: `#include "ui/widgets/button.hpp"`. When a header passes 300 lines, split it by responsibility (state apart from stateless arithmetic or drawing, as `viewport.hpp` / `view_geometry.hpp` and `color_popup.hpp` / `ui/widgets/color_picker_paint.hpp` were) and, when it helps, move definitions into a `.cpp` beside it; any `.cpp` under `src/` is picked up by the CMake glob. **The limit is enforced:** `tests/cases/layering.inc` fails when a file under `src/` is longer than 300 lines. `core/viewport/view_geometry.cpp` is the first `.cpp` under `core/`, so `litepaint_core` is a real static library; `viewport.hpp` was split the same way in (state and accessors in the header, zoom and fit in `viewport.cpp`, scrollbars and panning in `viewport_drag.cpp`), and `canvas_panel.hpp` into three parts it wires together (`canvas_view_input`, `canvas_gesture`, `canvas_drop`). Keep every file well below the limit so a feature never has to start with a split: today the closest are `io/litepaint_file.hpp` and `ui/panels/color_popup.hpp` (281).
6. `#define LITEUI_IMPLEMENTATION` appears in exactly one `.cpp`, `liteui_impl.cpp`, and that file includes nothing of the app. Everything else (`main.cpp` and every header it pulls in) sees only liteui's declarations, so editing the app does not recompile the library's ~19,000 lines and editing the library does not recompile the app. Build options that change liteui's behavior (`LITEUI_CANVAS_GL`, `LITEUI_PROFILE`) are compile definitions of the `liteui` target, so every translation unit sees the same ones.
7. UI changes the app through named operations (`artwork.clear()`, `state.undo()`, `state.newDocument()`, `state.openFile()`; a tool through `beginEdit`/`Painter`/`commitEdit`), never by editing core data structures field by field, and never through globals.
8. Repaint is driven by revision counters (`Artwork::revision()`, `Viewport::revision()`): a canvas compares them with `!=` in the check it registers with the `DamagePoller` (rule 19), once per frame. Handlers never set a dirty flag. The one exception is the hover position, which has no revision on purpose: the status bar reads it live, so moving the mouse never repaints the canvas.
9. liteui copies a `View` when it is added to a parent, so widgets are functions returning a `View`, not classes. A class (and `= delete` copy) is only for objects whose lambdas capture `this`: `RootView`, the panels, the popup and the dialogs.
10. Any `static_assert` tying a core constant to liteui (e.g. `kScrollbarSize == kScrollbarThickness`) lives in `ui/`, not `core/`.
11. **Tools.** A tool is a class in `core/tools/` that turns pointer events into changes of the document. The canvas converts each event to document units, builds a `ToolContext` (artwork, brush, current `pxScale`, the smoothing flag) and calls the tool. A tool changes the document only inside an edit of the `Artwork` (rule 12), and keeps no liteui types. A whole gesture (`pointerDown`, moves, then `pointerUp` or `cancel`) goes to the tool that got the press, even if the selected tool changes in the middle. A tool that only moves the view (Hand) says so through `pansView()` and never receives events: view changes stay in the canvas, because they are not document changes. **A tool never changes anything that is not the document** (the colors, the zoom, the selected tool): it leaves a *request* in `ToolContext::requests` (`ToolRequests`: pick a color, one zoom step, back to the previous tool) and `AppState::applyToolRequests()` carries it out after the event, so that logic lives in `state/` and is tested without a window (Pick color and the Magnifier are such tools). Fill with color reads the picture and paints through a Painter like any other tool: a fill that would change nothing is no edit.
12. **The picture is a bitmap, and pixels change only inside an edit, through a Painter.** `Artwork` holds one straight-alpha RGBA8 `Bitmap`, opaque unless the user makes it transparent (D1, D5, D19). A tool starts an edit (`beginEdit()`), paints with a `Painter` (one stroke: one color, one opacity) and ends it (`commitEdit()`): one gesture, one undo step. The Painter is the only thing that writes pixels, because it is what (a) saves the old pixels of each 128 x 128 square before the first write there (`willWrite`, so the edit can be undone: D2), (b) makes a translucent stroke one coat of paint however much it overlaps itself (each pixel is the pixel as it was before the stroke, painted over with the largest coverage the stroke gave it), (c) can take its own paint off again (`restore`), which is how a shape is previewed: restore, redraw, and the picture on screen is exactly what a release will keep. A Painter belongs to one edit and does nothing once it is over (`alive()`), so a tool that outlives a Clear or a New cannot draw on the page. **Raster code (`core/raster/`) never knows about documents:** it reports `plot(x, y, coverage)` to a sink, in integers only so a picture is the same on every compiler (golden hashes in `tests/cases/golden.inc` hold this); rounding is `raster/blend.hpp`'s one rule, once. Hard-edged lines press a `Stamp` along Bresenham; smooth lines are `capsule`s in 1/16 pixel fixed point; D3 says which a tool uses. There is no second primitive: a new tool paints through a Painter or it is not a tool. Smoothing of the pointer's path happens when a stroke is drawn (`core/geometry/smoothing.hpp`), never in stored data (there is none).
13. **Anything that can throw work away goes through `AppState::guard()`.** New, Open, a file drop and closing the window call it; it asks "Save changes?" first when `dirty()`, and runs the action at once otherwise. The file commands (`ui/file_commands.hpp`) are shared by the buttons, the shortcuts and the dialog so they cannot drift apart.
14. **The viewport follows the artwork's size.** Whatever replaces the page (`newDocument`, `openFile`) calls `syncViewportToArtwork()`; the canvas never assumes a size. Undo and redo can change the size too, so the UI calls `state.undo()` / `state.redo()`, which re-sync the viewport, and never `artwork.undo()` directly.
15. **Overlays.** A popup or dialog is a full-window `Position::Absolute` view added last to the root, shown while it is open in `state.overlays()`, read through a live `Style::display`. It swallows presses and the wheel (so nothing underneath reacts) and, for a popup, closes on a press outside its panel. **liteui's `zIndex` is global, not per parent:** every absolute view in the tree is one layer in a single list sorted by `zIndex`, used for painting and for hit-testing alike, and the topmost layer with a handler under the pointer wins. Two consequences: an absolute view nested inside an overlay needs a *higher* `zIndex` than the overlay, or the overlay would sit on top of it and take its presses; and a dialog's panel is simpler as an ordinary child of its overlay (the confirm and New dialogs do this) than as a second absolute view (the color popup, whose panel is at 101 over its overlay at 100). Overlay `zIndex` values: 100/101, 150, 200. **Overlays can stack** (closing the window while the New dialog is open puts the "Save changes?" question over it), so `Overlays` is a set with a fixed priority, not a single value: the order of `enum class Overlay` (`state/overlays.hpp`) is the priority, and it must match the `zIndex` order. What Escape closes (`AppState::dismissTopOverlay()`: the overlay on top), and whether the tool and file shortcuts may run (`overlays().any()`, `overlays().dialogOpen()`), are decided there, in `state/`, never by a panel or by `window_bindings.hpp` looking at flags.
16. **Files.** The document is saved as a picture: PNG, or JPEG when the name ends in `.jpg`/`.jpeg` (D4). The bytes are made and read by the `ImageCodec` port (rule 20); `io/image_file.hpp` reads and writes the file around them, atomically (temporary file, then rename: `io/atomic_file.hpp`), so a failed save keeps the old file and a refused file leaves the open document untouched. The old `.litepaint` format is **read only** (`io/litepaint_import.hpp`): it is recognised by its first bytes, never by its name, its strokes are drawn onto a white page with the same code the pen uses, and nothing writes it, so `kNewestVersion` (3) never moves. Its reader stays strict and is held by `tests/cases/litepaint_robust.inc`; a new reader for an old version only adds a line to `detail::featuresOf`. **Numbers in files go through `io/text_numbers.hpp`** (`std::to_chars` / `std::from_chars`), never through `<<` and `>>`, which follow the stream's locale. A new saved format is a new `ImageFormat` for the codec and a branch in `formatForPath`, not a new writer in `io/`. BMP, GIF and TIFF are written this way: `core/image/bmp_*.hpp`, `gif_*.hpp`, `tiff_*.hpp` and `BuiltinFormatsCodec`, a wrapper in front of the platform codec that handles the formats LitePaint reads and writes itself. Every reader of a file format is all or nothing and proves its input is complete (or, for a compressed format, that it could hold what it claims) before it allocates.
17. **Every edit of the document is a command.** An edit is a `Command` (`core/document/history.hpp`: `apply()` and `revert()`, each returning the box of pixels it changed, and `bytes()`, the memory it holds), run through `Artwork`, and one user action is one undo step: a stroke, a shape, Clear. Pixel edits are one command, `PixelDeltaCommand`, made by `Artwork::commitEdit()` from the squares that really changed (D2): their before and after pixels, with a one-color square kept as that color alone. A command owns what it needs and `revert()` must leave the page exactly as it was. A new kind of edit adds a command and a named operation on `Artwork`; it never reaches around the history. A step is recorded only when it changed something (a click that draws nothing is no edit and leaves the redo steps and the revision alone). `History` keeps at most `History::kMaxSteps` (50) undo steps **and** a byte budget (256 MiB), dropping the oldest first and never the newest. Replacing the whole document (New, Open: `reset`, `setBitmap`) starts a fresh history: the loaded picture is the starting point, not a series of steps. `Artwork` owns its commands, so it moves but cannot be copied.

18. **Background work.** A worker thread never touches the document, the view, the notice or any `AppState` part. It is handed a copy (`Artwork::snapshot()`, a path) and returns a value; everything that uses the result runs as a *completion* on the UI thread, when the App's wake handler calls `state.background.pump()`. A completion first checks that the document is still the one the job was started for (`DocumentSession::generation()`, `Artwork::revision()`): a save marks the *snapshot's* revision as saved (`markSavedAt`), so edits made meanwhile stay unsaved, and an open whose document changed meanwhile is discarded (`JobResult::Discarded`), never written over the user's work. One file job runs at a time (`BackgroundState`). The "Save changes?" flow continues only from the completion of a save that succeeded. `App` declares its `WorkerPool` **last**, so it is joined first: liteui requires every thread that can call `wake()` to be gone before the window is destroyed. With no pool installed (the unit tests) a job runs to the end inside the call, which is how the async operations are checked against the plain ones.

19. **Repaint is damage, and the damage is reported in one place.** A canvas does not give liteui a dirty source to poll; it gets a `CanvasDamage` from the `DamagePoller` (`ui/damage_poller.hpp`) and assigns it to `View::canvasDamage`. `watch(fn)` is for a canvas that only knows *whether* it is stale (slider, brush preview, color button, the popups): `fn` returns true and the poller invalidates the whole canvas. `track(fn)` is for one that knows *where*: `fn` gets the damage and invalidates all of it or a rectangle. `App` owns one poller (declared before `rootView_` and `ui_`) and runs `poll()` from `ui_.setPollHandler`, once per frame, before liteui reads any source. The main canvas is **retained** (`canvasRetained`): it keeps its pixels, and a repaint redraws only the damaged rectangle, so `paintCanvas` skips strokes that cannot reach that rectangle (`strokeOutside`). What the canvas reports is decided by `CanvasDamageTracker` (`ui/panels/canvas_damage.hpp`): a stroke drawn or extended reports its box only (`Drawing::takeChanged()`, a `ChangedRegion`), a moving shape preview reports the box it left plus the box it fills, and everything else (zoom, pan, resize, undo, redo, clear, a new page, the drop highlight) reports the whole canvas. **The rule is: a repaint may be too big, never too small.** So (a) any new `Drawing` operation must either mark its box (`markStroke`) or call `changed_.addAll()`, and a drawing change that reports nothing is treated as "everything"; (b) a box is in document units and is put on the canvas only through `pageGeometry()` (`ui/panels/page_geometry.hpp`), the same function the painter uses, so the two cannot disagree by a pixel; (c) `takeChanged()` has one reader. Pure region arithmetic (`Bounds`, `pointsBounds`, `ChangedRegion`) lives in `core/document/changed_region.hpp` so it is unit-tested; the tracker and the poller are UI and are checked by hand.

20. **Platform services are ports.** `core/`, `io/` and `state/` cannot include liteui, but liteui owns the PNG/JPEG codecs and the system clipboard. What the program needs from them is an interface in `core/` (`ImageCodec` in `core/image/`, `ClipboardPort` in `core/clipboard/`), exchanging plain data (`RasterImage`) and bytes, never a liteui type. `AppState::ports` (`state/ports.hpp`) holds one of each, starting as a null object that refuses everything, so a caller never checks for a missing port. `App` installs the liteui implementations from `ui/platform/` at start-up (declared before the state that points at them), exactly as it installs the `WorkerPool`; a test installs a fake. A new platform service (a file dialog result, a font list) is a new port the same way: interface and null object in `core/<domain>/`, a field in `Ports`, the real implementation in `ui/platform/`, a fake in `tests/cases/ports.inc`. No layering rule changes for this: the interface is in `core/`, the implementation is in `ui/`, which may include both.

## Adding things

| To add | Where | Also |
|--------|-------|------|
| Feature logic | `src/core/<domain>/` | test cases in `tests/cases/<domain>.inc` and one `#include` in `tests/litepainttests.cpp` |
| A panel | `src/ui/panels/<name>.hpp`, as a member of `RootView` | a field in the `state/` part that fits (`UiState` for what only matters on screen) if it needs state |
| A reusable widget | `src/ui/widgets/<name>.hpp`, a function returning `View` | follow `makeButton`. A widget that repaints when something changes takes a `DamagePoller&` and sets `v.canvasDamage = damage.watch(...)` (rule 19); `RootView` passes the poller down |
| A tool (eraser, line, ...) | a `Tool` subclass in `src/core/tools/`, a value in `enum class ToolId` (before `Count`), and **one row** in `kToolInfos` (`src/core/tools/tool_registry.hpp`: id, name, letter, factory), in enum order | **one row** in `kToolIcons` (`ui/panels/tool_strip.hpp`) and its icon in `ui/widgets/tool_icons.hpp`. Nothing else: the tool strip, the tooltip, the letter shortcut and the `ToolSet` all come from the tables, and the compiler rejects a missing or misordered row, a missing icon or a reused letter. A pen-like tool derives from `FreehandTool` and says its color and how a point joins the last; a shape tool derives from `ShapeTool` and writes `paintShape` (and `paintInside` if it fills). A new **box shape** is not a tool: add it to `ShapeKind`, name it, and give it an outline in `core/shapes/`. A new tool needs a case in `tests/cases/tools.inc` or `shapes.inc` and, if its pixels should never change, a scene in `golden.inc` |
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

Tests cover `core/`, `io/` and `state/`, because none of them include liteui. Any `.cpp` under `src/core/`, `src/io/` or `src/state/` is compiled into both the app and the test executable, so it must not include `liteui.hpp`. The `src/ui/` headers have no unit tests: they are checked by compiling against `liteui.hpp` and by hand with `docs/manual-tests.md`, which is why logic that can be decided without a window (the picker maths, the status text, the dirty tracking, the tool geometry, every pixel a tool draws) lives in `core/` or `state/` and not in a panel (the changed-region arithmetic behind the retained canvas is one such case: `core/document/changed_region.hpp`).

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
