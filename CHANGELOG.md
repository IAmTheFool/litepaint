# Changelog

All notable changes to LitePaint are written here. The format follows
[Keep a Changelog](https://keepachangelog.com/en/1.1.0/), and the version numbers are
[Semantic Versions](https://semver.org/). The release workflow publishes the section of the tag it is run
for as the release notes (`.github/release/release_notes.py`), so a release needs a section named like its tag.

To make a release: move what is under *Unreleased* to a new `## [x.y.z] - date` section, set the same
version in `project(litepaint VERSION x.y.z)` in `CMakeLists.txt`, and tag `vx.y.z`.

## [Unreleased]

## [0.2.0] - 2026-12-23

Everything since 0.1.0. LitePaint was a stroke-based sketch pad; it is now a bitmap editor modelled on
Microsoft Paint.

### Added

- **Opening files from outside.** `litepaint picture.png` opens a picture, `--help` and `--version` print
  and exit. On Windows the installer can add LitePaint to the *Open with* list of PNG, JPEG, BMP, GIF, TIFF
  and OpenRaster files (an option, off the default apps' way); on Linux the desktop entry claims the same
  types, so *Open with* works in the file manager.
- **Help, About LitePaint:** version, what built it, licence, project page and the folder where settings
  and recovery copies are kept.
- **A user guide** ([docs/user-guide.md](docs/user-guide.md)) and this changelog, installed with the program.
- **Tools:** Pencil, Eraser (the right button erases only Color 1), Fill with color, Pick color,
  Magnifier, Curve, Polygon, Select, Free-form select, Text and Hand next to the Pen. The Shapes gallery
  has 20 shapes, each with an outline and a fill, handles to move and resize them before they are kept,
  and Shift and Alt to constrain or draw from the center.
- **Two colors.** The left button draws with Color 1 and the right with Color 2; an Edit Colors dialog
  (spectrum, RGB, HSL, hex, 16 custom colors) and Paint's palette.
- **A ribbon** with Home, View and Text tabs, and tooltips that show the shortcut.
- **Selection and clipboard.** Rectangle and free-form selections with marching ants, move, copy
  (Ctrl) and trail (Shift), stretch, rotate, flip, transparent selection, Select All, Invert Selection,
  Crop, Delete; Cut, Copy and Paste with other programs (asks before enlarging a smaller picture);
  *Copy To* and *Paste From* a file; a right-click menu.
- **Image menu.** Crop, rotate and flip the whole picture, *Resize and Skew*, *Properties* (size in pixels,
  inches or centimeters, black and white), invert colors, and resizing the page by dragging its edges.
- **Text tool** with font, size, bold, italic, underline and strike-through, a transparent or opaque
  background, a multi-line editor, dead keys and input methods.
- **Layers and transparency.** A Layers panel (add, delete, duplicate, reorder, hide, opacity, merge down,
  flatten), a transparent background switch, a checkerboard, and PNG with alpha.
- **File formats.** Open and save PNG, JPEG, BMP (24-bit, 256 colors, 16 colors, monochrome), GIF (first
  frame), TIFF and OpenRaster (`.ora`, keeps layers). *Save As* has a type list and asks the JPEG quality
  or the BMP type; the File menu lists the last 10 files.
- **View.** Rulers, gridlines from 400%, a thumbnail navigator, a status bar with the cursor position,
  selection and picture size, memory in use and a zoom slider.
- **Crash recovery and settings.** A copy of a picture with unsaved changes is kept in the background; if
  the program ends abnormally it offers to recover it at the next start. The last folder, recent files,
  custom colors, wheel mode and smoothing are remembered.
- **Paint's shortcuts:** F12 Save As, Ctrl+E Properties, Ctrl+W Resize and Skew, Ctrl+PgUp and Ctrl+PgDn
  zoom, Ctrl+R rulers, Ctrl+G gridlines, and tool letters.

### Changed

- The picture is a bitmap, not a list of strokes. Undo keeps 50 steps within 256 MB and stores only the
  squares you touched.
- The eraser and the shapes have hard edges like Paint's (turn on *Tool, Smooth Edges* for the old look);
  the pen stays smooth.
- Files save as PNG by default. Old `.litepaint` files still open, as pictures, and are never written.
- The right mouse button now draws with Color 2. Pan with the middle button, Space, the scroll bars or the
  Hand tool; the wheel scrolls and Ctrl+wheel zooms (*View, Wheel Zooms* restores the old wheel).
- A fill on a 4096 x 4096 picture takes about 200 ms instead of about 500 ms.
- The window now starts at the right zoom on a high-DPI display.
- The installer and the Linux desktop entry are named LitePaint (they said Litepaint).

### Fixed

- Save no longer overwrites an old `.litepaint` file with PNG data: it asks where to save instead.
- A second finger or pen no longer moves the view or ends a drag that another pointer started.

## [0.1.0] - 2026-11-22

The first release: a small sketch pad.

### Added

- Pen, eraser, line, rectangle, ellipse and hand tools; shapes constrain with Shift and draw from the
  center with Alt.
- A color picker, ten swatches and the last ten colors; brush size 1 to 100 and opacity 5% to 100%.
- Pictures from 1 x 1 to 8192 x 8192 pixels, with presets.
- Wheel zoom about the pointer, panning, scroll bars, Fit and 100%, and a status bar.
- Undo and redo (50 steps), open and save PNG and JPEG, drag a file onto the window to open it, and a
  *Save changes?* question before anything that would lose work.

[Unreleased]: https://github.com/IAmTheFool/litepaint/compare/v0.2.0...HEAD
[0.2.0]: https://github.com/IAmTheFool/litepaint/compare/v0.1.0...v0.2.0
[0.1.0]: https://github.com/IAmTheFool/litepaint/releases/tag/v0.1.0
