<p align="center">
  <img src="packaging/icons/litepaint.png" width="128" alt="LitePaint icon">
</p>

<h1 align="center">LitePaint</h1>

<p align="center">A lightweight paint program in C++23, built on <a href="third_party/liteui">LiteUI</a>. No frameworks. Targets Windows and Linux (Wayland).</p>

<p align="center">
  <img src="docs/screenshot.png" width="720" alt="LitePaint window: toolbars, tool strip and a blank page">
</p>

## What it does today

- **Six tools:** pen, eraser, line, rectangle, ellipse and hand. Shapes are drawn on the picture as you drag; hold **Shift** to constrain (45-degree lines, squares, circles) and **Alt** to draw from the center.
- **Color:** a picker popup (saturation/value square, hue bar, hex field), ten swatches, and the last ten colors you drew with.
- **Brush:** size from 1 to 100 and opacity from 5% to 100%, with a live preview of the brush at the current zoom. The pen draws smoothed, anti-aliased lines; the eraser and shapes have hard pixels like classic Paint (**Tool, Smooth Edges** turns on anti-aliasing for them).
- **Any picture size** from 1 x 1 to 8192 x 8192 pixels, with presets (Letter, A4, 1920 x 1080, square).
- **View:** wheel zoom about the pointer, middle or right drag to pan, scrollbars, Fit and 100%, and a status bar with the cursor position in document units.
- **A real bitmap:** the picture is pixels, drawn on the GPU as textures. Zoomed in you see hard pixels; zoomed out it is filtered. While you draw only the box that changed is copied and repainted.
- **Undo and redo**, one step per stroke, shape or Clear: at most 50 steps and 256 MB of history, and only the 128 x 128 squares you touched are kept.
- **Files:** open and save **PNG** and **JPEG** (by the file name; the default is PNG). Old `.litepaint` files still open, as pictures ([docs/file-format.md](docs/file-format.md)). Saving is atomic, so a failed save never damages your file. Drop a picture on the window to open it. The app asks "Save changes?" before anything that would discard your work, including closing the window.

The picture is opaque (like classic Paint): the eraser paints white and there is no transparency yet. There is no fill, text, selection or layers yet.

## Keys and mouse

| | |
|---|---|
| `B` `E` `L` `R` `O` `H` | pen, eraser, line, rectangle, ellipse, hand |
| `[` / `]` | smaller / larger brush |
| `Ctrl+N` `Ctrl+O` | new document, open |
| `Ctrl+S` / `Ctrl+Shift+S` | save (asks only the first time) / save as |
| `Ctrl+Z` / `Ctrl+Y` | undo / redo |
| `Ctrl+=` `Ctrl+-` `Ctrl+1` `Ctrl+0` | zoom in, zoom out, 100%, fit |
| `Space` + drag | pan (while the canvas has focus; the hand tool always works) |
| `Esc` | close the open popup or dialog |
| Mouse wheel | zoom about the pointer |
| Middle or right drag | pan |

The tool letters are ignored while a popup or dialog with a text field is open, so you can type a hex color without changing tools.

## Building

You need:

- CMake 3.21 or newer and Ninja
- a C++23 compiler: MSVC (Visual Studio 2022 or newer) on Windows, GCC on Linux
- `git` and network access the first time, to fetch the Catch2 test framework (skip it with `-DLITEPAINT_TESTS=OFF`)

LiteUI is included in `third_party/liteui`; there is nothing else to install on Windows. On Linux the app targets Wayland.

**Windows.** Open an *x64 Native Tools Command Prompt for VS* (the presets expect `cl.exe` on the `PATH`), then:

```
cmake --preset msvc-debug
cmake --build --preset msvc-debug
build\debug\litepaint.exe
```

**Linux.**

```
cmake --preset gcc-debug
cmake --build --preset gcc-debug
./build/debug/litepaint
```

Use `msvc-release` or `gcc-release` for an optimized build. On Linux, `cpack --config build/release/CPackConfig.cmake -G DEB` after a release build makes a `.deb`.

So far the app has been built and run on Windows; the Linux build is a target but has not been checked yet (see the [plan](docs/plan.md), Phase 0).

## Tests

The unit tests cover everything that does not need a window: the drawing model, the tools, the color maths, the viewport, the file format and the application state.

```
ctest --preset msvc-debug        (or gcc-debug)
```

Run one group by its tag, for example `ctest --preset msvc-debug -L tools`. Three more checks have presets or switches: `cmake --preset gcc-release-strict` (warnings as errors), `cmake --preset gcc-debug-asan` (the tests under AddressSanitizer and UBSan) and `-DLITEPAINT_CLANG_TIDY=ON` (clang-tidy while building); CI runs all three. They are described under "Checks" in [docs/architecture.md](docs/architecture.md). See [docs/testing.md](docs/testing.md) for the tags and what each test checks. Things that need a window are checked by hand from a checklist (`docs/manual-tests.md`, still to be written).

## How the code is organized

```
src/core/    pure logic, no UI: drawing, tools, color, brush, viewport
src/io/      the .litepaint file format
src/state/   the application state: document, tools, dialogs, status text
src/app/     the App: wires the state, the root view and the window together
src/ui/      everything that touches LiteUI: panels, widgets, popups, shortcuts
tests/       Catch2 unit tests
docs/        the documentation below
```

`core/` and `io/` never include the UI library, which is what keeps them testable.

## Documentation

| | |
|---|---|
| [docs/architecture.md](docs/architecture.md) | how the code fits together and the rules that keep it that way |
| [docs/headers.md](docs/headers.md) | one entry for every source file: constants, types, functions |
| [docs/testing.md](docs/testing.md) | running the tests, and what each case checks |
| [docs/file-format.md](docs/file-format.md) | the old `.litepaint` format (opened, no longer written) |
| [docs/plan.md](docs/plan.md) | the plan from here to MS Paint parity|
| [docs/decisions.md](docs/decisions.md) | the design decisions the plan depends on, and what was built |
| [docs/manual-tests.md](docs/manual-tests.md) | the checks that need a window, a GPU or your eyes |
| [docs/known-issues.md](docs/known-issues.md) | known gaps |

## Status

Phase 1 of the [plan](docs/plan.md), the raster engine, is built: the picture is a bitmap, drawn with a pixel engine (hard and anti-aliased lines, rectangles and ellipses), undone through rectangle deltas, shown through tiled GPU textures, and saved as PNG or JPEG. **It has been built and tested on Linux without a window**: the engine and all 471 unit tests are checked, but the display (texture upload, tile seams, frame times) needs the checks in [docs/manual-tests.md](docs/manual-tests.md) on a real machine. Next is Phase 2, the two-color model, tool API v2 and the ribbon.
