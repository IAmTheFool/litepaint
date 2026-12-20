# The .litepaint file format

**LitePaint no longer writes this format.** It saves PNG or JPEG. 
This page describes what the program still
READS: old files are opened by drawing their strokes onto a white page of the
file's size, through the same smoothing and line code the pen uses, and the
result is an ordinary picture (the strokes cannot be edited afterwards, and the
undo history starts empty). A file is recognised by its first bytes
(`LITEPAINT`), never by its name, so an old file with a `.png` name still opens.
Saving the opened picture writes a PNG next to it; the original is not touched.

Plain text, whitespace-separated, so a file can be read and diffed by hand.
Read by `src/io/litepaint_import.hpp`.

## Version 3 (`LITEPAINT3`), the newest version

```
LITEPAINT3
<width> <height>
<strokeCount>
<mode> <r> <g> <b> <a> <strokeWidth> <pointCount>
<x> <y>
<x> <y>
...
```

The last block repeats once per stroke (`<mode> <r> <g> <b> <a> <strokeWidth> <pointCount>`, then one `<x> <y>` line per point).

| Field | Meaning | Range |
|---|---|---|
| `width`, `height` | page size in document units | whole numbers, 1 to 8192 |
| `mode` | how the stroke combines with what is under it: `0` normal (paints its color), `1` erase (removes what is under it) | `0` or `1`; any other value rejects the file |
| `r g b a` | stroke color, `a` is the opacity. An erase stroke carries the page color; it is drawn as an opaque stroke of the page color | 0 to 255 (values outside are clamped on read) |
| `strokeWidth` | brush width in document units | finite number |
| `x y` | a point in document units (not scaled by zoom) | finite numbers |

Example, a 640 x 480 page with one stroke of two points:

```
LITEPAINT3
640 480
1
0 10 20 30 255 4 2
1.5 2
3 4.25
```

Numbers are written in the shortest form that reads back as exactly the same
float, so a save followed by an open loses nothing. Every line ends with a
newline, the last one included.

## Numbers and spacing

- Words are separated by any amount of ASCII whitespace (space, tab, newline,
  CR, VT, FF), so Windows line endings and hand-aligned columns are fine. A
  non-ASCII space or a NUL byte is not whitespace.
- A number must be a plain decimal from its first character to its last.
  Integers are digits with an optional leading `-` (counts have no sign).
  Floats are decimal with an optional exponent (`1.5`, `-2.25`, `1e-07`, `-0`).
  Refused: a leading `+`, hexadecimal (`0x10`), a suffix (`12abc`, `1.5f`), a
  decimal comma, `nan`, `inf`, a number a float cannot hold (`1e999`), and an
  empty word.
- No word may be longer than 64 characters.
- The numbers are written and read the same way whatever the language and region
  settings of the machine, so a file written on one machine opens on any other.

A shape (line, rectangle, ellipse) is an ordinary stroke in this file: there is
no shape type. The eraser writes strokes with `mode` 1. Strokes are stored in
the order they were drawn; the first is at the bottom.

## Version 2 (`LITEPAINT2`), read only

The same, without the `<mode>` column: every stroke is a normal stroke. A white
stroke in a version 2 file may have been made by the old eraser, but it cannot be
told from a white pen stroke, so it opens as a normal stroke (it looks the same).
It is still opened.

## Version 1 (`LITEPAINT1`), read only

The same, without the `<width> <height>` line. It means the default page,
816 x 1056. It is still opened.

## Reading

- The whole file must parse, or nothing changes: a file with a bad magic, a bad
  or out-of-range size, an unknown stroke mode, a number that breaks the rules
  above, a non-finite number or a truncated stroke list is rejected and the open
  document stays as it was.
- The file must be exactly what its counts say. It is refused when it stops
  short anywhere, including inside its last number (`4.25` cut to `4.2` is still
  a number, so the last number must be followed by whitespace), and when anything
  but whitespace follows the last stroke. A stroke count that is too small, or a
  word that went missing, would otherwise open as a smaller picture, and saving
  that would replace the original.
