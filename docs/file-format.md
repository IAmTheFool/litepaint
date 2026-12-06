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
float, so a save followed by an open loses nothing.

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
  or out-of-range size, an unknown stroke mode, a truncated stroke list, or a non-finite number is
  rejected and the open document stays as it was.
- Text after the last stroke is ignored. Windows line endings (CRLF) are fine.

## Writing

- The file is written to `<path>.tmp` and then renamed over `<path>`, so a
  failed or interrupted save leaves the old file intact.

## Compatibility

- A build from before version 3 cannot open a version 3 file (it does not know
  the magic). Version 1 and 2 files open everywhere.
- A change to the layout bumps the magic (`LITEPAINT4` next); the reader keeps
  accepting every older version.
