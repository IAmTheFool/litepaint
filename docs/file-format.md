# The .litepaint file format

Plain text, whitespace-separated, so a file can be read and diffed by hand.
Written and read by `src/io/litepaint_file.hpp`.

## Version 3 (`LITEPAINT3`), the version written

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
| `r g b a` | stroke color, `a` is the opacity. An erase stroke is written with the page color; a reader without real erasing paints it with that | 0 to 255 (values outside are clamped on read) |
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
the order they were drawn; the first is at the bottom. The undo history is not
saved: an opened file starts with an empty one.

## Version 2 (`LITEPAINT2`), read only

The same, without the `<mode>` column: every stroke is a normal stroke. A white
stroke in a version 2 file may have been made by the old eraser, but it cannot be
told from a white pen stroke, so it opens as a normal stroke (it looks the same).
It is still opened, never written.

## Version 1 (`LITEPAINT1`), read only

The same, without the `<width> <height>` line. It means the default page,
816 x 1056. It is still opened, never written.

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

## Writing

- The file is written to `<path>.tmp` and then renamed over `<path>`, so a
  failed or interrupted save leaves the old file intact.

## Compatibility

- A build from before version 3 cannot open a version 3 file (it does not know
  the magic). Version 1 and 2 files open everywhere.
- A file whose magic names a newer version than the reader knows
  (`LITEPAINT4` in a build that stops at 3) is refused, never guessed at.
- A change to the layout bumps the magic (`LITEPAINT4` next); the reader keeps
  accepting every older version. What each version has is a fixed table in
  `src/io/litepaint_file.hpp` (`detail::featuresOf`): a released version never
  changes, and a new version only adds a line, so moving on cannot make an old
  file read as a new one.
- The magic is `LITEPAINT` and the version number written plainly: no sign, no
  leading zero, no other text.