- Not errors: colors outside 0 to 255 are clamped, a stroke with no points is an
  empty stroke, and coordinates and widths may be any finite number.

## Opening

- The strokes are drawn in file order onto a white page of the file's size. A
  stroke is drawn as the pen draws: its points are joined by the midpoint curves
  of `core/geometry/smoothing.hpp` and painted as round lines of the stroke's
  width, so one translucent stroke is one coat of paint however much it overlaps
  itself. A stroke of one point is a dot; an erase stroke paints the page color.
- It is what the old renderer showed to within the pixel: the old canvas
  anti-aliased with its own rasterizer, this one with `raster::capsule`, so edges
  can differ by a shade. `tests/cases/golden.inc` holds one such file's pixels.
- A picture bigger than the new limit cannot occur: the size is 1 to 8192.

## Compatibility

- A build from before version 3 cannot open a version 3 file (it does not know
  the magic). Version 1 and 2 files open everywhere.
- Nothing writes the format any more, so no version after 3 will exist: a file
  with a newer magic is refused, as before.
- A file whose magic names a newer version than the reader knows
  (`LITEPAINT4` in a build that stops at 3) is refused, never guessed at.
- What each version has is a fixed table in `src/io/litepaint_import.hpp`
  (`detail::featuresOf`): a released version never changes, so an old file can
  never be read as a newer one.
- The magic is `LITEPAINT` and the version number written plainly: no sign, no
  leading zero, no other text.

## OpenRaster (.ora): the picture with its layers

The only format that keeps layers. A zip file (made by `io/zip.hpp`, entries stored, not compressed, a fixed
date so the same picture gives the same bytes; read: stored or deflated) holding:

| Entry | Content |
|---|---|
| `mimetype` | `image/openraster`, first, stored |
| `stack.xml` | `<image w h version="0.0.3"><stack>` and one `<layer name src visibility opacity x y composite-op>` per layer, **top layer first**; `visibility` is `visible` or `hidden`; `opacity` is 0 to 1 with 4 decimals; `x` and `y` are 0; `composite-op` is `svg:src-over` |
| `data/layerN.png` | the layer's pixels, full size, straight alpha (N = 0 is the top layer) |
| `mergedimage.png` | the picture as seen |
| `Thumbnails/thumbnail.png` | the picture as seen, at most 256 x 256 |

Reading is forgiving about what other programs write (deflate, layers at an offset, nested stacks, other blend
modes read as normal, text layers skipped) and strict about safety: sizes and offsets are checked against the
file, entry sizes are capped (512 MiB), the layer count is capped (32), the image at 8192 x 8192, every entry's
CRC-32 is checked, and anything damaged is refused with a reason without touching the open document.

## Recovery files (autosave)

Not documents: copies kept while a picture has unsaved changes, in `recovery/` inside the configuration
folder, so that a crash does not lose the work (decisions.md D22). A copy is two files with the same stem,
`autosave-<pid>-<start>` (the process id and the second the program started):

| File | Content |
|---|---|
| `autosave-<pid>-<start>.ora` | the picture, every layer, as OpenRaster (above) |
| `autosave-<pid>-<start>.txt` | the meta file, below |

The meta file is text, one `key=value` per line under the header `LITEPAINT-RECOVERY 1`:

```
LITEPAINT-RECOVERY 1
saved=1766200000          seconds since 1970, when the picture was written
beat=1766200045           seconds since 1970, the owner's last sign of life
title=Sunset              the document's name (left out when it has none)
path=/home/me/sunset.png  the document's own file (left out when it has none)
image=autosave-4242-1766199900.ora
width=800
height=600
layers=3
```

Reading is forgiving (CRLF, unknown keys, lines without `=`, nonsense numbers and over-long values are skipped;
a later broken line does not undo an earlier good one) except that `saved`, the header and an `image` that is a
bare name of letters, digits, `.`, `-`, `_` ending in `.ora` (no folder part, no `..`) are required: a doctored
file cannot point the program at another file. `beat` defaults to `saved`. Both files are written atomically,
the picture first. A set is **live** when its process exists and `beat` is under 3 minutes old; every other
set is an orphan, offered at the next start and deleted after 30 days.
