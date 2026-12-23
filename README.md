<p align="center">
  <img src="packaging/icons/litepaint.png" width="128" alt="LitePaint icon">
</p>

<h1 align="center">LitePaint</h1>

<p align="center">A lightweight paint program in C++23, built on <a href="third_party/liteui">LiteUI</a>. No frameworks. Targets Windows and Linux (Wayland).</p>

<p align="center">
  <img src="docs/screenshot.png" width="720" alt="LitePaint window: toolbars, tool strip and a blank page">
</p>

## What it does

LitePaint is modelled on Microsoft Paint: a bitmap you draw on with two colors (left button Color 1, right
button Color 2), a ribbon, and Paint's keys.

- **Tools:** pen, pencil, eraser, fill, color picker, magnifier, line, curve, polygon, 20 editable shapes,
  rectangle and free-form selection, text, and hand. Every stroke is one undo step (50 steps).
- **Selection and clipboard:** move, copy, stretch, rotate, flip, crop; cut, copy and paste with other programs.
- **Image menu:** crop, rotate, flip, resize and skew, properties, and resizing the page by its edges.
- **Layers and transparency** (PNG alpha, OpenRaster layers), rulers, gridlines, a thumbnail and zoom from 5% to 3200%.
- **Files:** PNG, JPEG, BMP, GIF, TIFF and OpenRaster, opened and saved by the file name; old `.litepaint`
  files still open. Saving is atomic, and a crash leaves a recovery copy that is offered at the next start.
- **Any picture size** from 1 x 1 to 8192 x 8192 pixels.

The full list is in the [changelog](CHANGELOG.md); how to use it is in the [user guide](docs/user-guide.md),
with every keyboard shortcut. Not there yet: Paint's nine brushes and textured shape styles.

## Running it

```
litepaint                  a blank page
litepaint picture.png      open a picture
litepaint --help           the options
```

Releases are on the [releases page](https://github.com/IAmTheFool/litepaint/releases): a Windows installer
(which can add LitePaint to the *Open with* list of pictures) and a zip, and on Linux a `.deb` (which adds a
desktop entry, so *Open with* works in the file manager) and a tarball.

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


## Tests

The unit tests cover everything that does not need a window: the drawing model, the tools, the color maths, the viewport, the file format and the application state.

```
ctest --preset msvc-debug        (or gcc-debug)
```

Run one group by its tag, for example `ctest --preset msvc-debug -L tools`. Three more checks have presets or switches: `cmake --preset gcc-release-strict` (warnings as errors), `cmake --preset gcc-debug-asan` (the tests under AddressSanitizer and UBSan) and `-DLITEPAINT_CLANG_TIDY=ON` (clang-tidy while building); CI runs all three. They are described under "Checks" in [docs/architecture.md](docs/architecture.md). See [docs/testing.md](docs/testing.md) for the tags and what each test checks. Things that need a window are checked by hand from a checklist ([docs/manual-tests.md](docs/manual-tests.md)).

## How the code is organized

```
src/core/    pure logic, no UI: drawing, tools, color, brush, viewport
src/io/      files: PNG and the other formats, the old .litepaint, settings, recovery copies, the command line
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
| [docs/user-guide.md](docs/user-guide.md) | how to use LitePaint, and every shortcut |
| [CHANGELOG.md](CHANGELOG.md) | what changed in each release |
| [docs/architecture.md](docs/architecture.md) | how the code fits together and the rules that keep it that way |
| [docs/headers.md](docs/headers.md) | one entry for every source file: constants, types, functions |
| [docs/testing.md](docs/testing.md) | running the tests, and what each case checks |
| [docs/file-format.md](docs/file-format.md) | the old `.litepaint` format (opened, no longer written) |
| [docs/plan.md](docs/plan.md) | the plan from here to MS Paint parity|
| [docs/decisions.md](docs/decisions.md) | the design decisions the plan depends on, and what was built |
| [docs/manual-tests.md](docs/manual-tests.md) | the checks that need a window, a GPU or your eyes |
| [docs/known-issues.md](docs/known-issues.md) | known gaps |

