# Header reference

One entry for every code file in Paint. Each says what the file is for, the ideas worth knowing before you edit it, and what it depends on. For the bigger picture of how they fit together, read [architecture.md](architecture.md) first. Tests are documented separately in [testing.md](testing.md). The file format has its own page, [file-format.md](file-format.md), and known gaps are listed in [known-issues.md](known-issues.md).

"No UI" means the header does not include `liteui.hpp` and can be tested alone. Everything under `src/core/`, `src/io/` and `src/state/` is no-UI. Everything under `src/ui/`, plus `app/app.hpp` and `main.cpp`, needs liteui.

**How an entry is laid out.** Each entry gives: what the file is for; what it **depends on** and which **test** covers it; its **constants** (name, type, value, meaning); its **types** (fields with type, default and range); and every **function** with its signature, inputs (type and valid range), return value, and details (rounding, clamping, what happens on bad input). The `**Test:**` line names the file under `tests/cases/` that covers the header, or says "none" (the `src/ui/` headers are checked by compiling against `liteui.hpp` and by running the app; `docs/manual-tests.md` lists what to check by hand).

**Conventions used throughout.**
- **Three coordinate spaces.** *Document units* are pixels of the picture: pixel `(i, j)` spans `i` to `i + 1`. The picture is `Artwork::width()` x `Artwork::height()` pixels, from 1 x 1 to 8192 x 8192 (a new one defaults to `kPageW` x `kPageH` = 816 x 1056, US Letter at 96 dpi), and a saved file is independent of zoom and display scale. *Logical units* are what liteui lays out and what pointer events report (canvas-local: (0, 0) is the canvas's top-left corner). *Device pixels* are physical screen pixels. `dpr` is device pixels per logical unit (1 on a 96-dpi display, 2 at 200%).
- **Zoom is in device pixels.** `zoom` 1.0 means one document unit per physical pixel on any display, and the toolbar's "100%" is `zoom` 1.0. One document unit is `pxScale() = zoom / dpr` logical units wide.
- **Revision counters.** `Artwork::revision()` and `Viewport::revision()` are `unsigned` counters that increase on every change. Once per frame the canvas's check (`CanvasDamageTracker::report`, run by the `DamagePoller`) compares each with the value it saw last frame and reports what to repaint (see `ui/damage_poller.hpp`). Compare with `!=`, never `<`: they wrap around at 2^32. There is no dirty flag for model changes. Revisions say *that* something changed; *where* the picture changed comes from `Artwork::takeChanged()`. The pointer's hover position (status bar) deliberately has no revision, so moving the mouse repaints nothing.
- **One interaction at a time.** The canvas handles one of: a tool gesture (a stroke or a dragged shape), panning, or dragging a scrollbar thumb. A press while another is active is ignored.
- **Tools.** A tool turns pointer events (in document units) into changes of the picture, inside an edit of the `Artwork` and through a `Painter`. A gesture is `pointerDown`, any number of `pointerMove`, then one `pointerUp` or `cancel`, and all of it goes to the tool that received the press, even if the selected tool changes in between.
- **Unsaved changes.** `AppState::dirty()` is true when the artwork's revision moved on since the last save or open. Anything that would throw work away (New, Open, a file drop, closing the window) goes through `AppState::guard()`, which asks "Save changes?" first when `dirty()`.
- **Colors** are `Rgba8`: 8 bits per channel, straight (not premultiplied) alpha, alpha last. `core/` has no liteui `Color`; `ui/color_convert.hpp` converts. The brush's `color` is always opaque: the opacity setting is separate and is combined into the paint's alpha when a stroke starts (`Brush::strokeColor()`).
- **Live values.** liteui accepts a function wherever a style value or a text label is expected, and calls it every frame. Widgets use this to show state (selection outline, notice text, zoom percentage) without ever being rebuilt.
- **Widgets are functions, panels are classes.** liteui copies a `View` when it is added to a parent, so a widget is a function returning a `View`. A class is used only where lambdas capture `this` (`RootView`, the panels), and those delete copy and move.
- **Overlays.** A popup or dialog is a full-window `Position::Absolute` view whose `display` is read live from `state.overlays()`. **liteui's `zIndex` is global, not per parent:** every absolute view in the tree is one layer in a single list sorted by `zIndex`, for painting and hit-testing alike, and the topmost layer that has a handler under the pointer takes the press. So an absolute view nested inside an overlay needs a *higher* `zIndex` than that overlay (see `color_popup.hpp`). The current layers: color popup 100 (its panel 101), New dialog 150, "Save changes?" dialog 200.
- **Ownership.** `AppState` owns all state. Views and panels hold references to it (or to its parts), so `AppState` must outlive every `View` built from it and must not move. `App` declares `state_` first for that reason.
- **Sanitizing.** The model classes do not sanitize NaN/infinity: callers pass values that came from pointer events or constants. Where an input is clamped (zoom, colors read from a file, scroll offsets, page size, brush width and opacity) the entry says so.

## Contents

- [Where things live](#where-things-live)
- [Entry point and wiring](#entry-point-and-wiring)
- [State](#state)
- [Core: basic types](#core-basic-types)
- [Core: color](#core-color)
- [Core: raster](#core-raster)
- [Core: document](#core-document)
- [Core: viewport](#core-viewport)
- [Core: brush and notice](#core-brush-and-notice)
- [Core: ports (image codec and clipboard)](#core-ports-image-codec-and-clipboard)
- [Core: tools](#core-tools)
- [IO](#io)
- [UI: conversion and widgets](#ui-conversion-and-widgets)
- [UI: panels](#ui-panels)
- [UI: root, commands and window bindings](#ui-root-commands-and-window-bindings)
- [Build](#build)

---

## Where things live

Every header sits under `src/`, which is the include root, so a header is always included by its path from `src/` (for example `#include "core/viewport/viewport.hpp"`). The entries below use the path from `src/`. Header names are unique.

| Folder | Files |
|---|---|
| `src/` | `main.cpp`, `liteui_impl.cpp` |
| `app/` | `app.hpp` |
| `state/` | `app_state.hpp`, `image_commands.hpp`, `document_session.hpp`, `tool_state.hpp`, `ui_state.hpp`, `overlays.hpp`, `popup_state.hpp`, `pending_action.hpp`, `status_text.hpp`, `background_state.hpp`, `file_jobs.hpp`, `save_commands.hpp`, `recent_files.hpp`, `settings_store.hpp`, `autosave.hpp`, `recovery_state.hpp`, `recovery_commands.hpp`, `ports.hpp` |
| `workers/` | `worker_pool.hpp` |
| `core/color/` | `rgba.hpp`, `hsv.hpp`, `color_picker.hpp`, `recent_colors.hpp`, `color_state.hpp`, `hsl.hpp`, `palette.hpp`, `color_editor.hpp` |
| `core/geometry/` | `point.hpp`, `smoothing.hpp` |
| `core/document/` | `history.hpp`, `changed_region.hpp`, `artwork.hpp`, `page_size.hpp`, `page_transform.hpp` (see the section list below for the rest) |
| `core/viewport/` | `view_geometry.hpp`, `view_geometry.cpp`, `viewport.hpp`, `viewport.cpp`, `viewport_drag.cpp`, `wheel_mapping.hpp`, `zoom_slider.hpp`, `ruler_ticks.hpp`, `grid.hpp`, `navigator.hpp` |
| `core/image/` | `raster_image.hpp`, `image_codec.hpp`, `image_color.hpp`, `bmp_format.hpp`, `bmp_decode.hpp`, `bmp_encode.hpp`, `gif_lzw.hpp`, `gif_quantize.hpp`, `gif_encode.hpp`, `gif_decode.hpp`, `tiff_format.hpp`, `tiff_encode.hpp`, `tiff_decode.hpp`, `builtin_formats_codec.hpp`, `save_settings.hpp` |
| `core/clipboard/` | `clipboard_port.hpp` |
| `core/brush/` | `brush.hpp` |
| `core/notice/` | `notice.hpp` |
| `core/shapes/` | `shape_kind.hpp`, `shape_paths.hpp`, `shape_catalog.hpp` |
| `core/tools/` | `pointer.hpp`, `overlay.hpp`, `tool.hpp`, `freehand_tool.hpp`, `pen_tool.hpp`, `eraser_tool.hpp`, `hand_tool.hpp`, `shape_geometry.hpp`, `shape_tool.hpp`, `line_tool.hpp`, `box_shape_tool.hpp`, `box_shape_paint.hpp`, `box_handles.hpp`, `shape_style.hpp`, `staged_edit.hpp`, `curve_tool.hpp`, `polygon_tool.hpp`, `tool_registry.hpp`, `tool_set.hpp` |
| `core/info/` | `app_info.hpp` |
| `io/` | `command_line.hpp`, `file_name.hpp`, `text_numbers.hpp`, `atomic_file.hpp`, `image_file.hpp`, `file_types.hpp`, `recent_files_file.hpp`, `config_folder.hpp`, `settings_file.hpp`, `litepaint_import.hpp` |
| `ui/` | `color_convert.hpp`, `damage_poller.hpp`, `root_view.hpp`, `window_bindings.hpp`, `file_commands.hpp`, `save_flow.hpp`, `app_menus.hpp` |
| `ui/platform/` | `liteui_image_codec.hpp`, `liteui_clipboard.hpp` |
| `ui/widgets/` | `bar.hpp`, `button.hpp`, `swatch.hpp`, `custom_swatch.hpp`, `icon_button.hpp`, `tool_icons.hpp`, `tool_icon_table.hpp`, `slider.hpp`, `color_picker_paint.hpp`, `color_grid.hpp`, `spectrum_views.hpp`, `number_field.hpp`, `brush_preview.hpp`, `tab_bar.hpp`, `group_box.hpp`, `toggle_button.hpp`, `labeled_icon_button.hpp`, `dropdown_button.hpp`, `gallery_grid.hpp`, `popup_panel.hpp`, `size_row.hpp`, `context_menu_panel.hpp`, `topbar.hpp`, `menu_model.hpp`, `menubar.hpp` |
| `ui/panels/` | `ribbon.hpp`, `ribbon_image.hpp`, `ribbon_tools.hpp`, `ribbon_colors.hpp`, `ribbon_view.hpp`, `rulers.hpp`, `canvas_view_aids.hpp`, `info_bar.hpp`, `popup_layer.hpp`, `edit_colors_dialog.hpp`, `page_geometry.hpp`, `canvas_damage.hpp`, `canvas_paint.hpp`, `canvas_gesture.hpp`, `canvas_view_input.hpp`, `canvas_drop.hpp`, `canvas_panel.hpp`, `confirm_dialog.hpp`, `new_document_dialog.hpp`, `page_texture.hpp`, `checkerboard.hpp` |
| `tests/` | `litepainttests.cpp` with `cases/*.inc` (see [testing.md](testing.md)) |
| `docs/` | `architecture.md`, `headers.md`, `testing.md`, `plan.md`, `decisions.md`, `manual-tests.md`, `file-format.md`, `known-issues.md` |
| project root | `CMakeLists.txt`, `CMakePresets.json` |

The layers, lowest first: `core`, then `io`, then `state`, then `ui`, then `app`, then `main.cpp` and `liteui_impl.cpp`. A header may include headers from layers at or below its own, never from layers above, so every "Depends on" line below points down this list. `io` depends on `core` only; `state` on `core` and `io`. `app/app.hpp` includes `ui/root_view.hpp` and `ui/window_bindings.hpp`, and `ui/` includes `state/app_state.hpp` (the state, which has no UI in it). `core/`, `io/` and `state/` never include `liteui.hpp`. `tests/cases/layering.inc` checks all of this on the source files.

---

## Entry point and wiring

### `main.cpp`
The entry point. It includes `app/app.hpp` and runs the app. It does **not** define `LITEUI_IMPLEMENTATION` (that is `liteui_impl.cpp`), so it sees only liteui's declarations.

**Depends on:** `app/app.hpp`, `core/info/app_info.hpp`, `io/command_line.hpp`; std: `<cstdio>`, `<exception>`, `<string>`, `<vector>`. Needs UI. **Test:** none (it is `main`); the parts it uses are tested in `cases/command_line.inc`.

**Functions**

**`int main(int argc, char** argv)`**: reads the command line first (`cmdline::arguments`, then `cmdline::parse`, `io/command_line.hpp`). A mistake in the options prints `litepaint: Unknown option: ...` and `Try 'litepaint --help'.` on stderr and returns 2; `--help` and `--version` print on stdout and return 0; none of the three creates a window (on Windows each calls `cmdline::attachConsole()` first, so the text appears in the console it was started from). Otherwise the file names are made absolute against the current folder (`cmdline::makeAbsolute`) and handed to `App`. Then it constructs an `App` on the stack and returns `app.run()`. An exception from starting up (no display, no GPU context) ends with `litepaint: <message>` on stderr and exit code 1, not with `std::terminate` and a core dump. (On Windows' GUI subsystem stderr is not shown; the exit code is.)

### `liteui_impl.cpp`
The one translation unit that compiles liteui's implementation: the platform backend (Win32, or Wayland + Cairo + Pango + EGL) and its roughly 19,000 lines. liteui is a single-header library and requires exactly one such file per program.

It contains two lines, `#define LITEUI_IMPLEMENTATION` and `#include "liteui.hpp"`, and **includes nothing of the app on purpose**: editing the app does not recompile the library, and editing the library does not recompile the app. Every translation unit must see the same liteui compile definitions (`LITEUI_CANVAS_GL`, `LITEUI_PROFILE`); they are set on the `liteui` CMake target, so they are.

**Depends on:** `liteui.hpp`. Needs UI. **Test:** none. With stricter warnings on, liteui's headers are system headers, so nothing is reported for this file.

### `app/app.hpp`
Wires the application together: state, the view tree, the window, and the window-level bindings. `App(std::vector<std::string> openPaths = {})`: the pictures named on the command line. They are opened last in the constructor (after the worker pool and the wake handler exist) through `openDroppedAsync`, so the first that loads becomes the document, exactly as for a drop; the document is empty then, so nothing is asked, and a failure is only a notice. The constructor also calls `ui_.setAppId("litepaint")` (Wayland: how the desktop finds the window's icon and `.desktop` file). It also owns the `SettingsStore`: it loads the settings file into the state in the constructor, checks about once a second (a liteui interval) whether anything to remember changed, and checks once more when the window has closed.

**Depends on:** `liteui.hpp`, `io/config_folder.hpp`, `io/process_id.hpp`, `io/recent_files_file.hpp`, `io/recovery_folder.hpp`, `io/settings_file.hpp`, `state/app_state.hpp`, `state/autosave.hpp`, `state/recovery_commands.hpp`, `state/settings_store.hpp`, `ui/damage_poller.hpp`, `ui/platform/liteui_clipboard.hpp`, `ui/platform/liteui_image_codec.hpp`, `ui/root_view.hpp`, `ui/window_bindings.hpp`, `workers/worker_pool.hpp`. Needs UI. **Test:** none.

**Types**

`class App`: members, in this order (the order is the construction order, and it matters; destruction runs in reverse, so the window goes first and the state last):

| Member | Type | Meaning |
|---|---|---|
| `imageCodec_`, `clipboard_` | `LiteuiImageCodec`, `LiteuiClipboard` | built first: the state's ports point at them, so they are destroyed after it |
| `state_` | `AppState` | built next, because the UI refers to it |
| `damage_` | `DamagePoller` | built second: `rootView_` and `ui_` both use it, and it is destroyed after them |
| `rootView_` | `RootView` | built third, from `state_` and `damage_` |
| `ui_` | `LiteUI` | the window, built last; title "Paint", 1000 x 700 |

**Functions**

**`App()`**: builds `rootView_` from `state_` and `damage_`, creates the window, installs the poll handler `ui_.setPollHandler([this] { damage_.poll(); })` (the once-per-frame check that turns "my picture is stale" into damage; liteui runs it before it reads any damage source), hands the window the root view with `ui_.setRoot(rootView_.view())` (liteui copies the `View`, and the copy's lambdas keep pointing at `state_`, `damage_` and the panels), then calls `installWindowBindings(ui_, state_, rootView_.menus(), rootView_.menuState())`. An `App` must stay where it was constructed, because those lambdas hold references into it. It has no explicit copy or move declarations: they are unavailable because `RootView` deletes its copy operations and declares no move.

**`int run()`**: blocks in the platform event loop (`ui_.run()`) until the window closes, then returns 0.

---

Ports: the constructor installs `imageCodec_` and `clipboard_` into `state_.ports` (`useImageCodec`, `useClipboard`), the same way the pool is installed below.

Background jobs: `App` owns a `workers::WorkerPool` with one thread, declared LAST so it is joined first (liteui needs every thread that can call `wake()` gone before the window is destroyed). It installs the pool in `state_.background`, sets the pool's notify callback to `ui_.wake()`, and sets the window's wake handler to `state_.background.pump()` followed by `requestRepaint()` when anything ran.

## State

`AppState` and the parts it is made of. All of it is no-UI (never includes `liteui.hpp`) and is covered by the unit tests. The parts do not know `AppState`; `AppState` puts them side by side and adds the few operations that need more than one of them.

### `state/app_state.hpp`
The single source of truth: the four parts below, the view of the page, and the operations that tie them together (open a file AND re-fit the view AND tell the user). `noteRecent(path)` lists a file after a successful open or save AND remembers its folder as `lastFolder` (a bare name leaves it as it was). UI code gets this by reference and changes it through these operations and through the model classes' own operations.

**Depends on:** `io/file_name.hpp`, `state/document_session.hpp`, `state/overlays.hpp`, `state/pending_action.hpp`, `state/ports.hpp`, `state/tool_state.hpp`, `state/ui_state.hpp`, `core/viewport/viewport.hpp`; std: `<functional>`, `<optional>`, `<string>`, `<utility>`, `<vector>`. No UI. **Test:** `cases/app_state.inc` (files, unsaved changes, status bar, remembered path), `cases/overlays.inc` (the "Save changes?" overlay, Esc), `cases/page.inc` (New and page size), `cases/history.inc` (undo and redo), `cases/tools.inc` and `cases/hsv.inc` (tool selection, popups), `cases/state.inc` (how the parts fit).

**Types**

`struct AppState : DocumentSession, ToolState, UiState`: all members have defaults, so `AppState state;` is ready to use. It derives from the three parts so that `state.artwork`, `state.brush`, `state.notice` and the rest are reached directly, with no extra name in between. Views and panels keep references to it and to its members, so it must outlive them and must not move.

| Member | Type | Meaning |
|---|---|---|
| (from `DocumentSession`) | | `artwork`, `title`, `currentPath`, `savedRevision`, `dirty()`, `markSaved()` |
| (from `ToolState`) | | `brush`, `activeTool`, `tools`, `recentColors`, `smoothEdges`, `currentTool()` |
| (from `UiState`) | | `notice`, `overlays()` with `openOverlay` / `closeOverlay`, the hover position |
| `viewport` | `Viewport` | `Viewport{kPageW, kPageH}`: zoom, scroll and scrollbar state; kept in step with the drawing's page size by `syncViewportToDrawing()` |
| `background` | `BackgroundState` | the file job running on a worker, if any (rule 18) |
| `ports` | `Ports` | the image codec and the clipboard as interfaces, null until `App` installs the liteui ones (`state/ports.hpp`) |

Private member: `pending_` (a `PendingAction`, the action waiting for the "Save changes?" answer).

**Functions: view**

**`Point hoverDoc() const`**: `viewport.toDoc` of the stored hover position. Meaningful only when `hoverValid()`.

**`void syncViewportToArtwork()`**: `viewport.setDocSize(artwork.width(), artwork.height())`. Call it after anything that can change the picture's size.

**`bool undo()` / `bool redo()`**: `artwork.undo()` / `artwork.redo()`, and when one did something, `syncViewportToArtwork()`, because an undo or redo can be a size change. Return whether anything happened. The buttons and the Ctrl+Z / Ctrl+Y shortcuts call these, never `artwork` directly (architecture rule 14).

**Functions: unsaved changes**

**`void guard(std::function<void()> action)`**: `PendingAction::request(dirty(), action)`: runs `action` at once when the document is clean. Otherwise it is held and `Overlay::ConfirmSave` opens (the "Save changes?" dialog shows, and `askingToSave()` is true). A newer guarded action **replaces** one that is still waiting, so closing the window is never swallowed by an earlier question.

**`bool askingToSave() const`**: a guarded action is waiting.

**`void proceed()`**: runs the held action (if any) and clears it; `ConfirmSave` closes unless that action asked a new question. Called for "Don't save", and for "Save" once the save worked. Does nothing when nothing is held.

**`void cancelPending()`**: drops the held action without running it and closes `ConfirmSave`.

**`bool dismissTopOverlay()`**: closes the overlay that is on top (`overlays().top()`): the "Save changes?" question counts as Cancel (`cancelPending()`), a dialog or popup just closes. Returns false when no overlay was open. This is what Esc does.

Private: `syncConfirmOverlay()` makes `ConfirmSave` open exactly when an action waits. `guard`, `proceed` and `cancelPending` call it, and nothing else can change that overlay.

**Functions: documents and files** (each is a `DocumentSession` operation plus the view and a message)

**`bool newDocument(int width, int height, bool transparent = false)`**: `resetDocument(width, height, fill)` (a white picture, or a fully transparent one when `transparent`; it never touches `colors.transparentBack`, which only the user changes: D19; sizes clamped to 1..8192, no undo history), re-fits the view, and sets the notice `New W x H document`. False, with the notice `Not enough memory for a picture that size` and nothing changed, when the allocation fails. It does not ask anything: callers go through `guard()` first.

**`bool openFile(const std::string& path)`**
- Input: a file path (any string; need not exist).
- Returns: true if the picture was read.
- Details: reads a PNG or JPEG through `ports.imageCodec()`, or an old `.litepaint` file (`imagefile::open`). On success the artwork is replaced (size included), the view is re-fitted, the document is marked saved, `currentPath` becomes `path`, `title` the file's base name, and the notice says `Opened <n>`. On failure (missing file, not a picture, too big, damaged) the artwork, `title`, `currentPath` and the dirty state are untouched and the notice says `Could not open <n>: <reason>` (for example `The file cannot be read`, `The picture is larger than 8192 x 8192 pixels`, `Not a valid LitePaint file`).

**`bool saveFile(const std::string& path)`**
- Input: a destination path.
- Returns: true if the file was written.
- Details: PNG, or JPEG when the name ends in `.jpg` / `.jpeg` (`imagefile::save`, atomic). On success the document is marked saved, `currentPath` becomes `path`, `title` the base name, and the notice says `Saved <n>`; on failure the notice says `Could not save <n>: <reason>` and `title`, `currentPath` and the dirty state are unchanged.

**`static std::string couldNot(verb, path, reason)`**: `Could not <verb> <base name>` and, when there is a reason, `: <reason>`.

**`bool saveToCurrent()`**: `saveFile(currentPath)`, or false with nothing written when `currentPath` is empty (the caller then asks where; see `ui/file_commands.hpp`). A new document therefore never overwrites an earlier file by accident.

The guarded drop is no longer a member: it is `openDroppedGuarded(state, paths)` in `state/file_jobs.hpp`, which opens in the background. `state.background` is the `BackgroundState` (see its entry). The members above stay as the synchronous versions (the answer at once; what the async ones are tested against).

**`void openDropped(const std::vector<std::string>& paths)`**
- Input: the paths from a file drop. An **empty** list means text (not files) was dropped.
- Details: empty list: notice `Drop a picture file, not text`. Otherwise it tries the paths in order with `openFile` and stops at the first that loads (that file's `Opened <n>` notice stays; earlier failures' notices are overwritten). If none loads and there was more than one path, the notice becomes `None of the N dropped files could be opened`; with exactly one path, that file's own `Could not open <n>: <reason>` notice stays.

### `state/document_session.hpp`
The document being edited and where it lives on disk: the picture, its name and path, and whether it has unsaved changes. It knows nothing about the view or about messages to the user. `saveTo(path, codec, error, settings = {})` writes with the JPEG quality and BMP type of `settings` (AppState passes `saveSettings`). **`hasSavePath()`** is whether `currentPath` is a file we write (`imagefile::canSaveTo`): Ctrl+S saves over it only then. An old `.litepaint` file, or a picture opened from a name like `photo.dat`, has a path but not a savable one, so Save goes to Save As instead of writing a picture into a file of another kind.

**Depends on:** `core/document/artwork.hpp`, `core/image/image_codec.hpp`, `core/image/save_settings.hpp`, `io/file_name.hpp`, `io/image_file.hpp`; std: `<new>`, `<string>`. No UI. **Test:** `cases/state.inc`, `cases/app_state.inc`.

**Types**

`struct DocumentSession`

| Field | Type | Default | Meaning |
|---|---|---|---|
| `artwork` | `Artwork` | blank, 816 x 1056 | the picture, its size and the undo/redo history |
| `title` | `std::string` | `"Untitled"` | file name of the current picture (no folder) |
| `currentPath` | `std::string` | empty | where Save writes without asking; empty until the first save or open, and after New |
| `savedRevision` | `unsigned` | 0 | the artwork's revision at the last save or open |

**Functions**

**`bool dirty() const`**: `artwork.revision() != savedRevision`. An undo past the save point is a change. Redoing back to the saved picture still counts as dirty, because revisions only grow; it asks once too often, never once too rarely. Clear and every other change to the picture count too.

**`void markSaved()`**: `savedRevision = artwork.revision()`. `resetDocument`, `loadFrom` and `saveTo` call it on success.

**`bool resetDocument(int width, int height, Rgba8 fill = kPageColor)`**: `artwork.reset(width, height, fill)`, `title` to `"Untitled"`, `currentPath` cleared, `markSaved()`. False (nothing changed) on `std::bad_alloc`.

**`bool loadFrom(const std::string& path, const ImageCodec& codec, std::string& error)`**: `imagefile::open` then `adoptLoaded`; all or nothing: on failure `error` says why and nothing changes.

**`bool saveTo(const std::string& path, const ImageCodec& codec, std::string& error)`**: `imagefile::save` (atomic); on success `markSaved()`, `currentPath` is `path`, `title` is its base name. On failure `error` says why and nothing changes.

Added for background jobs: `markSavedAt(revision)` (a save that ran in the background marks the snapshot's revision as saved, so later edits stay unsaved), `generation()` (counts how often the whole document was replaced by `resetDocument` or `adoptLoaded`; a job compares it when it ends) and `adoptLoaded(Bitmap&&, path)` (makes a picture read elsewhere the document: clean, path and title set). `loadFrom` now goes through `litepaint::loadFile` and `adoptLoaded`, with the same result as before.

### `state/tool_state.hpp`
What the user draws with.

**Depends on:** `core/brush/brush.hpp`, `core/color/recent_colors.hpp`, `core/tools/tool_set.hpp`. No UI. **Test:** `cases/state.inc`, `cases/tools.inc`.

**Types**

`struct ToolState`

| Field | Type | Default | Meaning |
|---|---|---|---|
| `brush` | `Brush` | default brush | width and opacity of the next stroke (the colors are `colors`) |
| `colors` | `ColorState` | near black, white | Color 1 (left button) and Color 2 (right button) |
| `activeTool` | `ToolId` | `ToolId::Pen` | the selected tool |
| `tools` | `ToolSet` | one of each tool | the tool objects (they keep state between events) |
| `recentColors` | `RecentColors` | empty | the colors drawn with, newest first |
| `smoothEdges` | `bool` | `false` | anti-alias the eraser and the shapes; the pen always smooths. Passed to every tool in `ToolContext`; **Tool, Smooth Edges** toggles it |

**Functions**

**`void applyToolRequests()`**: carries out what the tool of the last event asked for (`ToolRequests`): a picked color is written to Color 1 or 2 and that slot becomes the active one; a zoom request becomes one `nextMagnifierZoom` step about the point (`Viewport::toLocal` then `zoomAbout`); `backToPreviousTool` selects `previousTool`. The canvas calls it after every event it hands to a tool; it does nothing when nothing was asked. `selectTool` records the tool it leaves in `ToolState::previousTool`. `toolContext()` points the context's `requests` at the state's own `ToolRequests`.

**`Tool& currentTool()`**: `tools.get(activeTool)`. Select a tool through `AppState::selectTool`, not by assigning `activeTool`: it runs the lifecycle hooks.

### `state/ui_state.hpp`
State that only matters to what is on screen. None of it is part of the document. It also holds what the file commands remember: **`saveSettings`** (the JPEG quality and BMP type of the last Save As, reused by every save, so Ctrl+S never asks), **`pendingSave`** (a Save As whose name was picked and that waits for the Save options: path, kind, the draft settings, and `onDone`; `cancelPendingSave()` drops it and closes the dialog) **`recent`** (the File menu's list, `state/recent_files.hpp`) and **`lastFolder`** (the folder of the file opened or saved last, set by `AppState::noteRecent`; the start folder of the file dialogs; it need not exist any more). The recent list, `lastFolder` and `wheelZooms` are kept between runs by the settings file (`state/settings_store.hpp`).

**Depends on:** `core/notice/notice.hpp`, `state/overlays.hpp`. No UI. **Test:** `cases/state.inc`, `cases/overlays.inc`, `cases/app_state.inc`, `cases/hsv.inc`.

**Types**

`struct UiState`

| Field | Type | Default | Meaning |
|---|---|---|---|
| `notice` | `Notice` | no message | open/save/new results, shown in the first toolbar |

Protected member: `overlays_` (an `Overlays`; `AppState` also writes `ConfirmSave` there). Private members: `hoverX_`, `hoverY_`, `hoverValid_` (the pointer over the canvas).

**Functions**

**`const Overlays& overlays() const`**: which popups and dialogs are open (see `state/overlays.hpp`). The overlays' `display` lambdas and the shortcut gates read this.

**`void openOverlay(Overlay o)` / `void closeOverlay(Overlay o)`**: open or close the color picker or the New dialog. Opening counts in `openings(o)` every time, even when it is already open. **`ConfirmSave` is ignored here**: it is open exactly while an action waits, and only `AppState::guard`, `proceed` and `cancelPending` change that.

**`void setHover(float x, float y)` / `void clearHover()` / `bool hoverValid() const`**: where the pointer is over the canvas, in the **canvas's own coordinates** (what pointer events report), or nothing. It is stored that way, not as a document point, so the shown position stays right while the view zooms or scrolls under a still pointer. Hover has no revision and never repaints the canvas.

**`float hoverX() const` / `float hoverY() const`**: the stored position (canvas coordinates). `AppState::hoverDoc()` turns it into a document point.

### `state/overlays.hpp`
Which popups and dialogs are open. Several can be open at once (the "Save changes?" question comes up over an open New dialog when the window is closed), so this is a set with a fixed priority, not a single value.

**Depends on:** std: `<array>`, `<cstddef>`, `<cstdint>`, `<optional>`. No UI. **Test:** `cases/overlays.inc`, `cases/state.inc`.

**`SaveOptions`** is the eighth and last overlay (`kOverlayCount` = 8): the JPEG quality / BMP type dialog. It is last so it is shown over `ConfirmSave`, because the "Save changes?" question can be what asked for the save; Escape closes it and leaves the question. It counts as a dialog (`dialogOpen()`), so the file shortcuts wait while it is up.

**Types**

`enum class Overlay : std::uint8_t`: `Popup` (the generic popup: shape gallery, size list, context menu; closes on an outside click, shortcuts still work; opened only through `UiState::openPopup`), `EditColors` (a dialog: OK or Cancel), `NewDialog` (a dialog: needs an answer first), `ConfirmSave` (the "Save changes?" question, over everything else). **The order is the priority**: a later one is shown over an earlier one (it matches their `zIndex` in the UI: 120/121, 140, 150, 200), takes Esc first, and counts as on top. `kOverlayCount` is 4. `dialogOpen()` is true for `EditColors`, `NewDialog` and `ConfirmSave`.

`class Overlays`: read-only to everyone but `UiState` (which opens and closes every overlay but `ConfirmSave`) and `AppState` (which owns `ConfirmSave`), so the question's overlay can never disagree with the pending action.

**Functions**

**`bool isOpen(Overlay o) const`**.

**`unsigned openings(Overlay o) const`**: how often `o` was opened (starts at 0, counts every opening, closing does not count). A view that must refill or repaint when its overlay comes back compares this with the value it saw last (`new_document_dialog.hpp`, `color_popup.hpp`).

**`bool any() const`**: some overlay is open. The tool letter shortcuts wait while this is true (the hex and size fields type letters).

**`bool dialogOpen() const`**: the New dialog or the "Save changes?" question is open, so the file shortcuts (Ctrl+N/O/S) wait. A popup alone does not count: Ctrl+N and Ctrl+O close the color picker and go on.

**`std::optional<Overlay> top() const`**: the open overlay with the highest priority, or nothing.

### `state/pending_action.hpp`
An action that waits for the user's answer to "Save changes?". Knows nothing about documents: the caller says whether asking is needed.

**Depends on:** std: `<functional>`, `<utility>`. No UI. **Test:** `cases/state.inc`.

**Types:** `class PendingAction`.

**Functions**

**`void request(bool needsAsking, std::function<void()> action)`**: runs `action` now when `needsAsking` is false; otherwise holds it, replacing any action that was already waiting (the last request wins).

**`bool waiting() const`**: an action is held.

**`void proceed()`**: runs the held action, if any. It is released first, so the action itself may call `request()` again; that new question stays waiting.

**`void cancel()`**: drops the held action without running it.

### `state/layer_commands.hpp`
`namespace layercmd`: the Layers panel's commands, each finishing what a tool holds first (`finishToolWork`): `add`, `duplicate`, `removeActive`, `moveActiveUp`, `moveActiveDown`, `mergeActiveDown`, `flattenAll`, `select`, `toggleVisible`, `setOpacityPercent`, `rename`; and `canAdd`, `canDelete`, `canMergeDown`, `canFlatten`, `opacityPercent`. **Test:** `cases/layers.inc`.

### `state/image_commands.hpp`
The Image menu and the ribbon's Image group. Free functions of the state (like `state/selection_commands.hpp`), `inline`, global namespace.

**Depends on:** `core/document/page_transform.hpp`, `state/app_state.hpp`, `state/selection_commands.hpp`. No UI. **Test:** `cases/image_menu.inc`.

**`bool canTransformImage(AppState&, Transform)`**: false only for Rotate and Flip while the selection is inverted (everything outside a box has no frame to turn). Invert Colors is always allowed.

**`void transformImage(AppState&, Transform)`**: as in Paint, acts on the selection when there is one (`transformSelection`) and on the whole picture when there is not: the active tool's pending work is committed (`finishToolWork`), then `transformPage`, then `syncViewportToArtwork()` (a quarter turn swaps width and height). One undo step. Does nothing when `canTransformImage` says no.

### `state/status_text.hpp`
What the status bar says about the state. Presentation, so it lives beside `AppState` and not in it. Free functions, all `inline`, in the global namespace.

**Depends on:** `state/app_state.hpp`; std: `<cmath>`, `<cstddef>`, `<cstdint>`, `<string>`. No UI. **Test:** `cases/app_state.inc`.

**Functions**

**`std::string zoomText(const Viewport& viewport)`**: `lround(viewport.zoom() x 100)` and `%`, for example `75%`.

**`std::string byteSizeText(std::size_t bytes)`**: a size for people, 1024 per step: `812 B`, `64 KB` (whole), `96.0 MB` (one decimal), `1.25 GB` (two). Rounded half up, and a size that rounds up to the next unit is shown in it (never `1024 KB`).

**`std::size_t memoryBytes(const AppState&)`**: what the DOCUMENT holds: the pixels of every layer (hidden ones too, 4 bytes a pixel) plus `History::undoBytes()`. Not counted: redo steps, the strokes of an edit still open, the screen's copy of the picture, the program itself (so the Task Manager's number is larger).

**`std::string memoryText(const AppState&)`**: `Memory ` and `byteSizeText(memoryBytes(state))`, for example `Memory 96.0 MB`: the status bar's memory field.

**`std::string cursorText(const AppState& state)`**: empty when there is no hover; otherwise `"x, y"`, the pixel under the pointer: each coordinate is `floor` of the document coordinate (so the page's top-left pixel is `0, 0`, and a point half a unit above the page is `-1`). Outside the page the numbers are negative or past the size; it is not clamped.

**`std::string statusText(const AppState& state)`**: `"* title  -  W x H px  -  Z%"`. The `* ` is there only while `dirty()`. W and H are the artwork's size in pixels. Separators are two spaces, a hyphen, two spaces. It does not contain the cursor position.

---

### `state/background_state.hpp`

`enum class JobResult { Ok, Failed, Discarded }`: how a background file job ended (`Discarded`: it worked, but the document changed meanwhile, so the result was thrown away).

`class BackgroundState` (a member of `AppState`, `state.background`; pinned in memory, not copyable): which job runs (`Job::None`, `Saving`, `Opening`; `job()`, `busy()`), `usePool(WorkerPool*)`, `run(kind, work, done)` and `pump()`. `run` sends `work` to the pool and later calls `done(Outcome<R>)` on the UI thread; the job counts as running until just before `done`, so `done` may start the next one. With no pool both run at once on the calling thread. `pump()` runs the completions that are ready and returns how many.

### `state/ports.hpp`

`class Ports` (a member of `AppState`, `state.ports`; not copyable): the platform services as interfaces, `imageCodec()` (an `ImageCodec&`, see [Core: ports](#core-ports-image-codec-and-clipboard)) and `clipboard()` (a `ClipboardPort&`). It starts holding a `NullImageCodec` and a `NullClipboard` of its own, so a caller never checks for a missing port. `useImageCodec(ptr)` and `useClipboard(ptr)` install an implementation (the installed object must outlive every use; `App` declares them before the state); `nullptr` puts the null object back. **Depends on:** `core/image/image_codec.hpp`, `core/clipboard/clipboard_port.hpp`. No UI. **Test:** `cases/ports.inc`.

### `state/recent_files.hpp`
`class RecentFiles` (`UiState::recent`): the files opened or saved last, newest first, at most `kMax` (10). `add(path)` moves a path to the top (a repeat is not listed twice; empty paths are ignored), `remove(path)`, `clear()`, `load(paths)` (cleans what the file held; does not call `onChange`), `paths()`, `size()`, `revision()` (changes only when the list does), and `onChange(paths)` (called after a change that came from the user's actions; nothing in the program listens any more, because the settings file is written by comparing text, see `state/settings_store.hpp`). `label(i)` is the menu text, "1  name.png" (the file name only, a long one cut in the middle by `shorten` so the extension stays visible, never inside a UTF-8 character). AppState adds a file after a successful open or save. No liteui, no disk. **Test:** `cases/recent_files.inc` (`[recent]`).

### `state/settings_store.hpp`
Which parts of `AppState` are remembered and when the settings file is written. `captureSettings(state)` and `applySettings(state, settings)` copy the five remembered parts (wheel mode, smoothing, last folder, recent files, custom colors) out of and into the state; applying loads the recent list without calling its `onChange`. `class SettingsStore(file, oldRecentFile)`: `load(state)` reads the file (a missing or damaged one leaves the defaults; with no usable settings file the old `recent.txt` list is carried over, and that one case is written at once); `saveIfChanged(state)` builds the file's text and writes it only when it differs from the text last read or written, returning whether it wrote; a failed write is not tried again until the settings change. A `SettingsStore` with no file does nothing. The fields it watches are plain data the UI changes directly, so nothing is hooked: `App` calls `saveIfChanged` about once a second and once more when the window closes. **Depends on:** `io/recent_files_file.hpp`, `io/settings_file.hpp`, `state/app_state.hpp`; std. No UI. **Test:** `cases/settings_store.inc` (`[settingsfile]`).

### `state/autosave.hpp`
Autosave: while the picture has unsaved changes, a copy of it is kept in the recovery folder (D22). `unixSeconds()` is the clock the program passes in. `class AutoSave(config, pid, start)` (pinned; `AutoSave()` is switched off): `usePool(pool)` (nothing: write at once, the tests); `tick(state, now)`, UI thread, about every `kBeatSeconds` (15): never throws, never changes the document; a clean document has its copy removed; a changed picture is written (snapshot with layers on the UI thread, `recoveryfile::writeSet` on the worker) when there is no copy yet or `kIntervalSeconds` (60) passed, and between writes only the meta file is rewritten (the heartbeat); a copy that somebody deleted is written again; a failed write is announced once and not retried for a minute; a picture over `kMaxPixelBytes` (512 MiB; `setMaxPixelBytes` for the tests) gets none and the notice says so once. The completion also removes `RecoveryState::inherited` (sets already recovered) once the new copy exists. `finish(state)`: the normal exit; waits for a write in flight (so it cannot bring a removed copy back), then removes this run's files and the inherited sets. `enabled()`, `folder()`, `hasCopy()`, `session()`. It does not use `BackgroundState`, so a user's Save is never refused because a copy is being written. **Depends on:** `core/document/artwork_snapshot.hpp`, `io/recovery_folder.hpp`, `state/app_state.hpp`, `workers/worker_pool.hpp`. **Test:** `cases/recovery.inc` (`[recovery][autosave]`, `[pool]` for the threaded ones).

### `state/recovery_state.hpp`
`struct RecoveryState` (`AppState::recovery`): `offered` (the orphaned sets on offer, newest first; `Overlay::Recover` is open exactly while it is not empty) and `inherited` (sets recovered into the document, deleted by `AutoSave` once its own copy holds the picture). **Depends on:** `io/recovery_folder.hpp`. **Test:** through `cases/recovery_commands.inc`.

### `state/recovery_commands.hpp`
The start-up question's answers, `namespace recoverycmd`. `offer(state, sets)` opens the question (nothing on offer: nothing opens); `recover(state, onDone)` opens the newest set on a worker like Open (refused while a file job runs; a document that changed meanwhile means `Discarded`; a copy that cannot be read means `Failed` and the question stays) and makes it the document under its old name and path, unsaved, via `AppState::adoptRecovered`, then closes the question and moves the set to `inherited`; `discard(state)` deletes the newest and asks about the next; `notNow(state)` keeps every file. `ageText(seconds)` ("3 minutes ago") and `question(state, now)` are the dialog's words. **Depends on:** `io/ora_file.hpp`, `io/recovery_folder.hpp`, `state/app_state.hpp`, `state/file_jobs.hpp`. **Test:** `cases/recovery_commands.inc` (`[recovery][commands]`, `[e2e]` for the whole crashes).

### `state/save_commands.hpp`
Save As after the file name was picked, as free functions over `AppState` (no liteui, so the whole flow is tested; with no worker pool the write runs before they return). **`bool beginSave(state, path, onDone = {})`**: a PNG, GIF or TIFF name is saved at once (`saveFileAsync`); a JPEG or BMP name stores `AppState::pendingSave` (path, kind, the last answer as the draft, `onDone`) and opens `Overlay::SaveOptions`. False only when another file job is running. **`bool confirmSaveOptions(state, chosen)`**: closes the dialog, remembers the answer in `AppState::saveSettings` (quality clamped to 1 to 100, BMP type to one of the four) and saves; `onDone` runs when the file is written, so a "Save changes?" question that asked for the save goes on. **`void cancelSaveOptions(state)`**: nothing is written, `onDone` is not called, the question stays. Escape and a new `guard` request do the same. **Test:** `cases/save_as.inc` (`[saveas][flow]`).

### `state/file_jobs.hpp`

Free functions over `AppState` (the document operations with the slow part on a worker; see rule 18). `JobDone = std::function<void(JobResult)>`.

- `bool saveFileAsync(state, path, onDone = {})`: refuses (false, notice "Still saving..." or "Still opening...", `onDone` not called) while a job runs. Otherwise takes `artwork.snapshot()`, notes the generation, sets the notice "Saving X...", and writes on the worker. The completion: on failure "Could not save X: reason"; if the document was replaced meanwhile, "Saved X" and nothing else; otherwise `markSavedAt(snapshot revision)`, sets path and title, "Saved X". Then `onDone(Ok or Failed)`.
- `bool saveToCurrentAsync(state, onDone = {})`: false when `hasSavePath()` is false: no path yet, or a path that is not a file we write (an old `.litepaint`). The caller then asks where.
- `bool openFileAsync(state, path, onDone = {})`: reads and decodes on the worker (`imagefile::open`, through the codec port). The completion replaces the document (`adoptLoaded`, re-sync the view, "Opened X") only if the generation and the artwork's revision are those from the start; otherwise "Did not open X: the document changed while it loaded" and `Discarded`; a bad file is `Failed` ("Could not open X: reason").
- `void openDroppedAsync(state, paths)`: like `AppState::openDropped`: empty list gives the "not text" notice; tries the files in turn, a failure goes to the next, a discard stops, and all failing gives "None of the N dropped files could be opened".
- `void openDroppedGuarded(state, paths)`: `guard` + `openDroppedAsync`. What the canvas and the window use for a drop.
- `void openRecentGuarded(state, path)`: a File menu recent entry. `guard` (asks "Save changes?" first), then `openFileAsync`; a file that cannot be opened (moved, deleted, damaged) is taken off the recent list and the notice says why. `saveFileAsync` now writes with `state.saveSettings` as they are when it starts, and a file that was written is added to `state.recent`, whichever document is open by then.

## Workers

### `workers/worker_pool.hpp`

Namespace `workers`; standard library only. `template<class T> using Outcome = std::expected<T, std::string>`. `runCaught(work)`: runs a callable here and turns an exception into the error. `class WorkerPool(threads = 1)`: `submit(work, done)` (`work` returns a value; runs on a pool thread, FIFO; `done(Outcome<R>)` runs on the thread that calls `drainCompletions()`), `drainCompletions()` (runs the ready completions in submission order, returns how many), `outstanding()` (submitted, completion not yet run), `setNotify(fn)` (before the first `submit`; `fn` runs on a pool thread after each completion is queued and must be thread-safe: the App passes `LiteUI::wake()`). One thread is a serial lane. The destructor finishes the running jobs, drops the jobs not started and the completions not delivered, and joins. UI thread only: `submit`, `drainCompletions`, `outstanding`, `setNotify`.

## Core: basic types

### `core/color/rgba.hpp`
`core/` cannot use liteui's `Color`, so strokes and the brush use this plain 8-bit RGBA type; `ui/color_convert.hpp` converts at the boundary.

**Depends on:** `<cstdint>`. No UI. **Test:** used by every case in `cases/raster.inc` and `cases/artwork.inc`; compared with `==` throughout.

**Types**

`struct Rgba8` (aggregate; `Rgba8{r, g, b, a}` works)

| Field | Type | Default | Range |
|---|---|---|---|
| `r`, `g`, `b` | `uint8_t` | 0 | 0..255 |
| `a` | `uint8_t` | 255 | 0 (transparent)..255 (opaque), straight alpha |

`Rgba8{}` is opaque black. `operator==` is a defaulted `constexpr` friend: it compares all four fields, so two colors that differ only in alpha are different. There is no ordering and no hash.

### `core/geometry/point.hpp`
**Depends on:** nothing. No UI. **Test:** none of its own (used by `shapes.inc`, `smoothing.inc` and `viewport.inc`).

**Types**

`struct Point { float x = 0, y = 0; }`: an aggregate, so `Point{x, y}` works. The meaning of the coordinates depends on who uses it: strokes store points in document units, and `Viewport::toDoc` returns document units. It has no operators.

### `core/geometry/smoothing.hpp`
How a stroke's sampled points become a path for drawing. Nothing stores the points any more (a stroke is painted into the picture as it is made); only the way they are replayed does.

Raw samples drawn as straight segments show corners where the pointer was sampled coarsely. Instead the path runs through the **midpoints** of consecutive points as quadratic curves, with each sampled point as the control point (the usual "midpoint smoothing"). It is smooth where the samples bend a little, never leaves the bounding box of the samples, and starts and ends exactly on the first and last point. A vertex that turns **sharply stays a corner**, so the corners of a rectangle (and a deliberate V in a freehand stroke) are not rounded off.

**Depends on:** `core/geometry/point.hpp`, `<cmath>`, `<vector>`. No UI. **Test:** `cases/smoothing.inc`.

**Constants**

| Name | Type | Value | Meaning |
|---|---|---|---|
| `kCornerTurnDegrees` | `inline constexpr float` | 60 | a turn of more than this at a vertex stays a corner (a straight segment); 45 degrees is smooth, 90 is sharp |

**Functions**

**`template <class PathSink> void smoothPath(const std::vector<Point>& pts, PathSink& sink)`**
- Input: the stroke's points and a sink with `moveTo(Point)`, `lineTo(Point)` and `quadTo(Point control, Point to)`. It does not allocate.
- Details: nothing is emitted for fewer than 2 points (a dot is not a path). Otherwise: `moveTo(pts[0])`; then for each interior point `i`, either `lineTo(pts[i])` when the turn there is a corner, or `quadTo(pts[i], midpoint(pts[i], pts[i+1]))`; and finally `lineTo(pts[last])`. Two points are therefore one straight line. A repeated point (zero-length segment) has no direction and is never a corner. The turn is measured as the angle between the incoming and the outgoing segment.
- The canvas calls it through a small adapter around `CanvasContext` (see `canvas_paint.hpp`). The ellipse tool's 65-point outline has turns of about 6 degrees, so it gets smoother; a rectangle's 90-degree corners stay sharp.

---

**`class PathSmoother`** : the same path, built one point at a time while a stroke is being drawn. `add(Point, sink)` for each accepted point, then `finish(sink)`; the steps it gives the sink are exactly those `smoothPath` gives for the whole list, in the same order (a test holds this on random lists). A vertex can only be drawn once the point after it is known, so the end of the stroke on screen is about half a segment behind the pointer until `finish`. `reset()` starts over; `count()` is the points added. Both use `smoothing_detail::vertex`, the one place that decides between a corner (a line to the vertex) and a curve (a quad to the midpoint after it). The pen draws these steps through `raster::CapsulePath`, so the stored data does not exist any more: the smoothing is only ever in the pixels.

## Core: color

### `core/color/hsv.hpp`
Hue/saturation/value, and hex text, for the color picker.

**Depends on:** `core/color/rgba.hpp`, `<algorithm>`, `<cmath>`, `<cstdint>`, `<optional>`, `<string>`, `<string_view>`. No UI. **Test:** `cases/hsv.inc`.

**Types**

`struct Hsv { float h = 0, s = 0, v = 0; }`: `h` in degrees (any value; it wraps on conversion), `s` and `v` from 0 to 1.

**Functions**

**`Hsv toHsv(const Rgba8& c)`**: alpha is ignored. A gray, black or white has `s` = 0 and `h` = 0 (its hue is undefined, so 0 is picked). `v` = the largest channel / 255; `s` = (max - min) / max. Hue is in `0..360`.

**`Rgba8 toRgba(const Hsv& hsv, uint8_t alpha = 255)`**: `h` is wrapped into `0..360` (360 is red again, -60 is 300), `s` and `v` are clamped to `0..1`. Each channel is rounded half up, once, at the end. Alpha is the given value. For every `Rgba8`, `toRgba(toHsv(c))` gives `c` back exactly (checked for every gray and a grid of colors).

**`std::string toHex(const Rgba8& c)`**: `"#RRGGBB"`, upper-case; alpha is not written.

**`std::optional<Rgba8> parseHex(std::string_view text)`**: reads `#RRGGBB`, `RRGGBB`, `#RGB` or `RGB`, any case, with spaces around ignored; the 3-digit form doubles each digit (`#F08` is `#FF0088`). Anything else (empty, wrong length, a non-hex character, `##...`, an inner space, `0x...`) gives nullopt. Alpha is 255.

### `core/color/color_picker.hpp`
The state behind the color picker popup and the maths from pointer positions to values. It keeps **HSV**, not just RGB, because a gray or black has no hue: dragging to a corner must not throw away where the hue bar was.

**Depends on:** `core/color/hsv.hpp`, `<algorithm>`. No UI. **Test:** `cases/hsv.inc`.

**Types**

`class ColorPicker`: private state is the `Hsv` (starts at 0, 0, 0) and a revision counter.

**Functions**

**`const Hsv& hsv() const`**, **`Rgba8 color() const`** (`toRgba(hsv)`), **`unsigned revision() const`** (bumped by every change, so a view repaints by comparing it).

**`void follow(const Rgba8& c)`**: follows a color changed elsewhere (a swatch, the hex field, a recent color). If the current HSV already gives the same red, green and blue (alpha is not compared) nothing changes and the revision is not bumped, which keeps the hue of a gray or black. Otherwise the HSV becomes `toHsv(c)`.

**`void setHue(float h)`**: clamped to `0..360`. **`void setSaturationValue(float s, float v)`**: each clamped to `0..1`. Both bump the revision.

**`void pickSquare(float x, float y, float w, float h)`**: a pointer at (x, y) inside a w x h saturation/value square: saturation = x / w (grows to the right), value = 1 - y / h (grows upward). Positions outside are clamped to the edge. A square with `w` or `h` <= 0 is ignored (no change, no revision bump).

**`void pickHue(float x, float w)`**: a pointer at x on a hue bar of width w: hue = x / w x 360, clamped to `0..360`. `w` <= 0 is ignored.

### `core/color/color_state.hpp`
`ColorSlot { Primary, Secondary }` and `ColorState { color1 (near black), color2 (white), transparentBack }` with `get(slot)`, `other(slot)` and `blank()`. The colors are opaque; opacity is applied by `Brush::strokeColor(picked)`. `transparentBack` is the user's manual switch: `blank()` is Color 2, or the transparent pixel `{0, 0, 0, 0}` when it is on, and it is what the eraser, Delete, a lifted selection, a crop outside a loop, new area from Skew or Resize leave behind. Nothing but the user's click changes it (not New, not Open). **Test:** `cases/colors.inc`.

### `core/color/recent_colors.hpp`
The colors most recently drawn with.

**Depends on:** `core/color/rgba.hpp`, `<algorithm>`, `<cstddef>`, `<vector>`. No UI. **Test:** `cases/hsv.inc`.

**Constants:** `RecentColors::kMax` (`static constexpr size_t`) = 10.

**Types:** `class RecentColors`: a list of `Rgba8`, newest first, no duplicates.

**Functions**

**`const std::vector<Rgba8>& colors() const`**: the list. Empty at first. Invalidated by `use`.

**`void use(const Rgba8& c)`**: puts `c` at the front. If it is already first nothing changes; if it is elsewhere it moves to the front (no duplicate); past `kMax` entries the oldest falls off. Colors are compared with `==`, alpha included. The canvas calls it at the start of every gesture of a tool whose `usesColor()` is true, with the brush's picked (opaque) color, not the translucent stroke color.

---

## Core: raster

Pixel arithmetic with no document in sight. Everything is integer math, so a picture is identical on every compiler (the golden hashes in `cases/golden.inc` hold this), and every function reports its result by calling `sink.plot(x, y, coverage)` (coverage 1..255, the largest wins when a pixel is reported twice) on whatever sink it is given: the document's `Painter`, or a collector in a test.

### `core/geometry/irect.hpp`
`struct IRect { int x0, y0, x1, y1; }`: a box of whole pixels, **half open** (`x0 <= x < x1`), in document units (one unit is one pixel). **Depends on:** `<algorithm>`. **Test:** `cases/raster.inc`.

`empty()` (`x1 <= x0 || y1 <= y0`), `width()` / `height()` (0 when empty), `contains(x, y)`, `intersect(o)` (the empty result is always `{0, 0, 0, 0}`, never a box with its corners the wrong way round), `united(o)` (an empty box adds nothing), `grown(m)`, and `==` (**every empty box is equal**).

### `core/raster/bitmap.hpp`
The picture itself: `width x height` pixels of `Rgba8`, row-major from the top, no padding, straight alpha. A plain value: copying copies the pixels. `hasTransparency(box)` / `hasTransparency()`: true when some pixel of the box is not fully opaque; it reads only the alpha bytes. **Depends on:** `core/color/rgba.hpp`, `core/geometry/irect.hpp`, `core/image/raster_image.hpp`; std: `<algorithm>`, `<cstddef>`, `<cstdint>`, `<cstring>`, `<optional>`, `<type_traits>`, `<utility>`, `<vector>`. **Test:** `cases/raster.inc`.

A `static_assert` ties `Rgba8` to 4 plain bytes, because pixels are copied as raw bytes.

| Member | Meaning |
|---|---|
| `Bitmap(w, h, fill)` | a bitmap filled with `fill`; a size that is not positive gives the empty 0 x 0 bitmap; may throw `std::bad_alloc` |
| `width()`, `height()`, `empty()`, `bounds()`, `contains(x, y)`, `byteSize()` | |
| `at(x, y)`, `row(y)`, `data()` | **trust the caller** (check with `contains` or clip to `bounds()`) |
| `get(x, y)` | the pixel, or transparent black outside |
| `fill(c)`, `fillRect(r, c)` | `fillRect` clips |
| `uniform()`, `uniform(r)` | the one color every pixel of `r` has, or nothing; compared four bytes at a time |
| `extract(r)` | a copy of `r` **clipped to the bitmap first**: the result is as big as the part inside (0 x 0 when none) |
| `blit(src, dx, dy)` | writes `src` with its corner at `(dx, dy)`, replacing (no blending); drops what is outside |
| `copyRect(src, dx, dy)` | copies a rectangle inside the same bitmap; overlap-safe (as if the source had been copied out first); clipped on both ends |
| `Bitmap::fromImage(RasterImage)`, `toImage()` | to and from the ports' RGBA bytes; an invalid image gives the empty bitmap |
| `==` | same size and pixels |

### `core/raster/blend.hpp`
Pixel arithmetic in integers. **The rounding rule, used by everything:** a result is the exact value rounded to the nearest whole number, an exact tie going up, and rounded **once**, from the exact numerator (never a rounded intermediate that is rounded again): `(numerator + divisor / 2) / divisor`. Dividing by 255 can never tie (255 is odd). **Depends on:** `core/color/rgba.hpp`, `<cstdint>`. **Test:** `cases/raster.inc` (`[blend]`).

`namespace raster`: `div255(x)` (round of `x / 255`, exact on multiples of 255), `mul255(a, b)` (round of `a * b / 255`), `withCoverage(c, coverage)` (the color with its alpha scaled by a coverage 0..255), and `over(dst, src)`: "source over" on straight alpha. An opaque source gives the source, a clear one the destination, an opaque destination stays opaque (per channel `(sc * sa + dc * (255 - sa)) / 255`, one rounding), and the general case computes alpha and color from one exact numerator each. A test checks it against the exact rational formula for 20,000 random pixel pairs. Also `erased(dst, coverage)`, "destination out": the alpha loses that fraction (rounded once), the color stays, and when nothing is left the result is exactly `{0, 0, 0, 0}`; and `sameColor(a, b)`: equal, or both fully transparent whatever their r g b. **Test:** also `cases/transparency.inc`.

### `core/raster/stamp.hpp`
**`class Stamp`**: the pen's tip, a small mask pressed on a point. `Stamp::round(size)` is the pixels whose center is inside the circle of diameter `size` (exact integer test: sizes 1, 2, 3, 4, 5 have 1, 4, 9, 12, 21 pixels); `Stamp::square(size)`. Coverage is 0 or 255 (hard edges, D3). Pressed on a CENTER pixel it reaches `left() = size / 2` before and `right()` after, so an odd size is centered and an even one leans right and down. `at(i, j)`, `size()`, `pixelCount()`, and for solid stamps `solid()` and `rowFirst(j)` / `rowLast(j)` (each row is one run).

`place(sink, stamp, cx, cy)` plots every cell. `stampOutside(stamp, cx, cy, clip)`. **`class Stamper(sink, stamp, clip)`**: `press(cx, cy)` plots only the cells the stamp **adds** to the previous press (a pixel already reported at full coverage is not reported again), so a line of stamps costs the pixels of its outline, not `size x size` per step; the pixel set is exactly that of `place` at every point (a test checks random walks), and presses that cannot reach `clip` are skipped. **Depends on:** `core/geometry/irect.hpp`. **Test:** `cases/raster.inc` (`[stamp]`).

### `core/raster/lines.hpp`
**Hard lines.** `bresenham(x0, y0, x1, y1, fn)`: the classic line, both ends included, the same pixels whichever way round the ends are given (they are put in a fixed order first). `stampLine(sink, stamp, x0, y0, x1, y1, clip)`: a stamp pressed along it through a `Stamper`; with a size-1 stamp it is exactly Bresenham.

**Smooth lines**, in fixed point (`kSub` = 16 units per pixel; pixel `(i, j)` has its center at `(16 i + 8, 16 j + 8)`; `struct Fixed { int x, y; }`). `toFixed(x, y)` rounds document units to 1/16 pixel (clamped to +-2^20, NaN is 0). `capsule(sink, a, b, radius, clip)`: every pixel the segment swept by a disc of `radius` (1/16 pixel) touches, with a coverage that falls from 255 to 0 across one pixel at the edge, round ends (`a == b` is a disc). Distances use integer products and **IEEE-exact** `sqrt`, division and multiplication on integers that fit a double exactly, so the result is the same on every platform (also checked with `-ffp-contract=fast`). The coverage of a pixel does not depend on the direction, so joined capsules have round joins and no seam. `capsuleRadius(width)`.

**`class CapsulePath<Sink>(sink, width, clip, cur = {})`**: what the steps of a smoothed path (`moveTo`, `lineTo`, `quadTo`, from `core/geometry/smoothing.hpp`) become: each piece, and each short piece a curve is cut into (`flattenQuad`: integer De Casteljau, about one piece per 4 pixels, 2 to 32), is a capsule. `dot(p)` is a path of one point; `cur()` lets a path go on in a later call. The pen and the old-file importer both draw through it, so they look the same.

`pixelOf(float)`: the pixel a document position is in (the floor, clamped, NaN is 0). **Depends on:** `core/geometry/irect.hpp`, `core/geometry/point.hpp`, `core/raster/stamp.hpp`, `<algorithm>`, `<cmath>`, `<cstdint>`, `<cstdlib>`. **Test:** `cases/raster.inc` (`[lines]`).

### `core/raster/flood_fill.hpp`
**`template <class Sink> std::size_t floodFill(const Bitmap&, int seedX, int seedY, Sink&)`**: scanline flood fill, no recursion (a big picture cannot overflow the stack). Grows the seed to the whole horizontal run of pixels with exactly the seed pixel's color, reports it, then seeds each separate matching run in the rows above and below. A sink that has `plotRun(y, x0, x1)` (x1 one past the end; `Painter` has it) is given the whole run in one call, any other sink gets `sink.plot(x, y, 255)` per pixel; both mean the same. **4-connected** (a diagonal gap does not leak). Returns how many pixels it reported; 0 when the seed is outside. The sink may paint the bitmap being read: a one-byte-per-pixel mask of reported pixels (not `std::vector<bool>`: D25) means none is looked at twice; rows are read through pointers. **Depends on:** `core/raster/bitmap.hpp`. No UI. **Test:** `cases/basic_tools.inc` (`[fill]`), `cases/fill_runs.inc` (`[runs]`: run path against a plain queue fill and against the one-pixel path).

### `core/raster/shape_raster.hpp`
Rectangles and ellipses as pixels, given as a half-open `IRect` of pixels. `limited(box)` moves a box into +-16384 so the ellipse arithmetic (four sizes multiplied, in 64 bits) cannot overflow; every function applies it. `fillRect(sink, box, clip)`; `outlineRect(sink, stamp, box, clip)` (four stamped lines through the edge pixels: square corners with a square stamp); `fillEllipse(sink, box, clip)`: every pixel whose center is inside the ellipse, by the exact integer test `(2i + 1 - w)^2 h^2 + (2j + 1 - h)^2 w^2 <= w^2 h^2`, so it is symmetric by construction; `outlineEllipse(sink, stamp, box, clip)`: the pixels of the filled ellipse that touch the outside (a thin closed ring), with the stamp pressed on each, walked in two passes (left sides, then right sides) so the `Stamper` stays cheap. **Depends on:** `core/geometry/irect.hpp`, `core/raster/lines.hpp`, `core/raster/stamp.hpp`. **Test:** `cases/raster.inc` (`[shape]`).

---

## Core: document

### `core/document/artwork.hpp`
The document: layers of bitmaps (straight alpha, D1, D19, D20), which one is active, and the history of the edits made to them. `bitmap()` and `pixels()` are the ACTIVE layer, so tools work unchanged; `flat()`, `flatRegion(r)` and `flatAt(x, y)` are the picture as seen. Layer reads: `layers()`, `layerCount()`, `activeLayer()`, `layersRevision()`; `setActiveLayer(i)` (no undo step, `revision()` unchanged); `run(cmd)` runs a layer command as one step; `replaceAll(bitmaps)` and `mapLayers(fn(bitmap, layerIndex))` change every layer's bitmap in one step. Replaces `Drawing`. Over the 300-line limit's edge on purpose: nothing more goes in, see `edit_chunks.hpp` and `layer_ops.hpp`.

**Depends on:** `core/color/rgba.hpp`, `core/document/changed_region.hpp`, `core/document/history.hpp`, `core/document/paint_surface.hpp`, `core/document/pixel_delta.hpp`; std: `<algorithm>`, `<cstdint>`, `<memory>`, `<optional>`, `<utility>`, `<vector>`. No UI. **Test:** `cases/artwork.inc`.

**Constants:** `kPageW` / `kPageH` (816 x 1056, the default size, floats), `kMinPageSize` 1, `kMaxPageSize` 8192 (both in `page_limits.hpp`), `kPageColor` (opaque white: what a new page and the eraser are filled with). `ArtworkSnapshot { Bitmap bitmap; unsigned revision; std::vector<Layer> layers; }` (`artwork_snapshot.hpp`): a copy a worker thread can write out; `bitmap` is the picture as seen, `layers` is filled only by `snapshot(true)`.

**`class Artwork final : public PaintSurface`.** Moves, never copies (it owns commands).

**EDITS.** Every change to the pixels happens inside an edit: `beginEdit()`, writes (a `Painter`'s), `commitEdit()` = **one undo step**. The first write into each 128 x 128 square saves that square's old pixels (`touch`); at commit, the squares whose pixels really differ become one `PixelDeltaCommand`. An edit that changed nothing records nothing and puts `revision()` back (so a click that drew nothing is not a change and keeps the redo steps). `abortEdit()` puts every pixel back.

| Member | Meaning |
|---|---|
| `Artwork()`, `Artwork(w, h)` | a white picture (default 816 x 1056; sizes clamped to 1..8192); may throw `std::bad_alloc` |
| `width()`, `height()`, `bitmap()`, `revision()`, `editOpen()`, `history()` | |
| `canUndo()`, `canRedo()` | false while an edit is open |
| `snapshot()` | `ArtworkSnapshot`; an edit in progress is included, as it is on the page |
| `takeChanged()` | the `ChangedRegion` since the last call; forgets it; for ONE reader (the canvas) |
| `beginEdit()` | starts an edit; an open one is committed first |
| `touch(r)` | saves the squares `r` reaches, once per edit. Call BEFORE writing there. No-op without an edit |
| `changed(r)` | says the pixels of `r` were written: `revision()` bumps and the box joins the changed region |
| `pixels()` | the mutable bitmap (a `Painter` writes through it) |
| `commitEdit()`, `abortEdit()` | see above |
| `clear(with = kPageColor)` | `with` (the page color, or transparent when the user's switch is on) over everything, as one step, saving only the squares that are not already blank; not an edit on a blank page; an open edit is committed first |
| `reset(w, h, fill = kPageColor)`, `setBitmap(bitmap)` | New and Open: a fresh history, everything changed, an open edit dropped and every painter stopped (`session()` changes); `setBitmap` refuses an empty bitmap |
| `undo()`, `redo()` | through the history; `changed()` gets the step's box, not "all" |
| `accepting()`, `session()`, `willWrite(r)`, `wrote(r)` | the `PaintSurface` interface |

### `core/document/layer.hpp`
`kMaxLayers` (32); `LayerProps { name, visible, opacity }` (0 to 255); `Layer { Bitmap bitmap; name; visible; opacity }` with `props()` / `setProps()`. **Depends on:** `core/raster/bitmap.hpp`. **Test:** `cases/layers.inc`.

### `core/document/composite.hpp`
`namespace layers`: `flatAt(layers, x, y)`, `flatRegion(layers, rect)`, `flatten(layers)`, `mergedDown(lower, upper)`: the visible layers painted bottom to top with `raster::over`, alpha scaled by the layer's opacity; the bottom visible layer's pixel is kept as it is (D20). **Depends on:** `layer.hpp`, `core/raster/blend.hpp`. **Test:** `cases/layers.inc`.

### `core/document/layer_commands.hpp`
The undoable layer operations as `Command`s (rule 17): `AddLayerCommand`, `DeleteLayerCommand`, `MoveLayerCommand`, `LayerPropsCommand`, `MergeDownCommand`, `FlattenCommand`. A command that takes a layer off the page holds it and counts it in `bytes()`. Indexes are trusted: make them through `layer_ops.hpp`. **Test:** `cases/layers.inc`.

### `core/document/layer_ops.hpp`
`namespace layerops`: `addLayer`, `duplicateLayer`, `deleteLayer`, `moveLayer`, `setLayerProps`, `setLayerVisible`, `setLayerOpacity`, `renameLayer`, `mergeLayerDown`, `flattenLayers`, `freshName`. Each is one undo step, checks its indexes, returns whether it did anything, and reports a failed allocation as `false`. **Test:** `cases/layers.inc`.

### `io/zip.hpp`, `io/inflate.hpp`
`zip::Writer` (`add(name, bytes)`, `finish()`: stored entries, fixed date, no zip64), `zip::Reader` (`open(bytes)`, `has`, `read(name, limit)`: stored and deflated, CRC-checked, entry count and sizes capped), `zip::crc32`; `zip::inflate(in, out, limit)`: raw DEFLATE (RFC 1951), strict. **Test:** `cases/zip.inc`.

### `io/ora_xml.hpp`, `io/ora_file.hpp`, `io/picture_file.hpp`
`ora::escapeXml/unescapeXml`, `opacityText/parseOpacity`, a tolerant tag reader; `ora::encode/save(snapshot, ...)`, `ora::decode/open(...)` (layers bottom first); `picturefile::open` (any file as layers), `save` (by name), `flattens(path, layerCount)`. `imagefile::isOra`. **Depends on:** `core/image/image_codec.hpp` (the PNGs), `io/zip.hpp`. **Test:** `cases/ora.inc`.

### `core/document/edit_chunks.hpp`
`EditChunks`: the old 128 x 128 squares an edit saves (D2), taken out of `Artwork`: `reset(w, h)`, `touch(bitmap, rect)`, `take(bitmap)` (the changed squares as `ChunkDelta`s), `putBack(bitmap, changed)`. **Test:** `cases/artwork.inc`, `cases/history.inc`.

### `core/document/artwork_snapshot.hpp`, `core/document/page_limits.hpp`
`ArtworkSnapshot` (see `artwork.hpp`); `kPageW`, `kPageH`, `kMinPageSize`, `kMaxPageSize`.

### `core/document/paint_surface.hpp`
What a `Painter` needs from the thing it paints on: `pixels()`, `accepting()`, `session()` (changes when the painting that was going on is over: a new edit, a new document), `willWrite(r)` (the document saves the old pixels), `wrote(r)`. `Artwork` implements it; **`PlainSurface(Bitmap&)`** is a bare bitmap (no recording, always accepting) for the old-file importer and tests. **Depends on:** `core/geometry/irect.hpp`, `core/raster/bitmap.hpp`. **Test:** `cases/artwork.inc`.

### `core/document/painter.hpp`
Paints ONE stroke (one color, one opacity) onto a surface, laying the color over the picture, or in `PaintMode::Erase` taking alpha away (`raster::erased`) so the eraser can make pixels transparent; the **sink** the raster functions report to (architecture rule 12). **Depends on:** `core/color/rgba.hpp`, `core/document/paint_surface.hpp`, `core/document/pixel_delta.hpp`, `core/geometry/irect.hpp`, `core/raster/blend.hpp`; std. **Test:** `cases/artwork.inc` (`[painter]`).

**The rule that makes a translucent stroke right:** a pixel ends as the pixel it was BEFORE the stroke, painted over with the color at (opacity x the LARGEST coverage the stroke gave it). So overlapping stamps, or a path crossing itself, are one coat, not one per overlap. To do that it remembers, per 128 x 128 square it has reached, the base pixels and the largest coverage so far; the first write into a square calls `willWrite`, so the document can undo it. It can also take its own paint off again.

| Member | Meaning |
|---|---|
| `Painter(surface, color)` | the color's alpha is the opacity. Belongs to the edit open now |
| `alive()` | the edit it was made for is still the open one; when false every call does nothing |
| `clip()` | the whole picture, for the raster functions |
| `draw(fn)` | runs `fn(painter)` and then tells the surface what changed, once. Use this |
| `plot(x, y, coverage)` | the sink call (inside `draw`); outside the picture ignored; a coverage not larger than before changes nothing |
| `plotRun(y, x0, x1)` | `plot(x, y, 255)` for a whole piece of a row, clipped to the picture (what a fill reports, D25): the chunk is found once per 128 pixels, a piece nothing has reached yet is saved and painted with block operations, the dirty and painted boxes grow once per piece. The result is exactly that of the single calls |
| `restore(r)`, `restoreAll()` | puts the pixels back as before the stroke and forgets the coverage, so they can be painted again: how a shape is previewed |
| `painted()` | the box of what is painted and not taken back |

### `core/document/pixel_delta.hpp`
`kChunkSize` = 128. **`class PixelBlock`**: the pixels of one square at one moment; a square that is all one color is kept as that color and costs no memory (`isSolid()`, `bytes()`, `writeTo(bitmap, x, y)`, `toBitmap()`). `struct ChunkDelta { IRect rect; PixelBlock before, after; }`. **`class PixelDeltaCommand : Command`**: `apply` writes the after blocks, `revert` the before blocks (plain copies and fills, exact), each returns the box of all the squares; `bytes()` counts the blocks that hold pixels. **Depends on:** `core/document/history.hpp`, `core/geometry/irect.hpp`, `core/raster/bitmap.hpp`. **Test:** `cases/history.inc`.

### `core/document/changed_region.hpp`
Where the picture changed, as one box of pixels. `Artwork` fills it and the canvas drains it (`Artwork::takeChanged()`), so a canvas that keeps its pixels can repaint just that box. **Depends on:** `core/geometry/irect.hpp`. No UI. **Test:** `cases/artwork.inc` (tag `[changed]`).

`class ChangedRegion`: one box that grows to hold every change, or "all" when a change has no useful box (a new picture). Starts empty. `any()`, `all()` (implies `any()`), `bounds()` (an `IRect`, meaningful when `any() && !all()`), `addAll()` (from then on `add` does nothing), `add(IRect)` (an empty box changes nothing; the first box is kept, later ones grow it). **The rule: a box may be too big, never too small.** (`Bounds` and `pointsBounds` of the stroke model are gone.)

### `core/document/history.hpp`
The undo and redo machinery: a `Command` per kind of edit, and the `History` that stacks them. `Artwork` is the only user. **Depends on:** `core/geometry/irect.hpp`, `core/raster/bitmap.hpp`; std: `<cstddef>`, `<deque>`, `<memory>`, `<optional>`, `<utility>`, `<vector>`. No UI. **Test:** `cases/history.inc`.

**Types**

`struct Page { Bitmap bitmap; }`: what an edit changes.

`class Command`: abstract. `apply(Page&)` and `revert(Page&)` each return the **box of pixels they changed** (too big is fine, too small is a bug); after `revert` the page must be exactly as before `apply`. `bytes()` is the memory the command holds (default 0). The commands are `PixelDeltaCommand` (`pixel_delta.hpp`) and `ReplaceBitmapCommand` (a size change: holds only the bitmap that is not on the page and swaps on apply and revert).

`class History(byteBudget = 256 MiB)`: two stacks of owned commands. Move-only. **`kMaxSteps`** = 50 undo steps **and** a byte budget; past either, the oldest steps are dropped, **never the newest** (the last thing the user did can always be undone, even when it alone is over the budget). Redo steps are not counted.

**Functions:** `canUndo()`, `canRedo()`, `undoSteps()`, `redoSteps()`, `undoBytes()`, `byteBudget()`; `execute(page, cmd)` (applies, records, discards redo; returns the box), `record(cmd)` (an edit already on the page; discards redo), `discardRedo()`, `undo(page)` / `redo(page)` (`std::optional<IRect>`: the box changed, or nothing when there is no step), `reset()`.

### `core/document/page_transform.hpp`
The Image menu's exact transforms on the WHOLE picture, as one undo step. Free function, `inline`, global namespace.

**Depends on:** `core/document/artwork.hpp`, `core/selection/transform.hpp`. No UI. **Test:** `cases/image_menu.inc`.

**`bool transformPage(Artwork& art, Transform t)`**: rotates, flips or inverts the colors of the whole picture; true when the picture changed. An open edit is committed first. A turn by 90 degrees changes the size, so it is `Artwork::replaceBitmap` (a `ReplaceBitmapCommand`: the old bitmap is counted against the history budget, D2). Every other transform keeps the size, so it is an ordinary edit (`beginEdit`, `touch`, `blit`, `changed`, `commitEdit`): only the 128 x 128 squares whose pixels really change are stored. A transform that leaves the picture as it was (a blank page flipped, a blank square turned) records no step and keeps `revision()`.

### `core/document/page_size.hpp`
The page sizes the New dialog offers, and reading a size the user typed.

**Depends on:** `core/document/artwork.hpp`, `<array>`, `<optional>`, `<string_view>`. No UI. **Test:** `cases/page.inc`.

**Constants**

| Name | Type | Value | Meaning |
|---|---|---|---|
| `kPagePresets` | `inline constexpr std::array<PagePreset, 4>` | Letter 816 x 1056, A4 794 x 1123, HD 1920 x 1080, Square 1024 x 1024 | the preset buttons of the New dialog, in order. Letter equals the default page |

**Types:** `struct PagePreset { const char* name; int width, height; }`.

**Functions**

**`std::optional<int> parsePageSize(std::string_view text)`**: reads a page width or height: whole decimal digits only, spaces around them ignored, from `kMinPageSize` to `kMaxPageSize`. Leading zeros are fine (`0042` is 42). Anything else gives nullopt: empty, `0`, `8193`, more than 5 digits, a sign (`-5`, `+5`), a decimal point or exponent (`3.5`, `1e3`), a letter, an inner space, a non-ASCII digit.

---

## Core: viewport

### `core/viewport/view_geometry.hpp` and `view_geometry.cpp`
The arithmetic behind the scrollbars and the page's place in the view, with no state: give it sizes, get sizes back. `Viewport` keeps the zoom and the scroll and asks for these. Pure, no liteui, unit-tested alone. The declarations are in the header; the two functions are defined in `view_geometry.cpp`, which makes `litepaint_core` a static library.

**Depends on:** `<algorithm>` (the `.cpp`). No UI. **Test:** `cases/view_geometry.inc`, `cases/viewport.inc`.

**Constants**

| Name | Type | Value | Meaning |
|---|---|---|---|
| `kViewMargin` | `inline constexpr float` | 24 | backdrop margin around the page, in logical units. It does not scale with zoom |
| `kScrollbarSize` | `inline constexpr float` | 12 | scrollbar thickness in logical units. Must equal liteui's `kScrollbarThickness`; a `static_assert` in `ui/panels/canvas_paint.hpp` checks it |
| `kMinThumbLen` | `inline constexpr float` | 24 | shortest scrollbar thumb |

**Types**

`struct ViewGeometry`: derived sizes. All fields start at 0 / false.

| Field | Type | Meaning |
|---|---|---|
| `cw`, `ch` | `float` | zoomed content size: page size x `pxScale` + 2 x `kViewMargin` |
| `vbar`, `hbar` | `bool` | whether the vertical / horizontal scrollbar is showing |
| `availW`, `availH` | `float` | the view minus the scrollbars that are showing: the area the page is drawn in |
| `offX`, `offY` | `float` | centering offset on an axis where the content fits (0 on an overflowing axis) |
| `maxX`, `maxY` | `float` | largest scroll offset on each axis (0 when the content fits) |

`struct Thumb { float pos = 0; float len = 0; }`: a scrollbar thumb's start and length along its track, in logical units.

**Functions**

**`ViewGeometry computeViewGeometry(float docW, float docH, float pxScale, float viewW, float viewH)`**
- Inputs: the page size in document units, the logical units per document unit, and the view size in logical units.
- Details: whether a bar shows depends on the other bar (a bar takes space from the other axis), so it is settled in two passes. A bar appears only when the content exceeds the available size by more than 0.5, so float rounding does not make a bar flicker when the page exactly fits. Content smaller than the view is centered (`offX` is half the spare width, never negative); on an axis that overflows `offX` is 0 and `maxX` is the overflow. Every size is finite and at least 0, whatever the view size (an empty view gives zeros). `availW + maxX` is `max(cw, availW)`: what is visible plus what scrolls is the content.

**`Thumb scrollbarThumb(float track, float content, float scroll, float maxScroll)`**
- Inputs: the track length, the content length along it, the current scroll (0..`maxScroll`) and the largest scroll.
- Returns: the thumb: `len` is `track^2 / content`, but never shorter than `kMinThumbLen` and never longer than the track; `pos` runs from 0 to `track - len` as the scroll goes from 0 to `maxScroll` (0 when `maxScroll` is 0, so there is nothing to scroll).

### `core/viewport/ruler_ticks.hpp`
Where the ticks of the View tab's pixel rulers go. **`RulerScale rulerScale(float k)`**: for `k` logical units per document pixel, the smallest step of 1, 2, 5, 10, 20, 50, ... that keeps `kRulerLabelGap` (64) units between two labels (`major`), with `minor` a tenth of it (every pixel for steps 1, 2, 5) and a taller `mid` tick at the half from a step of 10 up. **`std::vector<RulerTick> rulerTicks(float origin, float k, float length)`**: the ticks inside 0..`length` for a ruler whose pixel 0 is at `origin`, in increasing order, each with its position, its pixel value (negative left of the page) and its level (`Minor`, `Mid`, `Major`; only majors are labelled). A `k`, `origin` or `length` that is not a finite positive size gives no ticks, and at most `kMaxRulerTicks` are made. Pure. No UI. **Test:** `cases/view_aids.inc` (`[ruler]`).

### `core/viewport/grid.hpp`
The pixel grid of the View tab's Gridlines. `gridVisible(zoom)`: true from 400% (`kGridMinZoom`), like Paint. **`GridSpan gridSpan(origin, k, visLo, visHi, docLen)`**: the first and last pixel boundary (0 to `docLen`) whose place on screen falls inside the visible range; empty (`first > last`) when none, and safe for a huge or tiny `k`. Pure. No UI. **Test:** `cases/view_aids.inc` (`[grid]`).

### `core/viewport/navigator.hpp`
The thumbnail panel of the View tab. **`NavigatorLayout navigatorLayout(docW, docH, availW, availH)`**: the panel in the bottom right corner of the visible canvas (10 units from the edges), the picture shrunk into a 160 x 120 box and never enlarged, `shown` false when the canvas is too small. The layout answers `contains(x, y)`, `toDoc(x, y)` (the document point a position means, held inside the picture so a drag that leaves the panel means the nearest edge) and `toCanvas(DocBox)` (for the frame of the visible part). `DocBox` is a box of document units. Pure. No UI. **Test:** `cases/view_aids.inc` (`[navigator]`).

### `core/viewport/zoom_steps.hpp`
The zoom levels the Magnifier steps through, like Paint's: `kMagnifierSteps` (12.5% to 3200%, as `zoom`, 1.0 = 100%) and **`float nextMagnifierZoom(float zoom, bool zoomIn)`**: the smallest step clearly above `zoom` going in, the largest clearly below it going out ("clearly" is 0.5%, so a zoom that is a step to within rounding moves on), the end step at either end. Pure. **Depends on:** `core/viewport/viewport.hpp`. No UI. **Test:** `cases/basic_tools.inc` (`[magnifier]`).

### `core/viewport/wheel_mapping.hpp`
`wheelAction(ctrl, shift, wheelZooms)` returns `WheelAction::Zoom`, `ScrollY` or `ScrollX`. Default: wheel scrolls, Shift sideways, Ctrl zooms; with `wheelZooms` Ctrl swaps the two. **Test:** `cases/wheel.inc`.

### `core/viewport/viewport.hpp`
Zoom, scrolling and scrollbar math for a page shown in a canvas. Pure arithmetic: no liteui, so it is unit-tested without a window. The header declares the class with its accessors, `toDoc` and the scrollbar thumbs; the rest is defined in two `.cpp` files split by responsibility: `viewport.cpp` (zoom, fit, `setViewSize`, `setDpr`, `clampScroll`) and `viewport_drag.cpp` (`pressScrollbar`, `beginPan`, `dragTo`, and the thumbnail's `pressNavigator` and `centerOn`). `visibleDocBox()` and `navigator()` (inline) give the part of the page the canvas shows and where the thumbnail sits; a press in the thumbnail starts a `ViewDrag::Navigator` drag that keeps centering the view on the point under the pointer, and ends by itself if the window shrinks until the panel no longer fits. The code is the same as when it was all inline; the split only keeps each file well under the 300-line limit. The canvas panel feeds it three things (its size, the display scale, pointer positions) and reads back the geometry to paint.

**Units.** `zoom` is device pixels per document unit (1.0 is pixel-exact on any display, and the toolbar's "100%"). `dpr` is device pixels per logical unit, reported by the canvas on paint. `pxScale() = zoom / dpr` is logical units per document unit. `scrollX/Y` are the top-left of the visible part in zoomed-content logical units.

The scrollable **content** is the page plus `kViewMargin` on every side. On an axis where the content fits in the view it is centered and that axis's scroll stays 0; on an axis where it does not, a scrollbar appears and the scroll runs from 0 to a maximum.

**Depends on:** `core/geometry/point.hpp`, `core/viewport/view_geometry.hpp` (the scrollbar constants, `ViewGeometry` and `Thumb`), `<algorithm>`, `<cmath>` (the `.cpp` files use them). No UI. **Test:** `cases/viewport.inc`, `cases/page.inc` (page-size changes).

**Constants**

| Name | Type | Value | Meaning |
|---|---|---|---|
| `kMinZoom` | `inline constexpr float` | 0.05 | smallest zoom (5%) |
| `kMaxZoom` | `inline constexpr float` | 32 | largest zoom (3200%) |
| `kWheelZoomStep` | `inline constexpr float` | 1.1 | zoom factor per wheel notch |
| `kButtonZoomStep` | `inline constexpr float` | 1.25 | zoom factor per Zoom -/+ button or Ctrl+=/Ctrl+- |

The geometry constants (`kViewMargin`, `kScrollbarSize`, `kMinThumbLen`) are in `view_geometry.hpp`, which this header includes.

**Types**

`ViewGeometry` and `Thumb` are in `core/viewport/view_geometry.hpp` (included here).

`enum class ViewDrag { None, Pan, VThumb, HThumb }`: what the pointer is currently dragging.

`class Viewport`: construct with `Viewport(float docW, float docH)`, the page size in document units (must be greater than 0, not checked). The page size can change later with `setDocSize`. Private state: `zoom_` (1.0), `dpr_` (1.0, plus a flag for "has been reported", false), `scrollX_`, `scrollY_`, `viewW_`, `viewH_` (0), a pending-fit flag (true), the drag state (`None`) with its press position and the scroll at the press, and the revision counter (0).

**Functions: reading state**

**`float zoom()`, `dpr()`, `scrollX()`, `scrollY()`, `viewW()`, `viewH()`, `docW()`, `docH()`**: plain accessors (`docW`/`docH` are the page size the viewport was told about).

**`ViewDrag drag() const`**: the active drag, `None` when idle.

**`unsigned revision() const`**: bumped by every function below that changes zoom, scroll, view size or dpr (each entry says when).

**`float pxScale() const`**: `zoom / dpr`, logical units per document unit.

**`ViewGeometry geometry() const`**
- Returns: `computeViewGeometry(docW, docH, pxScale(), viewW, viewH)`: the derived sizes for the current state. How the bars are settled, the 0.5 slack and the centering are described under `computeViewGeometry` in `view_geometry.hpp`. Before the first layout (view 0 x 0) every size is 0 and both bars are off.

**`Point toDoc(float x, float y) const`**
- Inputs: a canvas-local position in logical units, any value.
- Returns: the document-unit point under it: `(x + scrollX - offX - kViewMargin) / pxScale()`, and the same for y. It is **not** clamped to the page: over the margin or the backdrop it returns values below 0 or above the page size.
- Mirrors where the canvas puts the page, except for the device-pixel rounding the canvas applies (under one device pixel).

**Functions: zoom**

**`void zoomAbout(float newZoom, float ax, float ay)`**
- Inputs: the new zoom (clamped to `kMinZoom..kMaxZoom`; pass a finite value) and the anchor, a canvas-local position.
- Details: the document point under the anchor stays under it. The anchor is first clamped into the visible area (0..`availW`, 0..`availH`, measured before the zoom changes), so a pointer over a scrollbar or on the edge behaves sensibly. The scroll is re-clamped afterwards, so near the content's edges the point can shift. An axis on which the content fits stays centered. It always bumps the revision, even when the clamp leaves the zoom unchanged.

**`void zoomAboutCenter(float newZoom)`**: `zoomAbout` with the anchor at the middle of the visible area. Used by the buttons and shortcuts.

**`void zoomWithWheel(float dy, bool precise, float x, float y)`**
- Inputs: the wheel's vertical delta (positive = wheel down = zoom out), whether it is a precise device such as a trackpad, and the canvas-local pointer position.
- Details: `dy` == 0 does nothing (no revision change). A notched wheel multiplies the zoom by `kWheelZoomStep` (or divides, for zoom out) per event, whatever the size of `dy`. A precise device zooms continuously: the factor is `kWheelZoomStep^(-dy / 40)`. The horizontal delta is not used.

**`void requestFit()`**
- Details: asks for "fit the page to the view". The zoom becomes the smaller of 100% and the zoom at which the page plus margins fits both axes (`(view − 2 x kViewMargin) x dpr / pageSize`), with a floor of `kMinZoom`. It **never enlarges past 100%**. The scroll resets to 0 and the revision changes. If the view size is not known yet (width or height 0), the request stays pending, nothing changes (no revision bump), and it runs by itself on the first `setViewSize` after the size is known. Each call is a new request; the Fit button and Ctrl+0 call it, and the first layout uses the same pending fit (the flag starts true).
- **Startup order.** A pending fit runs as soon as the view size is known, using the `dpr` the viewport has at that moment, which is 1.0 until the first `setDpr`. The real app lays out first and paints second, so the startup fit is computed with a *guessed* dpr 1. Such a fit is remembered as provisional (`fitGuessed_`, with the zoom it chose in `guessedZoom_`), and the first `setDpr` redoes it at the real scale, provided the zoom and scroll are still what the fit left (the user has not touched the view). Before the fix, a 1000 x 628 view on a 200% display started at zoom 0.549 where an explicit Fit gives 1.0. A `setDocSize` before the first paint is provisional in the same way.

**`void setDocSize(float w, float h)`**
- Inputs: the new page size in document units (greater than 0).
- Details: the page changed size (New, Open): the view fits the new page, exactly like `requestFit()` (scroll resets to 0, the zoom becomes the smaller of 100% and the zoom at which the page fits; a pending fit waits for the view size). It does nothing, and does not bump the revision, when the size is the same as before, so the user's zoom is kept. `AppState::syncViewportToDrawing()` calls it.

**Functions: reports from the canvas**

**`void setViewSize(float w, float h)`**
- Inputs: the canvas's size in logical units; call it from the canvas's layout callback (every relayout, window resizes included).
- Details: if a fit is pending, it runs now (and does nothing yet if `w` or `h` is 0). Otherwise, if the size changed, the scroll is re-clamped and the revision changes; the same size again changes nothing.

**`void setDpr(float dpr)`**
- Inputs: device pixels per logical unit; call it from the paint callback, because the display scale is only known there.
- Details: `dpr` <= 0 is ignored, and so is a repeat of the value already reported. The first report (even 1.0) and every change are applied: the scroll is rescaled by old/new `dpr` so the same document point stays in view (zoom is in device pixels, so the page's logical size changes), a fit that is still pending runs, **and so does a fit that was made at the guessed dpr 1 (only on the first report, and only if the zoom and scroll are unchanged since)**, the scroll is clamped and the revision changes. This is why a window dragged to a monitor with another scale keeps its picture in place: after the first report a change of scale never refits, and the zoom (in device pixels) stays as it was.

**Functions: scrollbars and panning**

**`Thumb verticalThumb(const ViewGeometry& g) const` / `Thumb horizontalThumb(const ViewGeometry& g) const`**
- Inputs: a geometry from `geometry()`.
- Returns: the thumb for that axis: `len` = track² / content, at least `kMinThumbLen` and at most the track; `pos` = scroll / maxScroll x (track − len), or 0 when there is nothing to scroll. The track length is `availH` (vertical) or `availW` (horizontal).
- On a track shorter than `kMinThumbLen` the thumb fills the track. That is computed with `std::clamp(value, kMinThumbLen, track)` whose lower bound is then above its upper bound, which the C++ standard leaves undefined; GCC's library returns the track length (checked), other standard libraries may not.

**`bool pressScrollbar(float x, float y)`**
- Inputs: a canvas-local press position.
- Returns: true if the press landed on a scrollbar and was consumed; false otherwise, so the caller can treat it as a press on the page.
- Details: the vertical bar is the strip `x >= viewW − kScrollbarSize` above the bottom bar (`y < availH`); the horizontal bar is the strip `y >= viewH − kScrollbarSize` left of the right bar (`x < availW`). The small square where both bars meet is not a hit (returns false). A press on the thumb (inclusive of its ends) starts a `VThumb`/`HThumb` drag. A press on the track scrolls one page (`availH` or `availW`) towards the press, clamps, bumps the revision, and starts no drag.

**`void beginPan(float x, float y)`**: starts a `Pan` drag, remembering the press position and the scroll at that moment. The viewport does not know which mouse button started it; the canvas panel tracks that. It does not check whether another drag is active.

**`void dragTo(float x, float y)`**
- Inputs: the current canvas-local pointer position. Does nothing when no drag is active.
- Details: `Pan`: the scroll equals the scroll at the press minus the pointer's movement since the press, so the content follows the pointer. `VThumb`/`HThumb`: the scroll is the scroll at the press plus the pointer's movement along the track, scaled by `maxScroll / (track − thumbLen)` (skipped when that range is 0 or less). The result is clamped to `0..maxX/maxY`, and the revision changes (even if the scroll did not).

**`void endDrag()`**: `drag()` becomes `None`. No revision change.

---

## Core: brush and notice

### `core/brush/brush.hpp`
`Brush` no longer holds a color; `strokeColor(picked)` applies the opacity to the color of the button that draws.

The pen the next stroke uses, the palette and size presets the toolbar offers, and the maths between the sliders and the brush's values.

**Depends on:** `core/color/rgba.hpp`, `<algorithm>`, `<array>`, `<cmath>`, `<cstdint>`. No UI. **Test:** `cases/brush.inc`, `cases/artwork.inc` ("Brush defaults and presets").

**Constants**

| Name | Type | Value | Meaning |
|---|---|---|---|
| `kMinBrushWidth` | `inline constexpr float` | 1 | smallest brush width, document units |
| `kMaxBrushWidth` | `inline constexpr float` | 100 | largest brush width |
| `kMinOpacity` | `inline constexpr float` | 0.05 | smallest opacity (5%); the largest is 1 |
| `kPalette` | `inline constexpr std::array<Rgba8, 10>` | see the table below | the swatches, left to right, all opaque |
| `kBrushSizes` | `inline constexpr std::array<BrushSize, 3>` | `{6, 2}`, `{12, 4}`, `{20, 8}` as `{diameter, width}` | the size buttons: thin, medium, thick |

`kPalette`, in order:

| Index | Color | `Rgba8` |
|---|---|---|
| 0 | near-black | `{20, 20, 20, 255}` |
| 1 | white | `{255, 255, 255, 255}` |
| 2 | red | `{220, 50, 50, 255}` |
| 3 | orange | `{245, 166, 35, 255}` |
| 4 | yellow | `{245, 220, 60, 255}` |
| 5 | green | `{80, 180, 90, 255}` |
| 6 | blue | `{50, 110, 220, 255}` |
| 7 | purple | `{150, 80, 200, 255}` |
| 8 | pink | `{230, 120, 170, 255}` |
| 9 | brown | `{120, 80, 50, 255}` |

**Types**

`struct Brush`

| Field | Type | Default | Meaning |
|---|---|---|---|
| `color` | `Rgba8` | `{20, 20, 20, 255}` (the same value as `kPalette[0]`) | the color the user picked; kept opaque |
| `width` | `float` | 4.0 (the same value as the middle preset) | width of the next stroke in document units, `kMinBrushWidth..kMaxBrushWidth` |
| `opacity` | `float` | 1.0 | opacity of the next stroke, `kMinOpacity..1` |

`struct BrushSize { float diameter; float width; }`: `width` is the stroke width in document units; `diameter` is the size of the dot drawn on its button, in logical units. Field order matters for aggregate initialization: diameter first, then width.

The swatches and size buttons decide which one is "selected" by comparing exactly (`brush.color == color`, `brush.width == width`). So a preset's `width` must be a value that survives that comparison (the integers above do), and the `Brush` defaults are written out as literals rather than read from the tables: if you change a default without changing the matching table entry, nothing will be highlighted at startup. A width set with the slider or the keys is a whole number, so a preset button lights up when the slider lands on its width.

**Functions: Brush**

**`Rgba8 strokeColor() const`**: the color a stroke is stored with: `color` with its alpha multiplied by `opacity`, rounded half up (`opacity` 0.5 gives 128, 0.05 gives 13, 1 gives 255). The pen and the shape tools use it; the eraser does not (it paints `kPageColor`, so it ignores opacity; see known-issues.md).

**`void setWidth(float w)`**: clamps to `kMinBrushWidth..kMaxBrushWidth`.

**`void setOpacity(float o)`**: clamps to `kMinOpacity..1`.

**`void stepWidth(int direction)`**: the `[` and `]` keys. `direction` > 0 grows, < 0 shrinks, 0 changes nothing. The step is 1 below 10, 5 from 10 to 50 and 10 above, and the result lands on a multiple of the step: from 12, up gives 15 and down gives 10; from 10, down gives 9; from 50, down gives 45 and up gives 60. The ends (1 and 100) hold. Going up from 1 and then down again retraces the same stops.

**Functions: sliders** (free functions; a slider position `t` is 0 to 1, and out-of-range input is clamped)

**`float sliderToWidth(float t)` / `float widthToSlider(float width)`**: the size slider is **quadratic** so small sizes get fine control: width = 1 + 99 x t², rounded to a whole number; the inverse is `sqrt((w - 1) / 99)`. Every whole width from 1 to 100 round-trips exactly. The middle of the bar is a small size (about 26).

**`float sliderToOpacity(float t)` / `float opacityToSlider(float opacity)`**: linear from 5% to 100%, rounded to a whole percent. Every whole percent from 5 to 100 round-trips.

### `core/notice/notice.hpp`
A short message (open/save results) that disappears by itself. It has no timer and no fade: whoever shows it asks `current()` every frame, and the text is simply gone once it has expired.

**Depends on:** `<chrono>`, `<string>`, `<utility>`. No UI. **Test:** `cases/state.inc` ("Notice shows text until it expires").

**Types**

`class Notice`: private state is the text and an expiry time on `std::chrono::steady_clock` (monotonic: it is not affected by clock changes). A new `Notice` shows nothing. Not thread-safe.

**Functions**

**`void set(std::string text, std::chrono::seconds ttl = std::chrono::seconds(4))`**: replaces the message and restarts the expiry, `ttl` from now. A `ttl` of 0 (or less) expires it immediately. Setting an empty string clears it.

**`std::string current() const`**: the message while it is fresh (now is before the expiry), otherwise an empty string (also empty if the text itself is empty). It returns a copy.

---

## Core: ports (image codec and clipboard)

`core/` and `io/` cannot include liteui, but liteui owns the PNG/JPEG codecs and the system clipboard. These headers declare what the program needs as interfaces (the "ports"); `App` installs the liteui implementations (`ui/platform/`) into `AppState::ports` and the unit tests install fakes (`cases/ports.inc`). Each port ships with a null object that refuses everything, which is what `Ports` holds until something is installed.

### `core/image/raster_image.hpp`
`struct RasterImage { int width; int height; std::vector<uint8_t> rgba; }`: a picture at the edge of a port: RGBA8, straight alpha, rows top to bottom, no padding. `valid()` is true when both sizes are positive and `rgba.size()` is exactly `width * height * 4`. `Bitmap` is the document's own store; this is only the exchange shape. **Depends on:** `<cstdint>`, `<vector>`. No UI. **Test:** `cases/ports.inc`.

### `core/image/image_color.hpp`
`imgcolor::Rgb` (r, g, b bytes) and `imgcolor::overWhite(c, a)` (a channel with alpha laid over the white page, D5), shared by the picture formats. `bmp::Rgb` and `bmp::overWhite` are aliases of them. No dependencies.

### `core/image/bmp_format.hpp`
What the BMP reader and writer share, in `namespace bmp`: `kMaxPixels` (2^26, 8192 x 8192: a header that claims more is refused before anything is allocated), `enum class Depth { Mono1, Color4, Color8, True24 }`, `looksLikeBmp(bytes)` (starts with `BM`), the little-endian helpers `le16`, `le32`, `put16`, `put32`, `rowStride(width, bpp)` (bytes per row, padded to 4) and the fixed palettes: `kWindows16` with `nearestWindows16(r, g, b)` (16 colors, nearest by squared distance), and the 256-color 3-3-2 cube `rgb332Entry(i)` / `rgb332Index(r, g, b)` (rounded, so white and black stay exact). `overWhite(c, a)` lays a channel with alpha over the white page. Pure. **Test:** `cases/bmp.inc`.

### `core/image/bmp_encode.hpp`
**`bool bmp::encode(const RasterImage&, Depth, std::vector<uint8_t>& out, std::string& error)`**: writes a BMP like Paint's save types: monochrome (luminance 128 and up is white), 16 colors, 256 colors (the 3-3-2 cube) and 24 bits. Plain 40-byte header, no compression, rows bottom to top, padded to 4. The palettes are fixed and nothing is dithered, so the bytes are a function of the picture. Transparent pixels go over white. False with a reason (and `out` untouched) for an empty picture or a file past 4 GB. **Test:** `cases/bmp.inc`.

### `core/image/bmp_decode.hpp`
**`std::optional<RasterImage> bmp::decode(std::span<const uint8_t>, std::string& error)`**: reads 1, 4 and 8 bits with a palette, 16, 24 and 32 bits, bottom-up and top-down, the old 12-byte header and the 40, 52, 56, 108 and 124-byte ones, and the bit-field masks of 16 and 32-bit files (5-5-5 by default). Refused with a reason: RLE and embedded JPEG/PNG compression, other depths, bad masks, a palette index past the palette, and any file that does not hold every byte its header promises. **All or nothing**: the headers are checked and the whole pixel area is proven to be in the file before memory is made, so a lying header cannot ask for more than the file and `kMaxPixels` allow, and nothing reads past the input. Alpha only when an alpha mask is given (the fourth byte of a plain 32-bit file is padding), and an alpha that is zero everywhere is taken as opaque. **Test:** `cases/bmp.inc` (`[bmp][robust]`: every shorter file, thousands of corrupted ones, hostile headers).

### `core/image/gif_lzw.hpp`
`namespace gif`, the LZW coding inside a GIF. **`std::vector<uint8_t> lzwEncode(span<const uint8_t> pixels, int minSize)`**: the LZW bytes (not yet cut into sub-blocks) for palette indices below `1 << minSize` (2 to 8): clear code, variable-width codes of `minSize + 1` up to 12 bits packed least significant bit first, a table reset when it fills, end code. Deterministic, and for the GIF89a specification's own sample it makes the very bytes the specification lists. **`bool lzwDecode(span<const uint8_t> data, int minSize, size_t total, vector<uint8_t>& out, string& error)`**: exactly `total` indices, or false with a reason and `out` empty: a first code that is not an index, a code past the next free one, a bad code size, data that ends early. A missing end code is accepted once `total` pixels are made, and pixels past `total` are ignored. **Bombs:** a code makes at most 4096 pixels, so `total` above `(data bits / (minSize + 1) + 1) * 4096` is refused as cut off **before anything is allocated**. The header comment states the code-width rule (the writer widens when the entry it just added is the first that no longer fits; the reader a code later, when its next free index reaches the limit; and the writer applies the reader's test once more before the end code). Pure. **Test:** `cases/gif.inc` (`[gif][lzw]`).

### `core/image/gif_quantize.hpp`
**`gif::Quantized quantize(const RasterImage&, int maxColors = 256)`** (`palette` of 1 to `maxColors` colours, `indices` one per pixel): a picture with no more colours than that gets exactly its own colours (in order of first appearance); otherwise median cut: the colours counted in 32768 bins (5 bits a channel), the box with most pixels split along its widest channel at the middle of its pixels until there are `maxColors` boxes (or no box has two bins), each box one colour (the average of its pixels). No dithering (D15). Transparent pixels go over white first. Deterministic. Measured: a 256 x 256 gradient has a mean error of 3.6 and a worst of 8 per channel. Pure. **Test:** `cases/gif.inc` (`[gif][quantize]`).

### `core/image/gif_encode.hpp`
**`bool gif::encode(const RasterImage&, std::vector<uint8_t>& out, std::string& error)`**: one frame, GIF89a, a global colour table of 2 to 256 entries (a power of two, padded with black), the picture as one frame over the whole screen with no transparency and no interlacing, data in sub-blocks of 255 bytes, trailer. False with a reason (and `out` untouched) for an empty picture or one over 65535 pixels a side. 8192 x 8192 takes about 1 s. **Test:** `cases/gif.inc` (`[gif]`).

### `core/image/gif_decode.hpp`
**`std::optional<RasterImage> gif::decode(std::span<const uint8_t>, std::string& error)`**: the **first picture** of a GIF87a or GIF89a, with a global or local colour table, interlaced or not, and its transparent colour (alpha 0; everything the frame does not cover is alpha 0 too, and opening paints that over the white page). Extensions are skipped, later frames are ignored. The result is the logical screen's size, or larger if the frame reaches past it. **All or nothing:** the picture data must be complete and valid, every index must be in the palette, and the pixel limit (`bmp::kMaxPixels`) and the LZW bomb check come before any big allocation. A file without the trailer after a complete picture is accepted. 8192 x 8192 takes about 0.4 s. **Test:** `cases/gif.inc` (`[gif][robust]`: every shorter file, thousands of corrupted ones, hostile headers).

### `core/image/tiff_format.hpp`
`namespace tiff`: what the reader and writer share. `looksLikeTiff(bytes)` (`II*\0` or `MM\0*`, and the BigTIFF versions, so they can be named and refused), the tag numbers we use (`enum Tag`), `struct Reader` (16 and 32-bit numbers in the file's byte order; the caller has checked the bounds), and the directory: **`readIfd(reader, ifdAt, entries)`** reads the entries of one image file directory (false when the directory does not fit in the file) and **keeps out any entry whose values are not inside the file**, so a later lookup cannot read them; `find(entries, tag)`; **`values(reader, entry, out)`** reads a byte, short or long entry's numbers (false for other types). Nothing is allocated from what an entry claims before its bytes are proven to be in the file. Pure. **Test:** `cases/tiff.inc`.

### `core/image/tiff_encode.hpp`
**`bool tiff::encode(const RasterImage&, std::vector<uint8_t>& out, std::string& error)`**: baseline TIFF, little-endian, uncompressed **24-bit RGB**, one IFD of 12 entries in tag order (width, length, bits per sample, compression, photometric, strip offsets, samples per pixel, rows per strip, strip byte counts, the two resolutions at 72 dpi, resolution unit), the pixels in strips of about 64 KB (at least one row), data on a word boundary. Transparent pixels go over white (D5). False with a reason (and `out` untouched) for an empty picture or a file past 4 GB. 8192 x 8192 (a 201 MB file) takes about 0.3 s. **Test:** `cases/tiff.inc` (`[tiff]`).

### `core/image/tiff_decode.hpp`
**`std::optional<RasterImage> tiff::decode(std::span<const uint8_t>, std::string& error)`**: the first IFD of a baseline, **uncompressed** TIFF in either byte order. Reads RGB (8 or 16 bits a sample, the high byte kept), grey (1, 2, 4, 8, 16 bits; black-is-zero or white-is-zero), palette (1, 2, 4, 8 bits with the colour map), an **alpha channel** when ExtraSamples says so (associated alpha is undone, so the result is straight alpha), strips of any height in any order in the file, and **Orientation 1 to 8** (5 to 8 turn the picture). Refused, each with its own message: compression, tiles, separate colour planes, BigTIFF, CMYK / YCbCr / Lab, signed and floating-point samples, FillOrder 2, samples of different sizes, a missing or wrong colour map. **All or nothing:** every strip is proven to be inside the file before any pixel memory is made, and no table is sized from the header, so a header cannot ask for more than the file holds (uncompressed data cannot be a decompression bomb: what it claims must be there) and the pixel limit (`bmp::kMaxPixels`) allows. 8192 x 8192 takes about 0.7 s. **Test:** `cases/tiff.inc` (`[tiff][robust]`: every shorter file, thousands of corrupted ones, hostile directories).

### `core/image/builtin_formats_codec.hpp`
`class BuiltinFormatsCodec : ImageCodec`, built on another codec (`explicit BuiltinFormatsCodec(const ImageCodec& base)`; `base` must outlive it): the formats LitePaint reads and writes itself, in front of the platform's PNG/JPEG codec. `decode` sends a file that starts with `BM` to `bmp::decode`, one that starts with `GIF87a` or `GIF89a` to `gif::decode`, a TIFF (either byte order) to `tiff::decode` and everything else to `base`; `encode` writes the four BMP formats, Gif and Tiff itself and passes Png and Jpeg (with the quality) to `base`. `App` installs it over `LiteuiImageCodec`. **Test:** `cases/bmp.inc` (`[bmp][codec]`) `cases/gif.inc` (`[gif][codec]`) and `cases/tiff.inc` (`[tiff][codec]`), with the fake codec as `base`.

### `core/image/save_settings.hpp`
`struct SaveSettings`: how a picture is written when the file name alone does not say. `jpegQuality` (default 90) and `bmpFormat` (default `Bmp24`; one of the four BMP types). `quality()` is always 1 to 100 whatever was stored, `bmp()` always a BMP format, `resolve(formatByName)` gives a BMP name the chosen type and leaves every other format alone. `bmpTypeName(format)` ("24-bit", "256 colors", "16 colors", "Monochrome") and the quality slider's mapping `qualityToSlider` / `sliderToQuality` (exact round trip for 1 to 100; any float, NaN included, gives a valid quality). Remembered for the session in `UiState::saveSettings`. Pure. **Test:** `cases/save_as.inc` (`[saveas][settings]`).

### `core/image/image_codec.hpp`
`enum class ImageFormat { Png, Jpeg, Bmp1, Bmp4, Bmp8, Bmp24, Gif, Tiff }` (the four BMP values are Paint's Save As depths; `isBmp(format)`) and `class ImageCodec`, the port for file bytes <-> picture. Bytes, not paths: `io/` reads and writes the file, the codec converts.
- `std::optional<RasterImage> decode(std::span<const uint8_t> bytes, std::string& error) const`: the format comes from the bytes, never a file name. `nullopt` plus a reason in `error` on failure; `error` cleared on success.
- `bool encode(const RasterImage&, ImageFormat, int jpegQuality, std::vector<uint8_t>& out, std::string& error) const`: replaces `out`; `jpegQuality` (1 to 100) is used for Jpeg only; false plus a reason on failure, `out` untouched.

`class NullImageCodec`: refuses both with "No image codec is installed". May be slow: call it from a worker for a big picture. **Depends on:** `core/image/raster_image.hpp`, `<span>`, `<optional>`, `<string>`, `<vector>`. No UI. **Test:** `cases/ports.inc`.

### `core/clipboard/clipboard_port.hpp`
`enum class ClipboardStore { Failed, ProcessOnly, System }`: where a copy went (`ProcessOnly`: the operating system refused it, for instance Wayland without focus, so only a paste inside this program will find it; the UI should say so) and `class ClipboardPort`: `hasImage()` (may start a helper process on Linux: ask on demand), `getImage()`, `setImage(const RasterImage&)` (`Failed` for an invalid image), `getText()` (UTF-8, LF; "" when none), `setText(utf8)`. UI thread only. `class NullClipboard` holds nothing and stores nothing. **Depends on:** `core/image/raster_image.hpp`. No UI. **Test:** `cases/ports.inc`.

## Core: tools

A tool is an object that turns pointer events into changes of the document. The canvas converts each event to document units, builds a `ToolContext` for it and calls the tool; the tool changes the picture only inside an edit of the `Artwork`, through a `Painter`. Tools may keep state between events (a shape tool's painter, the pen's path smoother), so `AppState` holds one instance of each in a `ToolSet`.

### `core/tools/pointer.hpp`
Plain descriptions of input: `PointerButton`, `PointerMods`, `PointerInfo` (moved here from `tool.hpp`), and `ToolKey` / `ToolKeyEvent` (Escape, Enter, Backspace, Delete). `slotFor(button)` is Paint's rule (right button: Color 2, anything else: Color 1); `colorFor(colors, button)` and `otherColorFor(colors, button)` return the colors. **Depends on:** `core/color/color_state.hpp`. No UI. **Test:** `cases/colors.inc`.

### `core/tools/overlay.hpp`
What a tool wants drawn over the picture without changing it, in document units: `OverlayItem` (`DashedRect`, `Line`, `Handle`) collected in a `ToolOverlay` (`dashedRect`, `line`, `handle`, `empty`). **No tool emits one yet and the canvas does not paint it yet**; the first user adds the painting and its damage. **Test:** `cases/tool_lifecycle.inc`.

### `core/tools/tool.hpp`
The tool interface and the small types it speaks, with no liteui types. `ToolContext` also carries `transparentBack` (the user's switch, D19) and `blank()`: what a lifted selection, a crop outside a loop or an eraser leaves, which is `altColor` (Color 2) or, with the switch on, a transparent pixel.

**Tool API v2** : `activate(ctx)`, `deactivate(ctx)` (commit or drop pending work; runs before the next tool's `activate`), `onKey(ctx, ToolKeyEvent)` (true when used), `onDoubleClick(ctx, pos, info)`, `cursor()` (`ToolCursor`: `Crosshair`, `Grab`, `Arrow`), `overlay(ctx, ToolOverlay&)`. `ToolContext` gained `color` and `altColor`: the colors of the button that started the gesture. `ToolId` now runs Pen, Pencil, Eraser, Fill, Picker, Magnifier, Line, Rect, Ellipse, Hand. A tool cannot change the colors, the zoom or the selected tool (they are not the document's), so `ToolContext::requests` (a `ToolRequests*`, null in a bare context) is where it leaves a request: `pickColor` (`ColorPick`: slot and color), `zoom` (`ZoomRequest`: document point and in/out) and `backToPreviousTool`. `AppState::applyToolRequests()` carries them out after each event. Not done yet: a `ToolOptions` block and `deactivate` on New/Open.

**Depends on:** `core/brush/brush.hpp`, `core/tools/pointer.hpp`, `core/tools/overlay.hpp`, `core/document/artwork.hpp`, `core/geometry/point.hpp`, `<array>`, `<cstddef>`, `<cstdint>`. No UI. **Test:** `cases/tools.inc`.

**Constants**

| Name | Type | Value | Meaning |
|---|---|---|---|
| `kToolCount` | `inline constexpr std::size_t` | `static_cast<size_t>(ToolId::Count)` (6 today) | how many tools there are |
| `kAllTools` | `inline constexpr std::array<ToolId, kToolCount>` | built from `ToolId`, in enum order | every tool in toolbox order; the tool strip and the shortcuts loop over it. Not a hand-written list, so it cannot disagree with the enum |

**Types**

`enum class ToolId { Pen, Eraser, Line, Rect, Ellipse, Hand, Count }`. **The order is the toolbox order** (the tool strip, `kToolInfos` and `kToolIcons` all follow it). `Count` is not a tool: it is how many there are. Add a new tool before it.

`enum class PointerButton { None, Left, Middle, Right }`: which button started the gesture (`ui/` converts from liteui's).

`struct PointerMods { bool shift = false, ctrl = false, alt = false; }`.

`struct PointerInfo`: everything else a tool may want to know about one event.

| Field | Type | Default | Meaning |
|---|---|---|---|
| `button` | `PointerButton` | `Left` | the button |
| `pressure` | `float` | 0.5 | 0..1; 0.5 for a mouse. Nothing reads it yet. For a pen, `CanvasGesture::move` gives every coalesced sample its own pressure; a mouse or finger keeps the event's |
| `mods` | `PointerMods` | none held | modifier keys at this event |
| `pointerId` | `uint32_t` | 1 | which pointer (finger, pen, mouse) |

`struct ToolContext { Artwork& art; const Brush& brush; float pxScale; bool smoothEdges = false; }`: what a tool may touch. Built by the caller **for each event**, so the values are current (`pxScale` changes with zoom; it is `Viewport::pxScale()`, logical units per document unit; `smoothEdges` is `ToolState::smoothEdges`, read by the eraser and the shapes).

`class Tool` (abstract; all positions are in document units; a pixel is one unit). A tool paints only inside an **edit** of the `Artwork` (`beginEdit()` at the press, `commitEdit()` when the gesture ends: one undo step) and only through a `Painter` (architecture rule 12). A gesture is `pointerDown`, any number of `pointerMove`, then exactly one of `pointerUp` (the pointer was released) or `cancel` (the gesture was abandoned, for example the OS took the pointer). The caller sends moves only while a gesture is active, and routes the whole gesture to the tool that got `pointerDown`.

| Member | Meaning |
|---|---|
| `virtual void pointerDown(ToolContext&, Point docPos, const PointerInfo&) = 0` | the gesture starts |
| `virtual void pointerMove(ToolContext&, Point docPos, const PointerInfo&) = 0` | the pointer moved during the gesture (coalesced samples arrive as separate calls) |
| `virtual void pointerUp(ToolContext&, Point docPos, const PointerInfo&) = 0` | the pointer was released |
| `virtual void cancel(ToolContext&) = 0` | the gesture was abandoned |
| `virtual bool pansView() const` (false) | a left drag with this tool moves the view instead of reaching the tool. Only the Hand tool; the canvas does the panning, and such a tool never receives pointer events |
| `virtual bool usesColor() const` (true) | the tool paints with the brush's color. False for the eraser and the Hand tool, so they do not count as a color the user drew with |

There is no preview any more: a shape being dragged is painted on the picture itself (see `shape_tool.hpp`). Adds an overlay for what is not pixels (a selection's border).

The name and the letter of each tool are in the registry (`toolName`, `toolKey`: see `core/tools/tool_registry.hpp`).

### `core/tools/freehand_tool.hpp`
What the pen and the eraser share. **`kPenMinSpacing`** = 1.5: points closer than this to the previous point of a stroke are dropped; in **logical (screen) units**, so the density looks the same at any zoom (divided by `ctx.pxScale`).

**`class FreehandTool : public Tool`**: a gesture is ONE edit and ONE stroke painted by ONE `Painter`. `pointerDown` closes any edit left open, `beginEdit()`, makes the painter with `paintColor()` (the brush as it is at the press: color with opacity, width, the smoothing flag), and calls `begin` (a click leaves a dot). `pointerMove` does nothing when the edit was closed behind its back (Clear, New: the painter is no longer `alive()`), drops points closer than the spacing, and calls `extend(painter, from, to)`. `pointerUp` and `cancel` both call `end` and `commitEdit()` (**a cancelled stroke keeps what was drawn**). Derived tools write `paintColor`, `smoothEdges`, `begin`, `extend` and optionally `end`. **Depends on:** `core/document/painter.hpp`, `core/tools/tool.hpp`. **Test:** `cases/tools.inc`.

### `core/tools/pen_tool.hpp`
Freehand drawing in the brush's `strokeColor()` (color with opacity), width and a round tip, **as they are at press time**. **Always smooth**: the points the pointer gave go through a `PathSmoother` (the midpoint curves of `core/geometry/smoothing.hpp`) and each piece is drawn by `raster::CapsulePath` as anti-aliased round-ended lines, so a stroke has no seams and a translucent stroke is one coat where it crosses itself. A click leaves a dot of the brush width. The end of the stroke on screen is about half a segment behind the pointer until the release (the smoother needs the point after a vertex). **Depends on:** `core/geometry/smoothing.hpp`, `core/raster/lines.hpp`, `core/tools/freehand_tool.hpp`. No UI. **Test:** `cases/tools.inc` (`[pen]`), `cases/golden.inc`.

**Types:** `class PenTool : public FreehandTool`.

### `core/tools/eraser_tool.hpp`
Paint's eraser. The **left button paints Color 2** (always opaque: **the opacity setting is ignored**) with the brush's width and a round tip (erasing is painting). **With `ctx.transparentBack` (D19) the same strokes run the Painter in `PaintMode::Erase`** and take the picture's alpha away instead (soft where smooth edges are on); the color eraser then erases only the Color 1 pixels to transparent. The mode is read once, at the press. The **right button is the color eraser**: it replaces only the pixels that are exactly Color 1 with Color 2 and leaves every other pixel alone (always hard-edged, and a no-op when the two colors are equal). The press reads the button from `PointerInfo`; the context's colors are already the button's (`color`, `altColor`), so the tool never looks at `ColorState`. Edges are hard pixels (a round `Stamp` pressed along a Bresenham line) unless `ctx.smoothEdges` is on, which uses anti-aliased capsules instead. `usesColor()` is false. **Depends on:** `core/raster/lines.hpp`, `core/raster/stamp.hpp`, `core/tools/freehand_tool.hpp`. No UI. **Test:** `cases/tools.inc` (`[eraser]`), `cases/brush.inc`, `cases/golden.inc`.

**Types:** `class EraserTool final : public FreehandTool` (overrides `pointerDown` to pick its mode, then calls the base). Note: a hard eraser of exactly the width of a soft pen stroke leaves a faint rim (known-issues.md).

### `core/tools/pencil_tool.hpp`
Paint's Pencil: one pixel wide, hard-edged, fully opaque, in the color of the button that draws (Color 1 left, Color 2 right). Brush size, opacity and the smoothing flag do not apply: the line is exactly a Bresenham line (`raster::stampLine` with a 1 x 1 square stamp). **Shift held at the press** draws a straight line from the press point to the pointer, snapped to 45 degrees (`shape::constrainLine`) and redrawn on every move (`Painter::restoreAll`); otherwise the gesture is freehand. One gesture is one edit and one undo step; a click leaves one pixel; a cancel keeps what was drawn. **Depends on:** `core/raster/lines.hpp`, `core/raster/stamp.hpp`, `core/tools/shape_geometry.hpp`, `core/tools/tool.hpp`. No UI. **Test:** `cases/basic_tools.inc` (`[pencil]`).

**Types:** `class PencilTool final : public Tool`.

### `core/tools/fill_tool.hpp`
Paint's "Fill with color": a click floods the contiguous (4-connected) region of exactly the clicked pixel's color with Color 1 (left) or Color 2 (right), fully opaque. A click outside the picture, or on a region that already has the fill color, is **no edit at all** (no undo step, the revision does not move, the redo steps are kept). The whole job happens at the press, in one edit (one undo step), on the UI thread; Moves big fills to a worker. **Depends on:** `core/raster/flood_fill.hpp`, `core/document/painter.hpp`, `core/tools/tool.hpp`. No UI. **Test:** `cases/basic_tools.inc` (`[fill]`).

**Types:** `class FillTool final : public Tool`.

### `core/tools/picker_tool.hpp`
Paint's "Pick color": while the button is down the pixel under the pointer is the new Color 1 (left) or Color 2 (right), and on release the tool used before comes back. A transparent pixel (alpha 0) has no color: it picks nothing and says so in a notice; a translucent one gives its color, opaque (D19). It changes no pixels: it leaves `ToolRequests::pickColor` (live on press, move and release) and `backToPreviousTool` (release only) in the context. The middle button and a point outside the picture do nothing. `usesColor()` is false. **Depends on:** `core/tools/tool.hpp`, `core/raster/lines.hpp` (`pixelOf`). No UI. **Test:** `cases/basic_tools.inc` (`[picker]`).

**Types:** `class PickerTool final : public Tool`.

### `core/tools/magnifier_tool.hpp`
Paint's Magnifier: a left click asks to zoom in one step about the point, a right click to zoom out (`ToolRequests::zoom`; the steps are `core/viewport/zoom_steps.hpp`). The zoom is the view's, so the tool only asks. `usesColor()` is false. **Depends on:** `core/tools/tool.hpp`. No UI. **Test:** `cases/basic_tools.inc` (`[magnifier]`).

**Types:** `class MagnifierTool final : public Tool`.

### `core/tools/hand_tool.hpp`
The Hand tool: a left-button drag pans the view. Panning changes the view, not the document, and the canvas already pans with the middle and right buttons, so the canvas does it. This tool only says so through `pansView()` (true) and does nothing if it is ever sent an event. `usesColor()` is false.

**Depends on:** `core/tools/tool.hpp`. No UI. **Test:** `cases/tools.inc`.

**Types:** `class HandTool final : public Tool`.

### `core/tools/shape_geometry.hpp`
Pure geometry for the shape tools, in document units, in `namespace shape`.

**Depends on:** `core/geometry/point.hpp`, `<algorithm>`, `<cmath>`, `<vector>`. No UI. **Test:** `cases/shapes.inc`.

**Constants:** `shape::kEllipseSegments` (`inline constexpr int`) = 64: an ellipse is a closed polyline of this many segments.

**Types:** `struct shape::Box { float x0, y0, x1, y1; float w() const; float h() const; }`: an axis-aligned box with `x0 <= x1` and `y0 <= y1`.

**Functions**

**`Point constrainLine(Point a, Point b)`**: snaps the direction a to b to the nearest multiple of 45 degrees, keeping the length. `a == b` gives `b`. The eight directions are exact (a table, not `cos`/`sin`), so a horizontal or vertical result has exactly 0 in the other coordinate.

**`Box makeBox(Point a, Point b, bool square, bool fromCenter)`**: the box for a drag from `a` to `b`. `square`: both sides become the longer side of the drag, toward `b`. `fromCenter`: `a` is the center and `b` a corner, so the box grows both ways. Dragging in any direction gives a normalized box.

**`std::vector<Point> rectPoints(const Box& b)`**: a closed outline of 5 points (top-left, top-right, bottom-right, bottom-left, top-left again).

**`std::vector<Point> ellipsePoints(const Box& b)`**: the ellipse inscribed in the box as `kEllipseSegments + 1` points, starting at the rightmost point and going clockwise on screen; the last point is exactly the first.

### `core/tools/shape_tool.hpp`
The base of the line, rectangle and ellipse tools. **The shape is painted on the picture while the pointer is down**, inside one edit: each move takes the shape off again (`Painter::restoreAll` puts back the pixels it covered) and paints the new one, so what is on screen is exactly what a release will keep and nothing else has to repaint. The release paints the final shape and commits: **one undo step**. A cancel (`abortEdit`) puts every pixel back. A gesture that painted nothing (a click, a drag too small) is not an edit: no step, the revision and the redo steps stay.

**Depends on:** `core/document/painter.hpp`, `core/raster/lines.hpp`, `core/raster/stamp.hpp`, `core/tools/tool.hpp`. No UI. **Test:** `cases/shapes.inc`, `cases/brush.inc`, `cases/golden.inc`.

**Constants:** `kShapeMinDrag` (`inline constexpr float`) = 3: a drag shorter than this, in **screen units**, makes no shape.

**Types:** `struct ShapeStyle { float width; bool smooth; raster::Stamp stamp; }` (the brush at the press, and the round tip for hard lines). `class ShapeTool : public Tool`. Modifiers are read from **every** event (Shift constrains, Alt draws from the center); the release event's decide the final shape. Events without a press are ignored, and a shape does nothing once its edit was closed (Clear, New).
- Protected, pure virtual: `bool paintShape(Painter&, const ShapeStyle&, Point start, Point end, const PointerMods&, float minDist) const`: paints the shape of a drag and returns true, or paints nothing and returns false when it is too small (`minDist` in document units, `kShapeMinDrag / pxScale`).

### `core/tools/line_tool.hpp`, `core/tools/box_shape_tool.hpp`
**Depends on:** `core/raster/shape_raster.hpp`, `core/raster/polygon.hpp`, `core/shapes/shape_catalog.hpp`, `core/tools/shape_geometry.hpp`, `core/tools/shape_tool.hpp`. No UI. **Test:** `cases/shapes.inc`, `cases/shape_catalog.inc`, `cases/golden.inc`.

`LineTool`: a stamp along a Bresenham line, or one `capsule` when smooth; Shift snaps to 45 degrees, Alt makes the press point the middle.

`BoxShapeTool`: every box shape of the catalog. `ToolContext::shapes` (read at the press) says which, and whether it has an outline (the pressing button's color) and a fill (the other color). Shift makes the box square, Alt draws from the center; a flat drag draws nothing. Rectangle and Oval use `shape_raster.hpp`; the rest are polygons. Smooth Edges softens outlines only. It also defines `shape::pixelBox` and `shape::smoothOutline`.

`ShapeTool` keeps two painters, fill then outline, and restores them on every move. Subclasses override `paintShape` (outline) and, if they have an inside, `paintInside`.

### `core/shapes/shape_kind.hpp`, `shape_paths.hpp`, `shape_catalog.hpp`
`ShapeKind`, its names and `ShapeOptions`; each outline as one closed contour of lines and cubic Beziers on a 0..1000 box; `shapes::outline(kind, pixelBox)` flattens one into whole-pixel corners, in integers only. The rounded rectangle is built for the box so its corner radius (at most 20 px) does not stretch. No UI. **Test:** `cases/shape_catalog.inc`.

### `core/raster/polygon.hpp`
`raster::Vertex`, `strokePolygon` (stamps every edge) and `fillPolygon` (scanline, non-zero rule, exact fraction crossings, half-open rows). No UI. **Test:** `cases/shape_catalog.inc`.

### `ui/widgets/shape_icon.hpp`
`drawShapeIcon(ctx, kind, w, h)`: a shape's glyph, drawn from its catalog outline. Needs UI.

### `core/tools/tool_registry.hpp`
Everything the app knows about each tool, in one table. To add a tool: write the class, add its id to `ToolId` (before `Count`), and add **one row** here, in the same order. The ribbon needs its icon row (`kToolIcons` in `ui/widgets/tool_icon_table.hpp`). The compiler stops you if a row or an icon is missing or out of order, or a letter is reused.

**Depends on:** every concrete tool header (`pen_tool.hpp`, `pencil_tool.hpp`, `eraser_tool.hpp`, `fill_tool.hpp`, `picker_tool.hpp`, `magnifier_tool.hpp`, `hand_tool.hpp`, `line_tool.hpp`, `box_shape_tool.hpp`), `core/tools/tool.hpp`; std: `<array>`, `<cstddef>`, `<memory>`. No UI. **Test:** `cases/tools.inc` (the `registry` cases).

**Types**

`struct ToolInfo`

| Field | Type | Meaning |
|---|---|---|
| `id` | `ToolId` | which tool this row is; must equal the row's position |
| `name` | `const char*` | the tool's name in the tooltip (not empty) |
| `key` | `char` | the letter that selects it: upper case `A` to `Z`, no modifier, unique among tools |
| `make` | `std::unique_ptr<Tool> (*)()` | makes the one instance the `ToolSet` keeps; use `makeTool<T>` |

`template <class T> std::unique_ptr<Tool> makeTool()`: `std::make_unique<T>()`.

**Constants**

| Name | Type | Meaning |
|---|---|---|
| `kToolInfos` | `inline constexpr std::array<ToolInfo, kToolCount>` | one row per tool, in `ToolId` order: Pen `B`, Pencil `P`, Eraser `E`, Fill with color `F`, Pick color `I`, Magnifier `M`, Line `L`, Rectangle `R`, Ellipse `O`, Hand `H` |

Three `static_assert`s run at include time: the rows are in `ToolId` order and complete (too few rows leaves a hole that fails this; too many is a compile error of its own), every row has a name, and the letters are distinct capitals. (A missing `make` is caught by a test: GCC cannot compare a function pointer with null at compile time under `-fsanitize=undefined`.)

**Functions**

**`const char* toolName(ToolId id)`**: the row's `name`, or `""` for a value that is not a tool (`ToolId::Count`).

**`char toolKey(ToolId id)`**: the row's `key`, or `'\0'` for a value that is not a tool.

### `core/tools/tool_set.hpp`
One instance of every tool, made from the rows of `kToolInfos`, so a tool's state (its painter, a path smoother) lives as long as the app, not per gesture.

**Depends on:** `core/tools/tool.hpp`, `core/tools/tool_registry.hpp`; std: `<array>`, `<cstddef>`, `<memory>`. No UI. **Test:** `cases/tools.inc`, `cases/shapes.inc`.

**Types:** `class ToolSet`. Move-only. The tools are on the heap, so a `Tool&` stays valid when the `ToolSet` is moved. A moved-from `ToolSet` must not be used.

**Functions**

**`ToolSet()`**: calls each row's `make`.

**`Tool& get(ToolId id)`**: the tool for `id`. Every id has its own distinct object, the same one on every call. A value that is not a tool (`ToolId::Count`) gives the pen.



---

## Text

| File | Holds |
|---|---|
| `core/text/text_options.hpp` | `TextOptions` (font, size, styles, opaque) and the size presets |
| `core/text/text_engine.hpp` | the `TextEngine` / `TextShape` port and its null object |
| `core/text/text_editor.hpp` | `TextEditor`: the typed text, caret, selection, its own undo |
| `core/text/text_key.hpp` | the editing keys |
| `core/tools/text_tool.hpp` | the Text tool: pointer and keys |
| `core/tools/text_session.hpp` | the open box: text, composing text, drawing, commit |
| `core/tools/text_box.hpp`, `text_preview.hpp`, `text_overlay.hpp`, `text_tool_keys.hpp` | box geometry; the preview pixels; caret and handles; what each key does |
| `state/tool_actions.hpp` | the half of `AppState` that drives tools and text entry |
| `ui/platform/liteui_text_engine.hpp` | the port on `liteui_text::TextLayout` |
| `ui/text_input.hpp` | keeps keys for an open text box (but never F1 to F12, which type nothing) |
| `ui/panels/ribbon_text.hpp`, `ui/widgets/text_menus.hpp` | the Text tab; the font and size lists |

## IO

### `io/file_name.hpp`
**Depends on:** `<string>`. No UI. **Test:** `cases/litepaint_import.inc` ("baseName handles both separators").

**Functions**

**`inline std::string baseName(const std::string& path)`**
- Input: any string; it need not be a real path.
- Returns: the part after the last `/` or `\`, or the whole string if there is no separator; empty if the path ends with a separator.
- Details: both separators are accepted on every platform, so a Windows path is handled on Linux and the reverse. It looks at the text only and never touches the filesystem. A colon is not a separator, so `C:pic.litepaint` is returned whole.

**`inline std::string folderOf(const std::string& path)`**
- Input: any string; it need not be a real path.
- Returns: the folder part without its last separator (`C:\a\b\pic.png` gives `C:\a\b`, `/a/pic.png` gives `/a`). A root keeps its separator (`/pic.png` gives `/`, `C:\pic.png` gives `C:\`); a bare name has no folder and gives an empty string; `/a/b/` gives `/a/b`.
- Details: text only, both separators on every platform, like `baseName`. Used by `AppState::noteRecent` for the last folder. **Test:** `cases/settings_file.inc` (`folderOf`).

### `io/atomic_file.hpp`
`namespace fileio`: writing a file so that a failed or interrupted save never leaves a half-written file where the old one was. `writeAtomically(path, writeTo)` writes to `<path>.tmp` through `writeTo(std::ostream&)` and renames it over `path` only when everything was written; false (and the `.tmp` removed, the old file untouched) otherwise. `writeBytesAtomically(path, bytes)`. **Depends on:** std only. **Test:** `cases/image_file.inc`.

### `io/file_types.hpp`
The file types the Open and Save dialogs list, as plain `FileType { name, pattern }`: `saveFileTypes()` (the "Save as type" list: PNG, JPEG, Bitmap, GIF, TIFF; the first is the default), `openFileTypes()` ("All pictures" first, then each type, then "Old LitePaint files"), and `kDefaultSaveExtension` ("png"). `ui/save_flow.hpp` turns them into the picker's filters. A test checks them against what `imagefile` really reads and writes, so a new format cannot be added without being listed. Pure. **Test:** `cases/save_as.inc` (`[saveas][filetypes]`).

### `io/recent_files_file.hpp`
`namespace recentfile`: the OLD recent-files list on disk (`recent.txt`). Since the list lives in the settings file (`io/settings_file.hpp`); this file is now only READ, once, by `state/settings_store.hpp`, to carry an older list over when there is no usable settings file, and the program never writes it. (Its constants also size the new file's limits.) `serialize(paths)` / `parse(text)`: a header line `LITEPAINT-RECENT 1` and one path a line; reading is forgiving (LF or CRLF, blank lines, over-long lines and NULs skipped, no header means no list, never more than `kMaxEntries` = 10) and writing leaves out what a line cannot hold. `configFile(env)` (the folder comes from `io/config_folder.hpp`, the only place the environment is read): `%APPDATA%\LitePaint\recent.txt`, else `$XDG_CONFIG_HOME/litepaint/recent.txt`, else `~/.config/litepaint/recent.txt`, else nothing (the environment is passed in so it is tested; `configFile()` uses `getenv`). `load(file)`: the list, or an empty one when the file is missing, unreadable, over 1 MB or damaged. `save(file, paths)`: makes the folder, writes atomically; false on failure (callers ignore it: the list is only a convenience). **Test:** `cases/recent_files.inc` (`[recent][file]`).

### `io/config_folder.hpp`
`namespace configdir`: where LitePaint keeps what it remembers between runs. `folder(env)`: `%APPDATA%\LitePaint`, else `$XDG_CONFIG_HOME/litepaint`, else `~/.config/litepaint`, else nothing (a variable that is set to nothing counts as not set). `GetEnv` is the lookup passed in, so tests use a made-up environment; `folder()` uses `std::getenv` once, from the `App` constructor, before any worker thread exists, under one justified `NOLINTNEXTLINE(concurrency-mt-unsafe)`. **Depends on:** std only. **Test:** `cases/settings_file.inc` (`[settingsfile]`, the location case) and `cases/recent_files.inc`.

### `io/settings_file.hpp`
`namespace settingsfile`: what the program remembers between runs and the text file it is kept in, `settings.txt` in the config folder. `struct Settings { wheelZooms, smoothEdges, lastFolder, recent, customColors }` (with `==`). `serialize(settings)`: the header `LITEPAINT-SETTINGS 1` and `key=value` lines in a fixed order (`wheel_zooms`, `smooth_edges`, `last_folder`, `custom_next`, `custom.N=#RRGGBB` for the filled slots, `recent=path` newest first, at most 10); the same settings always give the same text, and a path that cannot be stored on a line is left out. `parse(text)`: nothing when the first line is not exactly the header, otherwise settings, reading tolerantly **line by line**: unknown keys, lines without `=`, bad values (a bool must be `1`, `0`, `true` or `false`; a color must be hex), lines over 4113 bytes, paths with a NUL or CR and slots outside 0 to 15 are skipped; a key given twice takes the last valid value; at most 10 recent files; a missing or bad `custom_next` becomes the first empty slot (`CustomColors::restore`). `configFile(env)` / `configFile()`: `settings.txt` in `configdir::folder`. `read(file)`: the settings, or nothing when the file is missing, unreadable, over 1 MB or not a settings file. `writeText(file, text)` / `write(file, settings)`: make the folder, write atomically, false on failure (callers ignore it). Nothing here throws. **Depends on:** `core/color/hsv.hpp`, `core/color/palette.hpp`, `io/atomic_file.hpp`, `io/config_folder.hpp`, `io/recent_files_file.hpp`; std. No UI. **Test:** `cases/settings_file.inc` (`[settingsfile]`).

### `io/command_line.hpp` and `io/command_line.cpp`
`namespace cmdline`: what `litepaint [options] [file...]` means; this is what *Open with* in the file manager runs. `struct Options { files, help, version, error }`. `parse(args)` (args after the program's name): an argument starting with `-` is an option (`-h`/`--help`, `-v`/`--version`; a lone `-` is a file name); `--` ends the options; an empty argument is skipped; an unknown option sets `error` to `Unknown option: X` (the first one wins) and nothing is bundled (`-hv` is unknown). `usage(version)` is the `--help` text and `versionLine(version)` the `--version` one. `makeAbsolute(path, cwd)` joins a relative path onto `cwd` as text only: an absolute one (`/a`, `\a`, `C:\a`, `C:/a`, `\\server\share`, and `C:a`) is returned as it is, so is any path when `cwd` is empty, `./` prefixes are dropped, the separator of `cwd` is the one used, and `..` is left for the system (a link in the folder would make a textual `..` point elsewhere). It is text-only on purpose: a UTF-8 path must not become a `std::filesystem::path` on Windows (decisions.md D21). **Three functions need the operating system** and are in the `.cpp`: `arguments(argc, argv)` (POSIX: `argv` as it is; Windows: `CommandLineToArgvW(GetCommandLineW())` converted to UTF-8, because `argv` is in the ANSI code page), `currentDirectory()` (UTF-8, empty when unknown) and `attachConsole()` (Windows: `AttachConsole(ATTACH_PARENT_PROCESS)` and `CONOUT$`, so `--help` prints in a command prompt; elsewhere nothing). **The Windows branch is compiled only on Windows and has not been run.** **Depends on:** std; `<windows.h>` and `<shellapi.h>` on Windows. No UI. **Test:** `cases/command_line.inc` (`[cmdline]`).

### `core/info/app_info.hpp`
`namespace appinfo`: what the program says about itself, for the About dialog and `--version`. `kName` (`LitePaint`), `kVersion` (the `LITEPAINT_VERSION` definition, which is `project(litepaint VERSION ...)` in `CMakeLists.txt` given to `litepaint_core` as a PUBLIC definition; `0.0.0` for a build outside CMake), `kUrl`, `kLicense`, `kCopyright`, `compilerText()` (`GCC 14.2.0`, `MSVC 19.44`, `Clang 20.1.0`) and `platformText()` (`Windows` or `Linux`). It is in `core/` only because `ui/` may not include `app/`. **Depends on:** std. No UI. **Test:** `cases/command_line.inc` (`[appinfo]`: the version is the one CMake sets).

### `io/process_id.hpp` and `io/process_id.cpp`
`procid::current()` is this process's id; `procid::alive(pid)` whether a process with that id exists (a process that exists but is not ours to ask about counts as alive; 0 and ids too big for the platform do not). POSIX: `getpid`, `kill(pid, 0)`. Windows: `GetCurrentProcessId`, `OpenProcess` + `GetExitCodeProcess` (**not compiled on Linux**). An id is reused, so "alive" alone proves nothing: `recovery_folder.hpp` also checks the heartbeat. **Depends on:** the operating system. **Test:** `cases/recovery_files.inc` (`[recovery][process]`).

### `io/recovery_meta.hpp`
The meta file beside an autosaved picture (format in file-format.md): `struct Meta` (`saved`, `beat`, `title`, `path`, `image`, `width`, `height`, `layers`), `serialize(meta)`, `parse(text)` (tolerant per line; nothing unless the header, `saved` and a `goodImageName` are there), `goodImageName(name)` (a bare name ending `.ora`, no folder part, no `..`). **Depends on:** the standard library. **Test:** `cases/recovery_files.inc` (`[recovery][meta]`, `[robust]` for 4000 damaged texts).

### `io/recovery_folder.hpp`
Where autosaved pictures live and how a crash is found afterwards (D22). `folderIn(config)` is `<config>/recovery`; `Session{pid, start}` names a run, its files are `autosave-<pid>-<start>.ora` and `.txt`; `writeSet(folder, session, snapshot, meta, codec, error)` writes the picture then the meta file, both atomically; `writeMeta` alone is the heartbeat; `readMeta`, `exists`, `removeSession`, `remove(set)`. `orphans(folder, now, ownPid, alive)`: the `Set`s whose owner is gone (process missing, or heartbeat over `kGraceSeconds` = 180 old, or it is this very process id at start-up), newest first; it deletes sets older than `kKeepSeconds` (30 days) and half-made ones whose owner is gone, and never touches a working owner's files or any file that is not `autosave-<pid>-<start>.<ora|txt|ora.tmp|txt.tmp>`. Nothing throws. **Depends on:** `core/document/artwork_snapshot.hpp`, `core/image/image_codec.hpp`, `io/atomic_file.hpp`, `io/ora_file.hpp`, `io/recovery_meta.hpp`. **Test:** `cases/recovery_files.inc` (`[recovery][folder]`).

### `io/image_file.hpp`
Opening and saving the picture as a file. The bytes of a PNG, JPEG, BMP, GIF or TIFF are made and read by the `ImageCodec` port; `formatForPath` picks Jpeg for `.jpg`/`.jpeg`, Bmp24 for `.bmp`/`.dib`, Gif for `.gif`, Tiff for `.tif`/`.tiff` and Png for the rest; this file reads and writes the file around them. Pure (no globals), so it runs on a worker thread. **Depends on:** `core/document/artwork.hpp`, `core/image/image_codec.hpp`, `core/raster/bitmap.hpp`, `core/raster/blend.hpp`, `io/atomic_file.hpp`, `io/litepaint_import.hpp`; std. **Test:** `cases/image_file.inc`.

`namespace imagefile`: `kJpegQuality` = 90; `kMaxFileBytes` = 1 GiB (a mistaken pick of a huge file is refused); `formatForPath(path)` (`Jpeg` for `.jpg` / `.jpeg` in any case, `Png` for everything else). **Alpha:** `open` keeps the alpha of a PNG and paints every other format over the white page; `save` flattens over white (`flattenedOnWhite`) for every format but PNG, so a transparent pixel is white, not black.

**`std::optional<Bitmap> open(path, codec, error)`**: reads the file; if its bytes begin with `LITEPAINT` it is an old drawing (parsed and rasterized, the codec is not asked), otherwise the codec decodes it. Refused, with the reason in `error`: unreadable (`The file cannot be read`), over 1 GiB, not a picture (the codec's reason, or `Not a picture LitePaint can open`), a damaged old file (`Not a valid LitePaint file`), or bigger than 8192 on a side. Transparent and translucent pixels are painted over the white page.

**`bool save(bitmap, path, codec, settings, error)`**: encodes in the format the name says, with `settings.resolve(...)` (a BMP name takes the chosen type) and `settings.quality()` (always 1 to 100), and writes atomically. The overload without `settings` uses the defaults. **`canSaveTo(path)`**: the name ends in an extension of a format we write (`.png .jpg .jpeg .bmp .dib .gif .tif .tiff`, any case). **`suggestedSaveName(currentPath)`**: what Save As offers: the document's own name when we write it, the same name with `.png` for one we do not (`drawing.litepaint` gives `drawing.png`), `untitled.png` when there is no path. **`saveKindFor(path)`**: `Jpeg` (asks the quality), `Bmp` (asks the type) or `Direct`. Encodes (PNG or JPEG by the name) and writes atomically. False, with `error` (`The file cannot be written`, or the encoder's reason), and the old file intact.

### `io/litepaint_import.hpp`
Opening the old `.litepaint` files: it only READS the format and turns the strokes into a bitmap; nothing writes it. The format is in [file-format.md](file-format.md). **Depends on:** `core/color/rgba.hpp`, `core/document/artwork.hpp`, `core/document/painter.hpp`, `core/geometry/point.hpp`, `core/geometry/smoothing.hpp`, `core/raster/bitmap.hpp`, `core/raster/lines.hpp`, `io/text_numbers.hpp`; std. **Test:** `cases/litepaint_import.inc`, `cases/litepaint_robust.inc`, `cases/golden.inc`.

`namespace litepaint`: `kOldestVersion` 1, `kNewestVersion` 3. `enum class StrokeMode : uint8_t { Normal = 0, Erase = 1 }` (**the numbers are the format's**). `struct Stroke { pts, color, width, mode }` (the old stroke, now only what a file holds). `struct Loaded { int width, height; std::vector<Stroke> strokes; }`. `detail::featuresOf(version)`: what each version has, a fixed table (a released version never changes).

**`std::optional<Loaded> parse(std::istream&)`**: reads a whole file, or nothing. Strict: see file-format.md and `cases/litepaint_robust.inc` (the reader is unchanged from the version that wrote the format). **`bool looksLikeLitepaint(std::string_view)`**: the bytes begin with `LITEPAINT`. **`Bitmap rasterize(const Loaded&)`**: a white page of the file's size with each stroke painted in order exactly as the pen paints (the points through `smoothPath`, drawn by `raster::CapsulePath`, one coat however much it overlaps itself); an erase stroke paints the page color; a one-point stroke is a dot.

### `io/text_numbers.hpp`
Numbers in a text file, the same on every machine. The iostream operators follow the stream's locale (under one with digit grouping an int is written `1.056`; under one with a decimal comma a float is read wrongly). Nothing here uses a locale: writing is `std::to_chars`, reading is `std::from_chars` on whole tokens. Namespace `textnum`.

**Depends on:** std: `<charconv>`, `<cmath>`, `<cstddef>`, `<istream>`, `<ostream>`, `<streambuf>`, `<string_view>`, `<system_error>`. No UI, not even `core/`. **Test:** `cases/text_numbers.inc`, `cases/litepaint_robust.inc`.

**Constants**

| Name | Type | Value | Meaning |
|---|---|---|---|
| `kMaxTokenLength` | `inline constexpr std::size_t` | 64 | no number the writer produces is longer; a longer word is refused, so one endless word in a damaged file cannot use up memory |

**Functions: writing**

**`void putInt(std::ostream& out, long long v)`** / **`void putSize(std::ostream& out, std::size_t v)`**: plain decimal digits, with a `-` for a negative `putInt`.

**`void putFloat(std::ostream& out, float v)`**: the shortest text that reads back as exactly `v` (the same bits, the sign of zero included). A non-finite value (which no tool produces) is written as `0`.

**Types**

`class TokenReader`: `explicit TokenReader(std::istream& in)`. It reads the stream's buffer directly (a stream that has already failed gives no tokens) and splits on ASCII whitespace (space, tab, LF, CR, VT, FF), so it does not depend on the stream's locale. It does not use the stream's state flags.

| Member | Meaning |
|---|---|
| `bool next(std::string_view& tok)` | the next word. False at the end of the input, or when the word is longer than `kMaxTokenLength`. `tok` is valid until the next call |
| `bool readInt(int& v)` | a whole word that is an `int`: digits with an optional leading `-`. Refused: `+5`, `0x10`, `12abc`, `5.0`, `1e2`, `-`, an empty word, overflow |
| `bool readSize(std::size_t& v)` | a whole word that is an unsigned integer: digits only. Refused: any sign (`-0` included), `0x1`, `1.0`, overflow |
| `bool readFloat(float& v)` | a whole word that is a finite float: decimal with an optional exponent (`1.5`, `-2.25`, `1e-07`, `-0`, a denormal). Refused: `+1.5`, `0x1p3`, `1.5f`, `1,5`, `nan`, `inf`, `infinity`, `1e999` |
| `bool lastTokenTerminated() const` | whether the last word was followed by whitespace and not by the end of the input. The writer ends every line with a newline, so a file that stops inside its last number (`4.25` cut to `4.2`, still a number) is not mistaken for a complete one |
| `bool atEnd()` | whether only whitespace is left. A word that is too long, a stray byte or a NUL count as something left |

## UI: conversion and widgets

### `ui/color_convert.hpp`
The one place `core`'s `Rgba8` meets liteui's `Color`.

**Depends on:** `liteui.hpp`, `core/color/rgba.hpp`. Needs UI. **Test:** none.

**Functions**

**`inline Color toColor(const Rgba8& c)`**: returns `Color{c.r, c.g, c.b, c.a}`; channel for channel, nothing is rescaled and alpha is kept. Global namespace. There is no conversion back from `Color` to `Rgba8`.

### `ui/widgets/bar.hpp`
**Depends on:** `liteui.hpp`. Needs UI. **Test:** none.

**Functions**

**`inline View makeBar(float height)`**
- Input: the bar's height in logical units.
- Returns: an empty horizontal bar for a panel to fill: a row, children centered vertically, gap 10, full width, the given fixed height, `flexShrink` 0 (it never squeezes), padding `{0, 12, 0, 12}` (top, right, bottom, left, so 12 on the left and right only), background `(45, 45, 48)`. A panel can override any of this after the call (`PaletteBar` sets the gap to 6).

### `ui/widgets/button.hpp`
A text button. A plain function, not a class: liteui copies a `View` when it is added to a parent, so there is nothing to keep alive afterwards.

**Depends on:** `liteui.hpp`, `<functional>`, `<string>`, `<utility>`. Needs UI. **Test:** none.

**Functions**

**`inline View makeButton(std::function<std::string()> label, Color bg, Color hover, PointerCallback onClick)`**
- Inputs: a label function (called every frame, so the text can change), the background color, the hover color, and the click handler.
- Returns: the button: a `View` with one white 14-pt `Text` child, padding `{6, 14, 6, 14}` (top, right, bottom, left), corner radius 4, `flexShrink` 0 so it is never squeezed below its label, pointer cursor. `hover` becomes the style's `hoverColor`.

**`inline View makeButton(const std::string& label, Color bg, Color hover, PointerCallback onClick)`**: the same with a fixed label (captured by copy). Passing a string literal picks this overload; passing a lambda picks the first.

### `ui/widgets/swatch.hpp`
`makeSwatch(color, colors, size = 22)`: a palette square. Click sets the selected color (`ColorState::active`), right-click sets Color 2; the outline (blue Color 1, orange Color 2) is read live. **Depends on:** `liteui.hpp`, `core/color/color_state.hpp`, `ui/color_convert.hpp`. Needs UI. **Test:** none.

### `ui/widgets/custom_swatch.hpp`
`makeCustomSwatch(state, i)`: slot `i` of `AppState::customColors`; empty slots are dark and open Edit Colors on click. Needs UI.

### `ui/widgets/tool_icon_table.hpp`
`kToolIcons` (one row per `ToolId`, checked by a `static_assert`) and `toolIconFor(id)`. Moved from the old tool strip. Needs UI.

### `ui/widgets/tool_icons_basic.hpp`
`drawPencilIcon`, `drawFillIcon`, `drawPickerIcon`, `drawMagnifierIcon`: glyphs of the tools, in the style of `tool_icons.hpp`. Needs UI.

### `ui/widgets/tab_bar.hpp`
`makeTabBar(names, selected, select)`: tabs with the selected one lit; `selected` is read live. Needs UI.

### `ui/widgets/group_box.hpp`
`makeGroupBox(title, content)`: a ribbon group, content over a small caption, with a divider on its right edge. Needs UI.

### `ui/widgets/toggle_button.hpp`
`makeToggleButton(label, width, isOn, toggle, tooltip)`: a text button that is lit while `isOn()`. With `isOn` always false it is a plain button. Needs UI.

### `ui/widgets/labeled_icon_button.hpp`
`makeLabeledIconButton(width, label, icon, selected, onClick, tooltip)`: an icon over a caption, for the ribbon's big buttons. Needs UI.

### `ui/widgets/dropdown_button.hpp`
`makeDropdownButton(state, id, label, width, height, tooltip)`: a button with an arrow that opens popup `id` under itself (a second click closes it). The corner is the click's window position minus its local position, plus the height. Needs UI.

### `ui/widgets/gallery_grid.hpp`
`GalleryCell{icon, tooltip, selected, onClick}` and `makeGalleryGrid(cells, columns, cellSize)`: a grid of icon buttons. Needs UI.

### `ui/widgets/popup_panel.hpp`
`kPopupZ` (120) and `makePopupPanel(state, id, content)`: the panel of one popup id, shown while it is the open one, at `PopupState::x/y` (read live), one zIndex above the backdrop. Needs UI.

### `ui/widgets/size_row.hpp`
`makeSizeRow(state, width)`: one row of the size list (a line that thick and its name). Needs UI.

### `ui/widgets/context_menu_panel.hpp`
`makeContextMenuRows(state)`: `PopupState::kMaxItems` rows that read their label, enabled state and existence from the open context menu, live. Needs UI.

### `ui/widgets/color_grid.hpp`
`makeColorGrid(editor, count, columns, at, cell)`: small color squares for the Edit Colors dialog; clicking a filled one makes it the working color. Needs UI.

### `ui/widgets/spectrum_views.hpp`
`makeSpectrumSquare(...)` and `makeHueBarView(...)`: the two dragging canvases of the Edit Colors dialog; they repaint when the working color changes or the dialog is reopened. Needs UI.

### `ui/widgets/number_field.hpp`
`NumberField{view, state}` and `makeNumberField(label, lo, hi, onChange, show)`: a labeled whole-number field; digits call `onChange` clamped, Enter restores the shown value. Needs UI.

### `ui/panels/ribbon.hpp`
`Ribbon(state, damage)`: tab bar (Home, View) and both tabs' content, the other hidden by `display` (`UiState::ribbonTab`). Replaces the palette bar, brush bar and tool strip. The menus stay. Home has Clipboard, Image, Tools, Shapes, Size and Colors.

### `ui/panels/ribbon_image.hpp`
`makeImageGroup(state)`: the Image group of the Home tab. **Crop** (`cropToSelection`, does nothing without a box selection, like the Clipboard buttons), **Rotate** (opens a context menu under the button: Rotate Right 90, Rotate Left 90, Rotate 180, Flip Vertical, Flip Horizontal; each row is greyed by `canTransformImage`) and **Invert** (`transformImage(InvertColors)`). Every action goes through `transformImage`, so it acts on the selection when there is one and on the whole picture when there is not. **Depends on:** `state/image_commands.hpp`, `ui/widgets/group_box.hpp`, `ui/widgets/labeled_icon_button.hpp`. Checked by hand (manual-tests.md, *The Image menu*).

### `ui/panels/ribbon_tools.hpp`
`makeToolsGroup`, `makeShapesGroup` (the icon of the shape in use over a dropdown that opens the gallery), `makeSizeGroup` (brush preview, size dropdown, size and opacity sliders).

### `ui/panels/ribbon_colors.hpp`
`makeColorsGroup`: Color 1 / Color 2 selectors, the default palette (2 rows), the custom colors (first `CustomColors::kRibbonShown`), and Edit colors.

### `ui/panels/ribbon_view.hpp`
`makeViewTab(state, damage)`: Zoom (in, out, 100%, Fit, a slider and the percentage, so zoom stays within reach while the status bar is hidden), Show or hide (Rulers, Gridlines, Status bar, Thumbnail: `ViewOptions`) and Options (Wheel zooms, Smooth edges). The slider reports no damage unless the View tab is the one showing.

### `ui/panels/rulers.hpp`
`Rulers(state, damage)`: the pixel rulers. `top()` is a row (a corner square and the horizontal ruler) that goes above the row holding the canvas; `left()` is the vertical ruler, first in that row. Each ruler is its own small canvas drawn from the viewport (ticks from `core/viewport/ruler_ticks.hpp`, labels on the majors, vertical labels read bottom to top, a line where the pointer is) and repaints when the viewport changed, the page size changed or the pointer moved to another pixel; while Rulers is off it is hidden (`Style::display`) and reports no damage. **Check:** by hand, *View tab* in [manual-tests.md](manual-tests.md).

### `ui/panels/canvas_view_aids.hpp`
What Gridlines and Thumbnail add to the canvas, as drawing only: `drawGrid` (one device-pixel line per pixel boundary over the repainted part of the page), `drawNavigator` (the panel, the picture from the same textures as the canvas, and a frame around the visible part) and `navigatorDamage` (the panel's box, which `CanvasDamageTracker` adds to the damage while the picture changes under a thumbnail). **Check:** by hand.

### `state/view_options.hpp`
`ViewOptions` (`UiState::viewOptions`): which view aids show (`rulers()`, `gridlines()`, `statusBar()`, `thumbnail()`; defaults: only the status bar), changed with `set` / `toggle` by `ViewOption`. `revision()` moves only when a value really changes, so the canvas repaints by comparing revisions (rule 8). A view setting: New and Open keep it, and it is not an edit. No dependencies. **Test:** `cases/view_aids.inc` (`[viewoptions]`).

### `ui/panels/popup_layer.hpp`
`PopupLayer(state)`: the backdrop of `Overlay::Popup` (closes on an outside press) and the panels for `PopupId::Shapes`, `Size` and `Context`.

### `ui/panels/edit_colors_dialog.hpp`
`EditColorsDialog(state, damage)`: the modal Edit Colors window (`Overlay::EditColors`): basic and custom colors, spectrum, RGB and HSL fields, hex, Add to Custom Colors, OK and Cancel. Edits a working `ColorEditor`; only OK writes Color 1 or 2. A probe canvas restarts the editor when the dialog opens and refills fields that are not being typed in.

### `ui/panels/info_bar.hpp`
`InfoBar(state, damage)`: the status bar: notice or title, pointer position, selection size (only while set), picture size, memory (`memoryText`, a 120-pixel field whose tooltip says what is counted), zoom percentage and a zoom slider (`core/viewport/zoom_slider.hpp`). The View tab's Status bar switch hides the whole bar.

### `core/color/hsl.hpp`
`Hsl{h 0..359, s 0..100, l 0..100}`, `toHsl`, `fromHsl` (rounded half up). **Test:** `cases/ribbon.inc`.

### `core/color/palette.hpp`
`kPaintPalette` (20), `kBasicColors` (48), `CustomColors` (16 slots, filled in order then reused oldest first; the ribbon shows 10; `nextSlot()`, `restore(slots, next)` and `==` let the settings file keep the slots and the one that fills next and put them back: a `next` that is no slot becomes the first empty slot). **Test:** `cases/ribbon.inc`, `cases/settings_file.inc`.

### `core/color/color_editor.hpp`
`ColorEditor`: the working color of the Edit Colors dialog on top of `ColorPicker`: `begin`, `setChannel`, `hsl`, `setHsl` (a gray keeps the typed hue), `revision`. **Test:** `cases/ribbon.inc`.

### `core/viewport/zoom_slider.hpp`
`sliderToZoom(t)` / `zoomToSlider(zoom)`: a logarithmic scale between `kMinZoom` and `kMaxZoom`. **Test:** `cases/ribbon.inc`.

### `state/popup_state.hpp`
`PopupId` (None, Shapes, Size, Context), `ContextItem{label, action, enabled}`, `PopupState{id, x, y, items}`. `UiState::openPopup`, `openContextMenu` (max 12 rows), `runContextItem` (closes first), `openEditColors(slot)`. **Test:** `cases/ribbon.inc`.

### `ui/widgets/icon_button.hpp`
A square button with a glyph drawn through the canvas path API (no image files).

**Depends on:** `liteui.hpp`, `<functional>`, `<string>`, `<utility>`. Needs UI. **Test:** none.

**Types:** `using IconPainter = std::function<void(CanvasContext&, float w, float h)>`: draws a glyph into a w x h canvas.

**Functions**

**`inline View makeIconButton(float size, IconPainter paint, std::function<bool()> selected, std::function<void()> onClick, std::string tooltip = "")`**
- Returns: a `size` x `size` button (corner radius 6, `flexShrink` 0, content centered, background `(70, 70, 75)`, hover `(90, 90, 96)`, pointer cursor, the given tooltip) with one canvas child of `size - 12` x `size - 12` that draws the glyph **once**.
- `selected` is polled every frame: the border is 2 thick and blue `(70, 150, 240)` while it returns true, otherwise 1 thick and grey `(90, 90, 95)`. Nothing is rebuilt when the selection changes.
- The click goes to the button (the canvas child has no handlers of its own).

### `ui/widgets/tool_icons.hpp`
The glyphs of the tool strip, as `IconPainter`-compatible functions drawing into a w x h canvas with the path API, in light grey `(235, 235, 235)` unless noted.

**Depends on:** `liteui.hpp`. Needs UI. **Test:** none.

**Functions:** `drawPenIcon` (an amber-tipped pencil pointing to the lower left), `drawEraserIcon` (a tilted pink block eraser), `drawLineIcon` (a diagonal line), `drawRectIcon` (a rectangle outline), `drawEllipseIcon` (an ellipse outline), `drawHandIcon` (four arrows pointing outward: "move the view"). All have the signature `void(CanvasContext&, float w, float h)`.

### `ui/widgets/slider.hpp`
A horizontal slider drawn on a canvas.

**Depends on:** `liteui.hpp`, `ui/damage_poller.hpp`, `<algorithm>`, `<functional>`, `<memory>`, `<utility>`. Needs UI. **Test:** none (the maths behind it is in `core/brush/brush.hpp`).

**Functions**

**`inline View makeSlider(DamagePoller& damage, float width, std::function<float()> get, std::function<void(float)> set, std::function<bool()> active = {})`** (`active`, when given, says whether the slider can be seen; while it cannot, it reports no damage, because it is never painted and would otherwise look stale every frame. The View tab's slider and the Save options' quality slider pass it)
- Inputs: the poller the slider's repaint check is registered with; the slider's width in logical units; `get` returns the position `t` (0 to 1; out-of-range values are clamped when drawn); `set` receives the new `t`. What `t` means (a size, a percentage) is up to the caller.
- Returns: a `width` x 22 canvas (`flexShrink` 0, pointer cursor): a 4-high rounded track `(95, 95, 100)` with the part left of the thumb in blue `(70, 150, 240)`, and a round thumb `(235, 235, 235)` of radius 7. The thumb center runs from 8 to `width - 8`.
- `get` is polled every frame (a `damage.watch` check compares it with the last painted value), so the thumb follows changes made elsewhere (the `[` `]` keys, a preset button) without a rebuild.
- Press and drag set the position from the pointer: `t = (x - 8) / (width - 16)`, clamped to 0..1, so dragging outside the bar clamps. The press is claimed (`stopPropagation`), so the drag keeps arriving outside the slider; the drag ends on release or cancel, or when the left button is no longer held.

### `ui/widgets/color_picker_paint.hpp`
How the color picker's two canvases look, for a given color. Drawing only: no state and no events (those are in `ui/panels/color_popup.hpp`, which calls these from its canvases' `onPaint`).

**Depends on:** `liteui.hpp`, `core/color/hsv.hpp`, `ui/color_convert.hpp`. Needs UI. **Test:** none.

**Functions**

**`inline void paintColorSquare(CanvasContext& ctx, const Hsv& hsv)`**: the saturation/value square, filling the whole canvas: the pure hue (`hsv.h` at full saturation and value), a white-to-transparent gradient left to right (saturation), a transparent-to-black gradient top to bottom (value), and a ring marker at `(hsv.s x width, (1 - hsv.v) x height)`: a 3-wide black stroke under a 1.5-wide white one, so it shows on any color.

**`inline void paintHueBar(CanvasContext& ctx, const Hsv& hsv)`**: a 7-stop rainbow (hues 0, 60, ... 360) left to right, with a marker at `hsv.h / 360 x width`: a 5-wide black bar with a 2-wide white one on top.

### `ui/widgets/brush_preview.hpp`
A small preview of the brush.

**Depends on:** `liteui.hpp`, `state/app_state.hpp`, `ui/color_convert.hpp`, `ui/damage_poller.hpp`, `<algorithm>`, `<memory>`. Needs UI. **Test:** none.

**Functions**

**`inline View makeBrushPreview(AppState& state, DamagePoller& damage)`**
- Returns: a 40 x 40 canvas (tooltip "Brush preview"): a white rounded square (radius 6, `kPageColor`) with a dot of diameter `clamp(brush.width x pxScale, 1, 34)` (so it shows the size **as it looks on screen now**, and changes with zoom) in `brush.strokeColor()` (color with opacity), and a faint grey ring around it so a white brush is still visible. A 100-unit brush at 100% zoom therefore shows as a 34-pixel dot, not its true size.
- It repaints when the width, color, opacity or `pxScale` change (a `damage.watch` check compares them with what was last painted). Keeps a reference to `state`.

---

## UI: panels

A panel is a class that builds one region of the screen in its constructor, exposes it as `view()`, and deletes copy and move (stateful ones capture `this`). `RootView` holds the panels as members and adds copies of their views to its own tree after they are built. Every panel takes `AppState&` and keeps no state of its own except the canvas and the popups' interaction state.

### `ui/panels/info_bar.hpp`
The status bar (fourth row).

**Depends on:** `liteui.hpp`, `state/app_state.hpp`, `state/status_text.hpp`, `ui/widgets/bar.hpp`; std: `<functional>`, `<string>`. Needs UI. **Test:** none (the text itself is built in `state/status_text.hpp` and tested there).

**Types**

`class InfoBar`: `explicit InfoBar(AppState& state)`, `View& view()`. A `makeBar(28)` with, left to right, all 13 pt grey `(200, 200, 200)` and re-read every frame: `statusText(state)` (title with a leading `* ` when unsaved, page size, zoom, stroke count); a spacer with `flexGrow` 1; `cursorText(state)` in a fixed 120-wide box (so the text on its right does not jitter while the numbers change length; empty when the pointer is not over the canvas); and the pan hint `wheel: zoom   middle / right drag: pan`.

### `ui/panels/canvas_paint.hpp`
Everything that calls `CanvasContext` for the canvas. Free functions, all `inline`, none of them change any state.

**Depends on:** `liteui.hpp`, `core/document/artwork.hpp`, `core/geometry/irect.hpp`, `core/viewport/viewport.hpp`, `ui/color_convert.hpp`, `ui/panels/page_geometry.hpp`, `ui/panels/page_texture.hpp`; std: `<algorithm>`, `<cmath>`. Needs UI. **Test:** none; checked by hand (see `docs/manual-tests.md`).

At include time a `static_assert` checks `kScrollbarSize == kScrollbarThickness`, so the core's constant cannot drift from liteui's.

**Functions**

**`inline void drawDropOverlay(CanvasContext& ctx)`**: drawn over everything while a file is dragged over the canvas. A translucent blue wash `(0, 110, 200, 60)` over the whole canvas, a 4-wide blue `(60, 160, 255)` border drawn at an inset of 2, and the text "Drop a picture file to open it".

**`inline void drawScrollbars(CanvasContext& ctx, const Viewport& vp, const ViewGeometry& g)`**: for each bar that is showing (`g.vbar`, `g.hbar`) it draws a track `(45, 45, 48)` and a rounded thumb `(110, 110, 115)` (corner radius 3) at the position and length the viewport gives.
- Vertical: track at `x = w - 12`, from `y = 0` for `g.availH`; thumb inset 2 from the track's sides and 1 from its ends.
- Horizontal: track at `y = h - 12`, from `x = 0` for `g.availW`; same insets.
- When both show, the corner square where they meet is filled with the track color.

**`inline IRect pixelsUnder(const PageGeometry& pg, const DirtyRect& r)`**: the whole pixels of the picture that a canvas region shows, one more on every side, clamped to the picture (computed in float and clamped before the int, so a huge zoom cannot overflow).

**`inline void paintCanvas(CanvasContext& ctx, const Viewport& vp, const Artwork& artwork, const PageTexture& texture, bool dropHover)`**
- Details, in order:
  1. fill the backdrop `(30, 30, 30)`;
  2. take the picture's place from `pageGeometry(vp, artwork)` (the origin is computed **in device pixels** so a 100% picture lands exactly on the pixel grid at any display scale); the area to cover is the damage rectangle of a partial repaint, or the visible area;
  3. clip everything that follows to the visible area (`availW` x `availH`) so nothing draws over the scrollbars;
  4. draw a drop shadow (the picture's rectangle shifted by 3, black at alpha 90) and the picture's rectangle in `kPageColor` (what shows if a texture could not be made);
  5. clip to the picture, `translate(ox, oy)` and `scale(k, k)` so one document unit is one pixel of the texture, and `texture.draw(ctx, pixelsUnder(...))`: only the tiles that reach the area are drawn;
  6. draw a 1-wide border `(90, 90, 95)`;
  7. leave the clip, draw the scrollbars, then the drop overlay if `dropHover`.
- It only reads. The caller must have reported the display scale to the viewport first (`CanvasPanel` does); until then `vp.dpr()` is 1. The per-frame replay of strokes is gone: drawing costs one textured rectangle per visible tile, however much was drawn.

### `ui/panels/checkerboard.hpp`
The checkerboard under a picture with transparent pixels. `drawCheckerboard(ctx, x, y, w, h, cell, area)` fills the rectangle with light squares and draws the dark ones as **dashed lines a cell wide**: liteui has no pattern fill, so one path of all the even rows and one of all the odd rows (the dash pattern shifted a cell) make two strokes for any number of squares, and only the rows that reach `area` are drawn. Anchored at the rectangle's top left corner, so the board moves with the picture. `kCheckerCell` = 8 canvas units (not zoomed), `kNavigatorCheckerCell` = 4 for the thumbnail. The caller clips to the page. **Depends on:** `liteui.hpp`; std. Needs UI. **Test:** none; checked by hand (*Transparency* in `docs/manual-tests.md`).

### `ui/panels/layers_panel.hpp`
`class LayersPanel`: the panel docked right of the canvas. A fixed pool of `kMaxLayers` rows read live (top layer first; a row past the layer count is `Display::None`), each with a show/hide dot, the name and a lit background for the active layer; under the list the opacity row (- and + in steps of 10%, one undo step a click) and the buttons Add, Copy, Delete, Up, Down, Merge, Flatten (dim when they would do nothing). All of it calls `state/layer_commands.hpp`. Pinned (callbacks capture the state by reference). **Depends on:** `liteui.hpp`, `state/app_state.hpp`, `state/layer_commands.hpp`, `ui/widgets/button.hpp`. UI only; not run in a window (see manual-tests.md).

### `ui/panels/page_texture.hpp`
The picture as the GPU sees it: the artwork's pixels in `CanvasTexture`s (the layers put together, D20: a one-layer, shown, opaque picture is copied from its bitmap as it is, otherwise composited a tile at a time). The Artwork stays the source of truth; this only copies from it. UI-thread only. **Depends on:** `liteui.hpp`, `core/document/artwork.hpp`, `core/document/changed_region.hpp`, `core/geometry/irect.hpp`; std. Needs UI. **Test:** none; checked by hand (the list in `docs/manual-tests.md`).

The picture is cut into **tiles** of at most `kTile` = 2048 pixels, one texture each, for two reasons that are liteui's: a texture bigger than the graphics card's limit is silently not drawn at all, and shrinking a texture (zoom below 100%) rebuilds its whole mip chain every time a pixel changes, so a stroke should only cost the tile it is in. A default page is one tile. The textures use `TextureAlpha::Straight`: the Bitmap is straight alpha and liteui premultiplies on upload, only the changed box. `hasTransparency()` says whether the picture MAY have a pixel that is not opaque (exact after a full copy; after a partial one it can only turn true): the canvas draws the checkerboard under the picture only then.

`class PageTexture`: `width()`, `height()`, `tileCount()`.
- **`void sync(const Artwork&, const ChangedRegion&)`**: makes the textures match: new textures (and a full copy) when the artwork's size is not the one they have, a full copy when everything changed (or nothing was copied yet), else only the changed box, copied straight from the bitmap into the tiles it reaches (`CanvasTexture::update` with the bitmap's own stride, no intermediate copy). Nothing to do when nothing changed.
- **`void draw(CanvasContext&, const IRect& visible) const`**: sets `ImageSampling::Auto` (hard pixels when zoomed in, filtered when zoomed out) and draws each tile that reaches `visible` at its place under the canvas's current transform.

Known risk (unmeasured; see known-issues.md): at a non-integer zoom below 100% a hairline may show along a tile border.

### `ui/panels/page_geometry.hpp`
Where the page sits on the canvas. One definition for the code that paints the page and the code that says which part of it changed, so the two cannot disagree by a pixel.

**Depends on:** `core/document/artwork.hpp`, `core/viewport/viewport.hpp`; std: `<cmath>`. Needs no liteui itself, but lives in `ui/` because it describes the canvas. **Test:** none.

**Types**

`struct PageGeometry`, all in logical units:

| Field | Type | Default | Meaning |
|---|---|---|---|
| `view` | `ViewGeometry` | | `vp.geometry()`: which scrollbars show, the available size, the centering offset |
| `ox`, `oy` | `float` | 0 | the page's top-left corner on the canvas |
| `k` | `float` | 1 | logical units per document unit (`vp.pxScale()`) |
| `pw`, `ph` | `float` | 0 | the picture's size on the canvas (`artwork.width() x k`, `artwork.height() x k`) |

**Functions**

**`inline PageGeometry pageGeometry(const Viewport& vp, const Artwork& artwork)`**: fills the struct. The origin is `(floor(offX x dpr) - round(scrollX x dpr)) / dpr + kViewMargin` (and the same for y), rounded in **device pixels**, not logical units, so a 100% page lands exactly on the pixel grid at any display scale. Only reads. Until the canvas has reported the display scale, `vp.dpr()` is 1.

### `ui/panels/canvas_damage.hpp`
Tells the retained canvas **what** to repaint, and keeps the page texture in step. Once per frame (called from the `DamagePoller`) it compares the revisions of the picture and the view with the last time, copies what changed into the texture, and reports:

| What happened | What is reported |
|---|---|
| the picture changed, with a box: a stroke, a shape being dragged, an undo or redo | that box only (`Artwork::takeChanged()`) |
| anything else: zoom, pan, resize, a new picture, the drop highlight | the whole canvas |

A repaint is only ever too big, never too small: when in doubt it reports everything. A shape being dragged is on the picture itself, so there is no preview to track (the old "box it left plus the box it fills" is gone: the painter reports both).

**Depends on:** `liteui.hpp`, `core/document/changed_region.hpp`, `state/app_state.hpp`, `ui/panels/page_geometry.hpp`, `ui/panels/page_texture.hpp`. Needs UI. **Test:** none (the box arithmetic it relies on is `[changed]` in `cases/artwork.inc`).

**Types**

`class CanvasDamageTracker`: `CanvasDamageTracker(AppState& state, PageTexture& texture)`.

| Private field | Type | Initial | Meaning |
|---|---|---|---|
| `state_`, `texture_` | references | the arguments | the shared state and the texture to keep in step |
| `full_` | `bool` | true | the next report is a full one: the first paint is, and `invalidateAll()` sets it again |
| `lastArtworkRev_`, `lastViewportRev_` | `unsigned` | `~0u` | revisions seen at the last report |

**Functions**

**`void invalidateAll()`**: something this class cannot see changed what the canvas shows (the drop highlight): the next report covers the whole canvas.

**`void painted()`**: call from `onPaint` once the viewport is up to date. `onPaint` reports the display scale (`setDpr`), which bumps the viewport's revision; recording it here keeps that bump from causing another paint.

**`void report(CanvasDamage& damage)`**: UI thread. In order:
1. read the two revisions and **always** drain `artwork.takeChanged()` (so it never keeps growing), then `texture.sync(artwork, changed)`, **before** anything is painted from the texture;
2. the report is **full** when `full_` is set, the viewport revision changed, or the artwork changed and `takeChanged()` has no box (it is "all" or empty);
3. otherwise the rectangle is the changed box put on the canvas with `pageGeometry` and a fringe of one logical unit on every side for the filtered edge;
4. store the revisions, clear `full_`; then `damage.invalidateAll()` if full, else `damage.invalidate(rect)` when the rectangle is not empty. When nothing changed, nothing is invalidated and nothing repaints.

(An edit that is aborted or changes nothing puts `revision()` back; that is safe here because a view that saw an intermediate revision then sees a different one and repaints the box, and a view that did not see it has nothing stale to show.)

### `ui/panels/canvas_panel.hpp`
The canvas: it fills everything under the toolbars and right of the tool strip. Since it is only the wiring between liteui's events and three small parts, each with one job, plus the damage tracker: `CanvasViewInput` (view: panning, scrollbars, wheel, Space), `CanvasGesture` (pointer events for the picture, to the active tool) and `CanvasDrop` (files dropped on the canvas). The picture and the view live in `AppState`. Pinned in memory, because its callbacks capture `this`. Behavior is unchanged by the split.

**Depends on:** `liteui.hpp`, `state/app_state.hpp`, `ui/damage_poller.hpp`, `ui/panels/canvas_damage.hpp`, `ui/panels/canvas_drop.hpp`, `ui/panels/canvas_gesture.hpp`, `ui/panels/canvas_paint.hpp`, `ui/panels/canvas_view_input.hpp`. Needs UI. **Test:** none; the logic it drives is tested through `Drawing`, `Viewport` and the tools.

`class CanvasPanel`: `CanvasPanel(AppState& state, DamagePoller& damage)`, `View& view()`. The view is a focusable, **retained** canvas (`isCanvas`, `canvasRetained`: it keeps its pixels between paints), `Size::fit()` in both directions with `flexGrow` 1. Members, in construction order: `state_`, `canvas_` (the view), `viewInput_`, `gesture_`, `tracker_` (`CanvasDamageTracker`), `drop_` (after `tracker_`: it invalidates through it) and `damage_` (the `CanvasDamage` from `damage.track(...)`, held so something other than the per-frame check could invalidate it later; `invalidate` is thread-safe but the poller gives it an empty notify, so a worker would also have to call `wake()`).

**Behavior (the callbacks set up in the constructor)**

- **Paint.** Reports the display scale to the viewport (`setDpr`), calls `tracker_.painted()` so that report does not trigger a second repaint, then calls `paintCanvas` with `gesture_.preview()` and `drop_.hovering()`.
- **Damage.** Registered with `damage.track`: once per frame the poller calls `tracker_.report(damage, gesture_.preview())`. Nothing else asks for a repaint. The hover position is not polled.
- **Layout.** Passes the canvas width and height to `viewport.setViewSize` on every relayout. The position arguments are ignored.
- **Wheel, keys, blur, cursor.** Straight to `viewInput_`.
- **Pointer down** (`onDown`). Ignored while a view drag or a tool gesture is active (one interaction at a time). Left button: `viewInput_.pressLeft(e)` first (a scrollbar, or a pan with the Hand tool or Space); if the view did not take it, `gesture_.begin(e)`. Middle or right: `viewInput_.pressPan(e)`. Any other button is ignored. A handled press calls `stopPropagation()`, which makes the canvas the capture target, so the moves and the release keep arriving even outside the canvas.
- **Pointer move** (`onMove`). Stores the hover position (`state.setHover`), then `viewInput_.move(e)`; if no view drag was running, `gesture_.move(e)`.
- **Pointer leave.** Clears the hover position.
- **Pointer up** (`onUp`). `viewInput_.release(e)`; if no view drag was running, `gesture_.release(e)`.
- **Pointer cancel.** Each part acts only if the cancelled pointer is its own: `viewInput_.cancel(e)` ends a viewport drag the pointer started, the canvas-resize drag ends if `resizePointer_` is that pointer, and `gesture_.cancel(e)` cancels the gesture if that pointer is the one in it (`Tool::cancel`: the pen keeps what it drew, a shape is discarded).
- **One owner per drag.** A pan, a scrollbar or thumbnail drag (`CanvasViewInput::dragPointer_`) and a canvas-resize handle drag (`CanvasPanel::resizePointer_`) belong to the pointer that pressed. A move, a release or a cancel from any other pointer (a second finger, the mouse while a pen drags) is swallowed and changes nothing, so a second finger can neither move the view to where it is nor end the drag by lifting. Tool gestures already worked this way (`CanvasGesture::activePointer_`).
- **Drag and drop.** `drop_.enter(hasFiles)`, `drop_.leave()`, `drop_.drop(paths)`. The drop handler does not call `stopPropagation()`.

Edge behavior worth knowing: a stroke may start or run outside the page (on the backdrop), and its points are stored but cut off when drawn. Pressing Clear in the middle of a stroke closes it in the drawing, so the rest of that gesture adds nothing (the gesture's own flag is reset on release). A touch or a pen counts as the left button, and a second finger while one is drawing is ignored.

### `ui/panels/canvas_view_input.hpp`
`class CanvasViewInput` (pinned; holds `AppState&`): the part of the canvas that moves the view. Owns `spaceHeld_` and `panButton_`; the zoom and scroll stay in `AppState::viewport`. Also owns `dragPointer_`, the pointer that pressed last, which is the owner of a view drag while one runs (`move`, `release` and `cancel(const PointerEvent&)` ignore every other pointer). Left button: scrollbar, otherwise the active tool (it pans instead with the Hand tool, or while Space is held); middle and right buttons pan; the wheel zooms about the pointer.
- `panWithLeft()`: `spaceHeld_` or the current tool's `pansView()`. `dragging()`: a pan or thumb drag is running. `cursor()`: the closed hand during a pan, the open hand when a left drag would pan, otherwise a crosshair.
- `keyDown(e)`, `keyUp(e)`, `blur()`: Space sets and clears `spaceHeld_`; losing focus clears it. liteui delivers key-up only to the focused view, so Space-to-pan works while the canvas has focus.
- `wheel(e)`: `viewport.zoomWithWheel(dy, precise, x, y)`, then `stopPropagation()` so liteui's built-in scrolling does not pan as well.
- `pressLeft(e)`: true when the view took the press (`pressScrollbar`, or `beginPan` when `panWithLeft()`); false when it belongs to the tool. `pressPan(e)`: `beginPan`, remembering the button.
- `move(e)`: returns false when no view drag runs; otherwise true, after ending the drag if its button is no longer held (a missed release; a pan needs `panButton_` held, a thumb drag the left button) or after `dragTo`. `release(e)`: false when no drag runs; otherwise true, ending a pan on the same button and a thumb drag on the left button. `cancel()`: `endDrag()`.

**Depends on:** `liteui.hpp`, `state/app_state.hpp`. Needs UI. **Test:** none.

### `ui/panels/canvas_gesture.hpp`
`class CanvasGesture` (pinned; holds `AppState&`): hands pointer events to the active tool. Owns `active_`, `tool_` (the `ToolId` that got the press: the whole gesture goes to it even if the selected tool changes) and `activePointer_` (so a second finger cannot scribble into it).
- `active()`, `owns(pointerId)`, `preview()` (the running gesture's tool preview, or null).
- `begin(e)`: records pointer and tool, adds the brush color to `recentColors` when the tool `usesColor()`, then `pointerDown` at the document point under the pointer.
- `move(e)`: ignored unless `e` is the owning pointer; if the left button is no longer held, the gesture ends there (`pointerUp`). Otherwise every coalesced sample (converted with `toLocal`) goes to the tool as its own `pointerMove`, or the event position when there are none, so fast strokes stay smooth.
- `release(e)`: `pointerUp` at the release position when the owning pointer releases the left button. `cancel(e)`: `Tool::cancel` when the cancelled pointer is the owning one.
- Private: `toButton`, `toInfo` (liteui `PointerEvent` to `PointerInfo`), `context()` (a `ToolContext` per event, because `pxScale` changes with zoom).

**Depends on:** `liteui.hpp`, `core/document/stroke.hpp`, `core/tools/tool.hpp`, `state/app_state.hpp`; std: `<cstdint>`. Needs UI. **Test:** none; the tools are tested through `ToolRig` and `ShapeRig`.

### `ui/panels/canvas_drop.hpp`
`class CanvasDrop(AppState&, CanvasDamageTracker&)` (pinned): the drop highlight and the drop. `hovering()`; `enter(hasFiles)` and `leave()` set the highlight and call `tracker.invalidateAll()` only when the value changes (it covers the whole canvas); `drop(paths)` clears the highlight and calls `openDroppedGuarded(state, paths)`. **Depends on:** `state/app_state.hpp`, `state/file_jobs.hpp`, `ui/panels/canvas_damage.hpp`. Needs UI (through the tracker). **Test:** none.

### `ui/panels/save_options_dialog.hpp`
`class SaveOptionsDialog(state, damage)`: the Save options, a modal layer (zIndex 210, above the "Save changes?" question at 200) shown while `Overlay::SaveOptions` is open. For a JPEG: a quality slider (1 to 100) with the number beside it; for a BMP: four toggle buttons, 24-bit, 256 colors, 16 colors, Monochrome. Save calls `confirmSaveOptions` with its draft, Cancel `cancelSaveOptions` (also Esc). The draft is a copy of the last answer taken each time the dialog opens (by `openings`), so Cancel changes nothing. The slider reports no damage while the dialog is closed. **Check:** by hand, *Save As* in [manual-tests.md](manual-tests.md).

### `ui/panels/confirm_dialog.hpp`
The "Save changes?" question as a **modal** dialog.

A full-window `Position::Absolute` overlay (`zIndex` 200, above the other popups) with a dim backdrop `(0, 0, 0, 140)`, shown while `state.askingToSave()`. It swallows presses and the wheel, so nothing underneath receives them. The panel is an ordinary **child** of the overlay (not a second absolute view), centered by the overlay's flex layout, so it paints and hit-tests as part of its overlay. Buttons inside it still get their clicks: liteui delivers a click to the view that was pressed, not to whoever stopped the press.

**Depends on:** `liteui.hpp`, `state/app_state.hpp`, `ui/file_commands.hpp`, `ui/widgets/button.hpp`; std: `<functional>`, `<string>`. Needs UI. **Test:** none (the guard logic is `cases/app_state.inc`).

**Types**

`class ConfirmDialog`: `explicit ConfirmDialog(AppState& state)`, `View& view()`. The panel is 380 wide, padding `{18, 20, 18, 20}`, gap 14, background `(45, 45, 48)`, radius 10. Contents: the heading "Save changes?" (18 pt), the live line `<title> has unsaved changes.` (14 pt), and three buttons:

| Button | Action |
|---|---|
| Save (blue) | `saveCommand(state)` (to the current file, or asks where); if it succeeded, `state.proceed()`. A cancelled picker or a failed write leaves the question open |
| Don't save | `state.proceed()` |
| Cancel | `state.cancelPending()` (also Esc) |

### `ui/panels/about_dialog.hpp`
`class AboutDialog`: Help, About LitePaint. A modal layer like `RecoveryDialog`, shown while `Overlay::About` is open (zIndex 192: over Resize and Properties, under the start-up question). It shows the name, `Version x (Linux, GCC 14.2.0)`, one line about the program, the licence and copyright, the project URL (plain text: there is no way to open a link yet) and the folder of the settings and recovery copies (read once, when the dialog is built; shown as UTF-8 through `u8string()`). **Close** and Escape close it. **Depends on:** `liteui.hpp`, `core/info/app_info.hpp`, `io/config_folder.hpp`, `state/app_state.hpp`, `ui/widgets/button.hpp`. Needs UI. **Test:** none (the overlay is in `cases/overlays.inc`).

### `ui/panels/recovery_dialog.hpp`
`class RecoveryDialog`: the start-up question after a crash, a modal layer like `ConfirmDialog` shown while `Overlay::Recover` is open (zIndex 195). The text is `recoverycmd::question`; the buttons are Recover, Discard and Not now (`recoverycmd::*`); Escape is "not now" (`AppState::dismissTopOverlay`). Pinned. **Depends on:** `liteui.hpp`, `state/app_state.hpp`, `state/autosave.hpp`, `state/recovery_commands.hpp`, `ui/widgets/button.hpp`. Needs UI. **Test:** none.

### `ui/panels/new_document_dialog.hpp`
The "New document" dialog: a modal overlay like the confirm dialog (`zIndex` 150, panel an ordinary child, shown while `Overlay::NewDialog` is open).

**Depends on:** `liteui.hpp`, `state/app_state.hpp`, `core/document/page_size.hpp`, `ui/damage_poller.hpp`, `ui/widgets/button.hpp`; std: `<functional>`, `<memory>`, `<string>`. Needs UI. **Test:** none (`parsePageSize` and `newDocument` are `cases/page.inc`).

**Types**

`class NewDocumentDialog`: `NewDocumentDialog(AppState& state, DamagePoller& damage)`, `View& view()`. Pinned in memory. The panel is 420 wide, padding `{18, 20, 18, 20}`, gap 14. Top to bottom: the heading "New document"; one button per `kPagePresets` entry (Letter, A4, HD, Square) that fills both fields; a row `Width [ ] Height [ ] px` with two 90 x 28 fields; a red message line; the buttons Create (blue) and Cancel.

**Behavior**
- The fields start at the **current page size** each time the dialog opens. They are refilled by a hidden 1 x 1 canvas whose damage watch runs every frame (the poller runs every watch, shown or not) and compares `state.overlays().openings(Overlay::NewDialog)` (the same trick as the color popup); it never reports damage, it is only a per-frame hook; the width field then takes keyboard focus. The fields can show the previous text for one frame.
- The message under the fields is live: empty while both fields parse with `parsePageSize`, otherwise `Width and height must be whole numbers from 1 to 8192.`
- Create (or Enter in a field) does nothing while a field is invalid; otherwise it calls `state.newDocument(w, h)` and closes the dialog. Cancel and Esc close it. There is no background option yet (the page is white).

---

## UI: platform adapters

The liteui implementations of the ports in [Core: ports](#core-ports-image-codec-and-clipboard). `ui/` is the one layer besides `app/` allowed to include `liteui.hpp`; `App` creates one of each and installs it into `state.ports`. Neither has unit tests (they need liteui's implementation); the fakes in `cases/ports.inc` check what depends on the ports.

### `ui/platform/liteui_image_codec.hpp`
`class LiteuiImageCodec : ImageCodec`, stateless, PNG and JPEG only (a BMP format is refused: `BuiltinFormatsCodec` takes those first). `decode` calls `liteui_image::decodeMemory` (PNG or JPEG by content, 16-bit PNG narrowed to 8, straight alpha) and moves the pixels into a `RasterImage`; `encode` builds an `ImageBuffer` (RGBA8, `rowStride` = width x 4) and calls `encodePngMemory` or `encodeJpegMemory(quality)`. Failures fill `error` with liteui's message, or a fixed one when it gives none. **Depends on:** `liteui.hpp`, `core/image/image_codec.hpp`; std: `<cstddef>`, `<cstring>`. Needs UI. **Test:** none.

### `ui/platform/liteui_clipboard.hpp`
`class LiteuiClipboard : ClipboardPort`, stateless, on liteui's clipboard *with its in-process fallback*: `hasImage` / `getImage` use `hasImageWithFallback` / `getImageWithFallback`; `setImage` returns `Failed` for an invalid image, `System` when `setImageWithFallback` says the OS took it, `ProcessOnly` otherwise (the copy is kept in-process, so a paste inside this program works); text goes through `setTextWithFallback` / `getTextWithFallback`, with `toLF` applied on read. **Depends on:** `liteui.hpp`, `core/clipboard/clipboard_port.hpp`. Needs UI. **Test:** none.

## UI: root, commands and window bindings

### `ui/root_view.hpp`
Top-level layout and wiring only. Pinned in memory (no copy or move).

**Depends on:** `liteui.hpp`, `state/app_state.hpp`, `ui/damage_poller.hpp`, and every panel header under `ui/panels/` (brush bar, canvas panel, color popup, confirm dialog, info bar, New dialog, palette bar, tool strip). Needs UI. **Test:** none.

**Types**

`class RootView`: `RootView(AppState& state, DamagePoller& damage)` (the poller goes to the palette bar, brush bar, canvas panel, color popup and New dialog; the other panels do not repaint on their own), `View& view()`. Members (the menus first, then, in construction order): `PaletteBar`, `BrushBar`, `InfoBar`, `ToolStrip`, `CanvasPanel`, `ColorPopup`, `NewDocumentDialog`, `ConfirmDialog`, then the `body_` row and the root `View`. The root is a full-width, full-height column. Its children, in order: the top bar (36, with the menu headers), the two bars (heights 48, 44); the `body_` row (full width, `flexGrow` 1: the tool strip, then the canvas, which takes the rest); the status bar `InfoBar` (28); the menu backdrop (90) and dropdowns (100); and last the three overlays (color popup 100/101, New dialog 150, confirm dialog 200). The overlays are absolute, so they take no space in the column. The copies keep the panels' lambdas, which point at the panel objects, so the panels must stay where they are.

### `ui/damage_poller.hpp`
Turns "has this canvas's picture gone stale?" checks into `CanvasDamage`. A canvas used to say so through `View::canvasDirtySource`, which liteui polled. A `CanvasDamage` is pushed instead: nothing repaints until someone calls `invalidate()` / `invalidateAll()` on it. Most canvases in this app (slider, brush preview, color button, the canvas panel) read state that has no place to push from (a getter, a revision number), so they still need a check that runs once per frame. This class is that one place. `App` owns one and runs `poll()` from `ui_.setPollHandler(...)`, which liteui calls once per frame **before** it reads any damage source. See architecture rule 19.

**Depends on:** `liteui.hpp`; std: `<functional>`, `<memory>`, `<utility>`, `<vector>`. Needs UI. **Test:** none.

**Types**

`class DamagePoller`: private state is a list of watches, each a check (a `changed` function or a `report` function) and the `CanvasDamage` it feeds.

**Functions**

**`std::shared_ptr<CanvasDamage> watch(std::function<bool()> changed)`**: registers `changed` and returns the damage to assign to `View::canvasDamage`: `v.canvasDamage = damage.watch([&] { return somethingChanged(); });`. Once per frame `changed` runs, and a true result calls `invalidateAll()` on the returned damage. `changed` may have side effects and may return false every time: it is then just a per-frame hook (the New dialog's probe, the color popup's refresh).

**`std::shared_ptr<CanvasDamage> track(std::function<void(CanvasDamage&)> report)`**: like `watch`, for a canvas that knows **where** it changed (a retained one). Once per frame `report` runs with the damage, and invalidates all of it, a rectangle of it, or nothing.

**`void poll()`**: runs every registered check in registration order, hidden views included. UI thread only. Wire it with `ui.setPollHandler`.

Both registering functions give the damage an empty `setNotify` callback: everything is invalidated on the UI thread inside the poll pass, so a wake would only schedule one more pass, and an own notify also stops liteui from installing its wake on this damage. The watches live as long as the poller, which must outlive the `LiteUI` it polls for and every view that holds one of its damages (`App` declares it before both).

### `ui/file_commands.hpp`
The file commands, shared by the buttons, the shortcuts and the "Save changes?" dialog, so they all behave the same. The pickers are modal and synchronous, so they are safe to call from a click or key handler.

**Depends on:** `liteui.hpp`, `state/app_state.hpp`, `ui/save_flow.hpp`. Needs UI. **Test:** none (the state logic is `cases/app_state.inc`).

**Functions**

**`inline bool saveCommand(AppState& state, JobDone onDone = {})`**: Save / Ctrl+S. Saves to `state.currentPath` without asking, at the quality and BMP type of the last Save As, when `hasSavePath()`; otherwise (no path, or an old `.litepaint`) asks where. False when nothing was started (a cancelled picker, or a file job running). `openCommand` now lists the picture types (`openFileTypes()`).

**`inline bool saveAsCommand(AppState& state)`**: Save As / Ctrl+Shift+S: always asks where.

**`inline void openCommand(AppState& state)`**: Open / Ctrl+O: `state.guard(...)` around the open picker, so it asks "Save changes?" first when dirty; a cancelled picker does nothing.

**`inline void newCommand(AppState& state)`**: New / Ctrl+N: `state.guard([&]{ state.openOverlay(Overlay::NewDialog); })`.

### `ui/save_flow.hpp`
**Depends on:** `liteui.hpp`, `state/app_state.hpp`. Needs UI. **Test:** none.

**Functions**

**`inline bool saveWithPicker(AppState& state, JobDone onDone = {})`**: shows the save picker (title "Save As", the name `suggestedSaveName(currentPath)`, the "Save as type" list `saveFileTypes()`: PNG, JPEG, Bitmap, GIF, TIFF, default extension `png`) and hands the picked path to `beginSave`, which saves at once or opens the Save options. `pickerFilters(types)` turns a `FileType` list into the picker's filters. False if the user cancelled or another file job is running.

### `ui/window_bindings.hpp`
Window-level input that no single view owns: file drops anywhere in the window, closing the window, and the keyboard shortcuts.

**Depends on:** `liteui.hpp`, `state/app_state.hpp` (which also brings in `kButtonZoomStep`), `core/tools/tool_registry.hpp`, `ui/file_commands.hpp`. Needs UI. **Test:** none.

**Functions**

**`inline void installWindowBindings(LiteUI& ui, AppState& state)`**
- Details: sets the window's file-drop handler (`openDroppedGuarded(state, paths)`; a drop on the toolbars, with no highlight), the close-request handler (`state.guard([&]{ ui.forceClose(); })`, so closing a window with unsaved work asks first and closes at once when there is nothing to lose), and registers the shortcuts below. The canvas has its own drop handler that does not stop propagation, so whether a canvas drop also reaches the window handler depends on liteui's event routing; if it does, the second call only repeats the first: a clean document opens the file twice (harmless), and a dirty one replaces its waiting "Save changes?" question with an identical one, so it is asked once. The shortcuts are app-global: no focused view is needed. `state` must outlive `ui`, because the handlers keep a reference to it.
- `window_bindings_detail::keyForLetter(char)` maps a tool's letter to liteui's `Key` (core knows the letter, liteui knows the key). Any capital `A` to `Z` works, so a new tool needs nothing here; anything else gives `Key::Unknown`. A `static_assert` checks that liteui's letter keys still run `A` to `Z` in order.

| Shortcut | Action |
|---|---|
| Ctrl + `=` / Ctrl + `-` | zoom in / out about the view center, x or / `kButtonZoomStep` |
| Ctrl + `1` | zoom 100% |
| Ctrl + `0` | fit the page to the view |
| Ctrl + `Z` / Ctrl + `Y` | undo / redo |
| `[` / `]` | brush width down / up one stop (`Brush::stepWidth`) |
| `B` `E` `L` `R` `O` `H` | select Pen, Eraser, Line, Rectangle, Ellipse, Hand (`toolKey`). Ignored while the color popup, the New dialog or the "Save changes?" dialog is open, because their text fields type letters |
| Ctrl + `N` | New (closes the color popup first) |
| Ctrl + `O` | Open (closes the color popup first) |
| Ctrl + `S` | Save (`saveCommand`) |
| Ctrl + Shift + `S` | Save As |
| `Esc` | `state.dismissTopOverlay()`: closes the overlay that is on top, one per press: the "Save changes?" question (as Cancel), then the New dialog, then the color popup |

The Ctrl+N/O/S shortcuts are ignored while `state.overlays().dialogOpen()` (the "Save changes?" question or the New dialog is up); the tool letters while `state.overlays().any()`. Holding Space to pan is not a shortcut: it is handled by the canvas while it has focus (see `canvas_panel.hpp`).

---

## Build

### `CMakeLists.txt`
Requires CMake 3.21 or newer and a C++23 compiler. Expects liteui at `third_party/liteui` (it provides `liteui::liteui`).

**Targets.**

| Target | Kind | What it is |
|---|---|---|
| `litepaint` | executable | every `.cpp` under `src/` outside `core/`, `io/` and `state/` (today `src/main.cpp` and `src/liteui_impl.cpp`); links `litepaint_core`, `litepaint_settings` and `litepaint_warnings` |
| `litepaint_core` | `STATIC` while a `.cpp` exists under `src/core/`, `src/io/` or `src/state/` (today `core/viewport/view_geometry.cpp`), otherwise `INTERFACE` | the include root `src/`, and the sources shared by the app and the tests. It must never include liteui |
| `litepaint_settings` | `INTERFACE` | liteui, Threads, and `/bigobj` on MSVC (`liteui_impl.cpp` compiles the whole liteui implementation in one object, and `main.cpp` is a header-only app in one object) |
| `litepaint_warnings` | `INTERFACE` | the compiler warning options for litepaint's own code (see `LITEPAINT_WARNINGS`), linked `PRIVATE` to `litepaint_core` (when static), `litepaint` and `litepaint_test` |
| `litepaint_test` | executable | `tests/litepainttests.cpp` and the `tests/cases/*.inc` files; links `litepaint_core`, `litepaint_warnings` and `Catch2::Catch2WithMain` only. Only exists when `LITEPAINT_TESTS` is ON |

**Options.**

| Option | Default | Meaning |
|---|---|---|
| `LITEPAINT_TESTS` | ON | build the tests |
| `LITEPAINT_WARNINGS` | ON | strict compiler warnings for litepaint's own targets: on GCC and Clang `-Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wsign-conversion -Wold-style-cast -Wdouble-promotion -Wformat=2 -Wimplicit-fallthrough -Wnon-virtual-dtor -Woverloaded-virtual`, on MSVC `/W4 /external:W0`. liteui's and (when fetched) Catch2's include directories are marked as system directories, so only litepaint's own code is judged |
| `LITEPAINT_WERROR` | OFF | make those warnings errors (`-Werror`, `/WX`). The `gcc-release-strict` preset sets it |
| `LITEPAINT_CLANG_TIDY` | OFF | run clang-tidy (`find_program`, required) on `litepaint_core`, `litepaint` and `litepaint_test` while building, with the checks in `.clang-tidy`. `liteui_impl.cpp` is skipped (`SKIP_LINTING`, CMake 3.27+) |
| `LITEPAINT_SANITIZE` | OFF | build the tests (not the app) with AddressSanitizer, and UBSan on GCC/Clang. On MSVC the `/RTC` runtime checks are removed from the Debug flags first, because they are incompatible with ASan |

**Sources.** `.cpp` files are found with a glob (`CONFIGURE_DEPENDS`) that is re-checked at every build, so adding one needs no CMake edit. Files under `src/core/`, `src/io/` and `src/state/` go to `litepaint_core`, everything else under `src/` to the executable. `src/liteui_impl.cpp` is the only file that defines `LITEUI_IMPLEMENTATION`.

**Compiler settings.** C++23, required. `compile_commands.json` is exported. MSVC links the runtime statically (`MultiThreaded`, or `MultiThreadedDebug` in Debug), so no Visual C++ Redistributable is needed, and compiles with `/utf-8`. The `/utf-8` option is added after liteui, so it applies to litepaint's targets only. On non-Windows the C language is enabled too, only for liteui's vendored Wayland protocol `.c` files.

**Windows icon.** If `packaging/windows/litepaint.rc` exists it is added to the executable, and it is rebuilt when `packaging/icons/litepaint.ico` changes.

**Install.** `install(TARGETS litepaint)` into the `bin` directory. On Linux, if they exist: `packaging/linux/litepaint.desktop` goes to `share/applications` and `packaging/icons/litepaint.png` to `share/icons/hicolor/256x256/apps`. There is currently no `packaging/` folder, so these are skipped.

**Packaging (Linux).** A `.deb` through CPack: `cpack --config <build dir>/CPackConfig.cmake -G DEB`, where `<build dir>` is the preset's build directory (for example `build/release`). Package name `litepaint`, prefix `/usr`, section `devel`, shared-library dependencies detected automatically, default `.deb` file name. `include(CPack)` must stay after the `install()` rules and the `CPACK_*` variables.

**Tests.** Catch2 v3 is taken from an installed package if there is one; otherwise v3.8.1 is downloaded with `FetchContent`. Every `tests/cases/*.inc` is found by a glob and listed in the executable as a header-only file (so IDEs show it, in a "cases" group); `tests/` is on the include path. Adding a test is a new `.inc` plus one `#include` in `tests/litepainttests.cpp`, with nothing to change here (the cases themselves are listed in [testing.md](testing.md)). CTest runs each Catch2 case on its own as `litepaint_<case name>` with a 120-second timeout, and each case's Catch2 tag becomes a CTest label (`ctest -L viewport`, `ctest -L io`, `ctest -R "undo"`). The helper function `litepaint_enable_sanitizers(target env_var [NO_LEAK_CHECK])` adds the sanitizer flags to a test target and returns the extra `ENVIRONMENT` entry the CTest tests need (`ASAN_OPTIONS=detect_leaks=0` with `NO_LEAK_CHECK` on non-MSVC; no current target uses it).

### `CMakePresets.json`
Ready-made configure, build and test presets (schema version 3, which needs CMake 3.21). Use them as `cmake --preset <name>`, `cmake --build --preset <name>` and `ctest --preset <name>`. All presets use the Ninja generator.

**Hidden base presets**

| Name | What it sets |
|---|---|
| `windows-base` | usable only when the host is Windows; `cl.exe` as the C++ compiler; architecture `x64` and toolset `host=x64` with strategy `external` |
| `linux-base` | usable only when the host is Linux; `gcc` as the C compiler (for liteui's `.c` files) and `g++` as the C++ compiler |

The `external` strategy means CMake does not set up the MSVC environment itself: run the Windows presets from a shell where `cl.exe` is already on `PATH` (an x64 Native Tools or Developer prompt).

**Configure presets** (each has a build preset of the same name)

| Name | Inherits | Build directory (under `build/`) | Cache variables |
|---|---|---|---|
| `msvc-debug` | `windows-base` | `debug` | `CMAKE_BUILD_TYPE=Debug` |
| `msvc-release` | `windows-base` | `release` | `CMAKE_BUILD_TYPE=Release` |
| `msvc-debug-profile` | `msvc-debug` | `debug-profile` | `LITEUI_PROFILE=ON` |
| `msvc-release-profile` | `msvc-release` | `release-profile` | `LITEUI_PROFILE=ON` |
| `msvc-debug-asan` | `msvc-debug` | `debug-asan` | `LITEPAINT_SANITIZE=ON` |
| `gcc-debug` | `linux-base` | `debug` | `CMAKE_BUILD_TYPE=Debug` |
| `gcc-release` | `linux-base` | `release` | `CMAKE_BUILD_TYPE=Release` |
| `gcc-debug-profile` | `gcc-debug` | `debug-profile` | `LITEUI_PROFILE=ON` |
| `gcc-release-profile` | `gcc-release` | `release-profile` | `LITEUI_PROFILE=ON` |
| `gcc-release-strict` | `gcc-release` | `release-strict` | `LITEPAINT_WERROR=ON` |
| `gcc-debug-asan` | `gcc-debug` | `debug-asan` | `LITEPAINT_SANITIZE=ON` |

The MSVC and GCC presets share build directory names; that is fine because only one family is usable on a given host.

**Test presets.** `test-base` (hidden) prints output for failing tests, sets a default timeout of 300 seconds and makes `ctest` fail when no tests are found (for example when configured with `LITEPAINT_TESTS=OFF`). Presets `msvc-debug`, `msvc-release`, `gcc-debug`, `gcc-release` and `gcc-release-strict` inherit it for the matching configure preset; `msvc-debug-asan` and `gcc-debug-asan` also exclude tests labeled `golden`. There are no test presets for the profile builds. The 300 seconds only applies to tests without their own timeout, and every case already has 120 seconds from `CMakeLists.txt`.

**Mismatches to know about.** (The `*-asan` presets used to set a misspelled variable, `LITEROOM_SANITIZE`, and so built without sanitizers; they now set `LITEPAINT_SANITIZE`.)
- No test uses the `golden` label, so the exclude filter does nothing.
- `LITEUI_PROFILE` is not read by the root `CMakeLists.txt`; it is passed through to liteui.

### `.clang-tidy`
The clang-tidy configuration for litepaint's own code: `bugprone-*`, `clang-analyzer-*` and `concurrency-*`, minus three `bugprone` checks that are style noise here (`easily-swappable-parameters`, `narrowing-conversions` which `-Wconversion` already covers, and `incorrect-roundings` which flags `static_cast<int>(x + 0.5f)` on values that are never negative). Every finding is an error, so the set must stay at zero. `HeaderFilterRegex` limits it to litepaint's own `src/` and `tests/`. Run it with `-DLITEPAINT_CLANG_TIDY=ON`.

### `.github/workflows/build.yml`
The CI. A build matrix (`windows-latest`: `msvc-debug`, `msvc-release`; `ubuntu-latest`: `gcc-debug`, `gcc-release`, `gcc-release-strict` for warnings as errors, and `gcc-debug-asan` for the unit tests under AddressSanitizer and UBSan), each configuring, building and running `ctest` with its preset. A separate `lint` job runs clang-tidy (`-DLITEPAINT_CLANG_TIDY=ON` on `gcc-debug`), so a new clang-tidy release cannot block the builds. The Linux jobs use GCC 14.

### `ui/widgets/topbar.hpp`, `ui/widgets/menu_model.hpp`, `ui/widgets/menubar.hpp`, `ui/app_menus.hpp`

The window has no native title bar (`App` passes `hideTitlebar = true`). `makeTopBar(title, leading, onDragPress)` builds the 36-pixel bar: the menu headers (`leading`), the title as the window-drag area (double press toggles maximize), and the minimize / maximize / close buttons. `menu_model.hpp` holds the data (`MenuItem`, `Menu`, `MenuState`); `menubar.hpp` turns it into Views (`makeMenuHeaders`, `addMenuOverlay`) and binds accelerators (`installMenuShortcuts`). `app_menus.hpp` declares Paint's menus (File, Edit, View, Tool). An item's `enabled` greys it out and also stops its shortcut. An item shows ONE key (`key`, `mods`) and may bind more through **`aliases`** (a `std::vector<KeyEvent>`, never shown): Save As is F12 with Ctrl+Shift+S, Zoom In is Ctrl+PgUp with Ctrl+= and Ctrl+Shift+=. `menu_detail::acceleratorText(key, mods)` is the text of any key ("Ctrl+Shift+S"); `duplicateAccelerators(menus)` lists every key bound by two items (aliases included), and `installMenuShortcuts` asserts it is empty, because liteui gives a key to the FIRST shortcut registered for it and never to a second. Two optional hooks, set after construction, make an item live: **`labelFn`** (read every time the menu draws, replacing `label`) and **`visible`** (when it returns false the item, or separator, leaves the menu and its gap with it). The File menu uses them for the recent files: after Save As, a separator and ten slots ("1  name.png" ... "10  ...", `RecentFiles::label(i)`) shown only while the list has that many entries, so with no history the menu is as it was; clicking one calls `openRecentGuarded`. Escape closes an open menu before it closes an overlay (`window_bindings.hpp`). **Depends on:** `liteui.hpp`, `state/app_state.hpp`, `core/tools/tool_registry.hpp`. Needs UI. **Test:** none.

### Additions (staged shapes, Curve, Polygon)

- `core/tools/tool.hpp`: `ToolId::Curve` and `ToolId::Polygon`; `Tool::hover(ctx, pos, info)` (pointer moved with no gesture running) and `Tool::hasPending()` (work that is not an undo step yet).
- `core/tools/overlay.hpp`: `OverlayItem` and `ToolOverlay` compare with `==`; `ToolOverlay::bounds()`.
- `core/tools/shape_style.hpp`: `ShapeStyle`, `kShapeMinDrag`.
- `core/tools/staged_edit.hpp`: `StagedEdit`, the two painters and the open edit of a shape that is still editable: `begin`, `takeOff`, `commit`, `abort`, `alive`. When the picture is replaced or Clear closes the edit, `alive()` is false and commit/abort do nothing, so a stale tool cannot touch another edit.
- `core/tools/box_shape_paint.hpp`: `shape::paintBoxShape`, `pixelBox`, `centerBox`, `smoothOutline`.
- `core/tools/box_handles.hpp`: the eight handles, `grabBox` (hit test, reach `kHandleHit` in screen units) and `dragBox` (resize, flip, move).
- `core/tools/box_shape_tool.hpp`: `BoxShapeTool`, editable until committed (see the class comment).
- `core/tools/curve_tool.hpp`: `CurveTool`, `shape::flattenCubic`, `shape::quadToCubic`.
- `core/tools/polygon_tool.hpp`: `PolygonTool`.
- `state/app_state.hpp`: `finishToolWork()`, `canUndo()`, `canRedo()`, `clearCanvas()`, `adoptPicture()` (settles the tool, then adopts a picture loaded on a worker); `undo()` drops pending tool work first.
- `ui/panels/canvas_overlay.hpp`: `drawToolOverlay`, `overlayDamage`; `CanvasDamageTracker::currentOverlay()`; `CanvasGesture::hover`.


## core/selection/

- `selection_mask.hpp`: `SelectionMask`, a clipped box plus one byte per pixel; `rect`, `polygon` (free-form), `inverted`.
- `floating_selection.hpp`: `FloatingSelection`, lifted or pasted pixels painted into an open `Artwork` edit; `lift`, `paste`, `moveTo`, `stamp` (Ctrl and Shift drag), `setTransparent`, `commit`, `cancel`, `erase`.
- `core/tools/select_tool.hpp`: `SelectTool`, rectangle selection (move, Ctrl copy, Shift trail, Delete, Enter, Esc).
- `state/selection_commands.hpp`: Select All, Invert Selection, Crop to Selection, Transparent Selection. `ReplaceBitmapCommand` (history.hpp) and `Artwork::replaceBitmap` make a size change one undo step.
- `core/selection/transform.hpp`: exact rotate, flip and invert colors (`Transform`, `transformed`).
- `core/tools/select_tool_commands.hpp`: `SelectTool`'s menu commands (invert, transform, crop, copy, paste). `FreeSelectTool` is the free-form variant.
- `core/selection/handles.hpp`: the eight stretch handles (`handleAt`, `stretched`); `FloatingSelection::resize` resamples.
- Right click on the canvas with a selection tool: `openSelectionMenu` (state/selection_commands.hpp).
- `ui/selection_file_commands.hpp` (Copy To / Paste From pickers) and `ui/panels/ribbon_clipboard.hpp` (Paste, Cut, Copy).
- `state/image_commands.hpp` and `core/document/page_transform.hpp` (rotate, flip, invert the whole picture or the selection), `ui/panels/ribbon_image.hpp` (Crop, Rotate, Invert).
- Resize and Skew:** `core/document/resize_skew.hpp` (`ResizeForm`, `resized` by area averaging, `skewed` by whole-pixel shifts), `resizeSkewImage` (state/image_commands.hpp), `ui/panels/resize_dialog.hpp`.
- Canvas handles:** `core/document/canvas_resize.hpp` (`CanvasResize`: handle hit test and drag size), `beginCanvasResize` / `commitCanvasResize` / `addCanvasResizeOverlay`, wired in `canvas_panel.hpp` and `canvas_damage.hpp`.
- Properties:** `core/document/properties.hpp` (`Unit`, `showLength`, `readLength`, `blackAndWhite`), `applyProperties`, `ui/panels/properties_dialog.hpp`. None of these three act while there is a selection.
