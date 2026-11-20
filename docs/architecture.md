# Architecture

## Layout

```
src/
├── main.cpp          only .cpp in the app; defines LITEUI_IMPLEMENTATION
├── app/              App and AppState: wires everything together
├── ui/               everything that touches liteui widgets
│   ├── panels/       one class per screen region (toolbars, canvas); members of RootView
│   └── widgets/      reusable widgets, as plain functions returning a View
├── core/             pure logic, never includes liteui.hpp
│   ├── color/        Rgba8 (core's own color; ui/color_convert.hpp maps it to liteui's Color)
│   ├── geometry/     Point
│   ├── document/     Stroke, Drawing (strokes, undo/redo, revision)
│   ├── brush/        Brush, palette, size presets
│   ├── viewport/     zoom, scroll, scrollbar and pan math
│   └── notice/       short-lived messages
├── io/               .litepaint file format, file names (core only)
└── workers/          background threads (when needed)
tests/                Catch2 tests, one .inc file per domain in cases/
third_party/liteui/   liteui.hpp, its CMake wrapper, vendored Wayland protocols
```

## Rules

1. Dependencies point one way: `main → app → ui → core`. `io` and `workers` depend on `core` only; `app` may use `io`.
2. `core/` and `io/` never include `liteui.hpp`, so they stay testable without a window.
3. Organize by domain (`core/viewport/`, `core/document/`), not by type. No `utils/` folder.
4. One `AppState`, one `App`. Panels receive state by reference and never own global state.
5. Modules start header-only (`.hpp`, everything defined in-class or `inline`), and `src/` is the include root: `#include "ui/widgets/button.hpp"`. When a header passes roughly 300 lines, move its definitions into a `.cpp` beside it; any `.cpp` under `src/` is picked up by the CMake glob.
6. `#define LITEUI_IMPLEMENTATION` appears in exactly one `.cpp`, `main.cpp`.
7. UI changes the app through named operations (`drawing.beginStroke()`, `drawing.undo()`, `state.openFile()`), never by editing core data structures field by field, and never through globals.
8. Repaint is driven by revision counters (`Drawing::revision()`, `Viewport::revision()`): a canvas compares revisions in its dirty source. Handlers never set a dirty flag.
9. liteui copies a `View` when it is added to a parent, so widgets are functions returning a `View`, not classes. A class (and `= delete` copy) is only for objects whose lambdas capture `this`: `RootView` and the panels.
10. Any `static_assert` tying a core constant to liteui (e.g. `kScrollbarSize == kScrollbarThickness`) lives in `ui/`, not `core/`.

## Adding things

| To add | Where | Also |
|--------|-------|------|
| Feature logic | `src/core/<domain>/` | test cases in `tests/cases/<domain>.inc` and one `#include` in `tests/litepainttests.cpp` |
| A panel | `src/ui/panels/<name>.hpp`, as a member of `RootView` | a field in `AppState` if it needs state |
| A reusable widget | `src/ui/widgets/<name>.hpp`, a function returning `View` | follow `makeButton` |
| A tool (eraser, line, ...) | a `Tool` type in `src/core/tools/`, selected by a field in `AppState` | the canvas panel routes pointer events to it |
| Settings / file I/O | `src/io/` | depends on `core/` only |
| Background work | `src/workers/` | depends on `core/` only |

Free functions defined in a header must be `inline`.

## Tests

Tests cover `core/`, `io/` and `app/app_state.hpp`, because none of them include liteui. Any `.cpp` under `src/core/` or `src/io/` is compiled into both the app and the test executable, so it must not include `liteui.hpp`.
