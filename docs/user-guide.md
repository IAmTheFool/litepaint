# LitePaint user guide

LitePaint is a small paint program for Windows and Linux, modelled on Microsoft Paint: you draw on a
picture made of pixels, with two colors, a set of tools and a ribbon. This guide covers what you can do
and the keys that do it. Developers: see [architecture.md](architecture.md) and [testing.md](testing.md).

## Contents

1. [Starting LitePaint](#starting-litepaint)
2. [The window](#the-window)
3. [Colors](#colors)
4. [Tools](#tools)
5. [Shapes](#shapes)
6. [Selecting, moving and the clipboard](#selecting-moving-and-the-clipboard)
7. [Text](#text)
8. [The Image menu](#the-image-menu)
9. [Layers and transparency](#layers-and-transparency)
10. [Opening and saving](#opening-and-saving)
11. [Viewing the picture](#viewing-the-picture)
12. [If the program closes unexpectedly](#if-the-program-closes-unexpectedly)
13. [What LitePaint remembers](#what-litepaint-remembers)
14. [Keyboard shortcuts](#keyboard-shortcuts)
15. [Not there yet](#not-there-yet)

## Starting LitePaint

Start it from the Start menu or the application menu of your desktop. It opens with a blank page.

**Open a picture straight from the file manager.** Right-click a picture, choose *Open with*, then
LitePaint. On Windows, tick *Add LitePaint to the Open with list of pictures* in the installer to get the
entry (it never changes which program opens your pictures by default; choose *Always* in Windows' own
dialog if you want that). On Linux the entry is there once the package is installed.

**From a command line:**

```
litepaint                      a blank page
litepaint picture.png          open a picture
litepaint --help               the options
litepaint --version            the version
```

LitePaint shows one picture per window. If you name several files, the first one that opens is shown.
You can also drag a picture file onto the window.

**Help, About LitePaint** shows the version, what built it, and the folder where settings are kept.

## The window

- **Menus** at the top: File, Edit, Image, View, Tool, Help. Each entry shows its shortcut.
- **The ribbon** under the menus has three tabs.
  *Home*: Clipboard, Image, Tools, Shapes, Size and Colors.
  *View*: Zoom, Show or hide (rulers, gridlines, status bar, thumbnail) and Options.
  *Text*: font, size, style and background of the Text tool (see [Text](#text)).
- **The canvas** is the page, with scroll bars. Rulers and a thumbnail can be shown from the View tab.
- **The Layers panel** is on the right of the canvas ([Layers and transparency](#layers-and-transparency)).
- **The status bar** at the bottom shows the cursor position, the selection size, the picture size, the
  memory the picture and its undo steps use, and a zoom slider. A short message about the last action
  (*Saved pic.png*, *Could not open ...*) appears there too.

Hold the pointer over a button to see its name and shortcut.

## Colors

LitePaint has **two colors**. **Color 1** is drawn with the **left** mouse button and **Color 2** with the
**right** one. The two boxes in the Colors group show them; click one to make it the color you are
choosing, then click a palette color, or press **Edit colors** for the full dialog: a spectrum, brightness
bar, RGB and HSL fields, a hex field, and 16 custom colors (*Add to Custom Colors*).

The **Pick color** tool copies the color under the pointer: left click sets Color 1, right click sets
Color 2, and the tool you used before comes back.

## Tools

Press the letter to choose a tool (not while a dialog with a text box is open). **Size** (1 to 100 pixels,
with presets 1, 3, 5 and 8) and **Opacity** are in the Size group; `[` and `]` change the size.

| Tool | Key | What it does |
|---|---|---|
| Pen | B | Smooth, anti-aliased freehand lines. Left draws Color 1, right Color 2. |
| Pencil | P | One hard pixel wide. Hold **Shift** at the start to draw a straight line, snapped to 45 degrees. |
| Eraser | E | Left paints Color 2 at the chosen size. **Right** is the color eraser: it replaces only pixels that are Color 1. |
| Fill with color | F | Fills the connected area of one exact color: left with Color 1, right with Color 2. Nothing happens (and nothing goes into undo) when the area already has that color. |
| Pick color | I | See [Colors](#colors). |
| Magnifier | M | Left click zooms in about the point, right click zooms out. |
| Line | L | Drag. **Shift** gives 45-degree steps, **Alt** draws from the center. |
| Curve | U | Drag a line, then drag once or twice to bend it. **Enter** keeps it, **Esc** drops it. |
| Shapes | R | See [Shapes](#shapes). |
| Polygon | G | Click the corners; double-click, press **Enter** or click the first corner to close it. **Backspace** removes the last corner, **Esc** drops the shape. |
| Select | S | A rectangular selection. |
| Free-form select | O | Draw a loop around what you want. |
| Text | T | See [Text](#text). |
| Hand | H | Drag to move the view. |

Every stroke, shape or fill is **one undo step**. Undo goes back 50 steps, within 256 MB of history.

## Shapes

Choose *Shapes* in the ribbon and pick one of the 20 shapes from the gallery (oval, rectangle, rounded
rectangle, triangles, diamond, pentagon, hexagon, four arrows, three stars, three callouts, heart and
lightning bolt), then drag a box on the page. Line, Curve and Polygon are tools of their own.

- **Outline** and **Fill** in the Shapes group choose how it is drawn: only an outline, only a fill, or both.
  With the left button the outline is Color 1 and the fill is Color 2; the right button swaps them.
- **Shift** makes a square, a circle or a 45-degree line; **Alt** draws from the center.
- The shape stays **editable** after you draw it: eight handles resize it (dragging past the opposite
  side flips it), and dragging inside it moves it. It is kept when you click elsewhere, press **Enter**,
  start another shape or change tool. **Esc** or **Undo** throws it away.

## Selecting, moving and the clipboard

Drag with *Select* or *Free-form select* to mark an area; the edge shows marching ants.

- **Move** it by dragging inside. **Ctrl+drag** moves a copy; **Shift+drag** leaves a trail.
- A selection is kept when you click outside it, press **Enter**, or change tool. **Esc** puts everything back.
- **Transparent Selection** (Edit menu): when you drop the selection, its Color 2 pixels are skipped, so
  what is underneath shows through them.
- A selection has eight handles that **stretch** the pixels.
- **Delete** fills the selection with Color 2 (or leaves it transparent with the
  [transparent background](#layers-and-transparency) switch on).
- The Edit menu has **Select All**, **Invert Selection** and **Crop to Selection**. A **right click** on a
  selection opens a menu with Cut, Copy, Paste, Delete, Select All, Invert Selection, Crop, Rotate and Flip.
- **Cut, Copy and Paste** (Ctrl+X, Ctrl+C, Ctrl+V) work with other programs. A pasted picture arrives as a
  selection at the top left of the view; if it is larger than the page you are asked whether to enlarge the
  page. **Copy To File** and **Paste From File** in the Edit menu save and load a selection as a file.
  On Linux (Wayland) the system clipboard works only while the LitePaint window has focus; otherwise
  LitePaint copies inside itself and says so.

## Text

Choose the *Text* tool and drag a box on the page, then type. The **Text** tab of the ribbon sets the
**font**, **size**, **style** (bold, italic, underline, strike-through) and whether the **background** is
**transparent** (the picture shows through) or **opaque** (filled with Color 2). Text is multi-line and has
its own undo, and Ctrl+A, C, X and V work inside the box. The text is drawn in the current color (Color 1
with the left button).

Drag the handles to resize the box, or drag it to move. **Click outside the box or change tool** to put the
text on the picture (one undo step). **Esc twice** discards it.

## The Image menu

Works on the selection when there is one, otherwise on the whole picture.

- **Crop** (needs a rectangle selection), **Rotate Right 90**, **Rotate Left 90**, **Rotate 180**,
  **Flip Horizontal**, **Flip Vertical**, **Invert Colors**.
- **Resize and Skew** (**Ctrl+W**), whole picture only: resize by percentage or pixels, keeping the
  proportions if you like, and skew from -89 to 89 degrees horizontally and vertically.
- **Properties** (**Ctrl+E**), whole picture only: the picture's width and height in pixels, inches or
  centimeters (the picture is not scaled; new area is Color 2), and a one-shot conversion to black and white.
- **Drag the page's edges.** Handles on the right edge, bottom edge and corner of the page change its
  size; new area fills with Color 2. **Esc** cancels while dragging.

Pictures can be from 1 x 1 to 8192 x 8192 pixels. **File, New** asks for the size, with presets, and
offers a transparent page.

## Layers and transparency

By default a picture is flat and opaque, like Paint's. Two extras are there when you want them.

**Transparency.** **Tool, Transparent Background** (also in the View tab) decides what the eraser, Delete,
a lifted selection, *Clear Canvas* and newly added page area leave behind: Color 2 (off) or a
transparent pixel (on). Transparent pixels show as a checkerboard. **File, New** can also start with a
transparent page.

**Layers.** The Layers panel stacks transparent layers above the picture. Each layer has an eye to show or
hide it and an opacity. The buttons add a layer above the active one, duplicate, delete, move it up or down,
**merge it into the one below**, or **flatten** everything into one layer (hidden layers are dropped).
Drawing tools draw on the active layer; Fill works on the active layer, and Pick color sees the whole
visible picture. Whole-picture commands (rotate, flip, resize, crop) act on every layer.

Only **PNG** keeps transparency and only **OpenRaster** keeps layers (see below).

## Opening and saving

| Format | Open | Save | Notes |
|---|---|---|---|
| PNG | yes | yes | Keeps transparency. The default. |
| JPEG (`.jpg`, `.jpeg`) | yes | yes | Asks the quality when you save. |
| BMP (`.bmp`, `.dib`) | yes | yes | Asks the type: 24-bit, 256 colors, 16 colors or monochrome. |
| GIF | yes | yes | First frame only. More than 256 colors are reduced. |
| TIFF (`.tif`, `.tiff`) | yes | yes | Uncompressed color TIFF. |
| OpenRaster (`.ora`) | yes | yes | Keeps all the layers; other programs such as Krita and GIMP open it. |
| `.litepaint` | yes | no | Old files from version 0.1.0 open as pictures. |

- **Ctrl+O** opens, **Ctrl+S** saves, **F12** (or Ctrl+Shift+S) is *Save As*. In *Save As* the **file
  extension decides the format**: type `drawing.jpg` to save a JPEG, or pick a type in the list.
- Saving a picture with several layers to a format other than OpenRaster **flattens** it into the file and
  leaves your layered picture open and still unsaved, with a note in the status bar.
- Saving happens in the background, and a failed save never damages the file that was there.
- Before anything that would lose your changes (New, Open, closing the window), LitePaint asks
  *Save changes?*
- **File** lists the last 10 pictures you opened or saved. A file that is gone is dropped from the list.
- A file that is damaged, or in an unsupported variant (for example a compressed TIFF), is refused with a
  message, and the picture you have open is left alone.

## Viewing the picture

- **Zoom** from 5% to 3200%: Ctrl+PgUp and Ctrl+PgDn (also Ctrl+= and Ctrl+-), **Ctrl+1** for 100%,
  **Ctrl+0** to fit the window, the slider in the status bar, or the Magnifier.
- **Move around** with the scroll bars, the wheel (Shift+wheel sideways), the middle mouse button, **Space**
  and drag, the Hand tool, or by clicking and dragging in the thumbnail. **Ctrl+wheel** zooms. Turn on
  **View, Wheel Zooms** to make the plain wheel zoom about the pointer.
- **Rulers** (Ctrl+R) in pixels, **Gridlines** (Ctrl+G) from 400% zoom, **Thumbnail**, **Status Bar**.
- **Smooth edges** (Tool menu or View tab) anti-aliases the eraser and the shapes, which are hard-edged by
  default like Paint's.

## If the program closes unexpectedly

While a picture has unsaved changes, LitePaint keeps a copy of it (every layer) in the background, at most
once a minute. A normal exit or a save deletes the copy, so one is left only after a crash or a power loss.
The next time you start, a question appears: **Recover** opens the copy as an unsaved picture, **Discard**
deletes it, and **Not now** keeps it for next time. The copies are in the `recovery` folder of the
settings folder below. Another window of LitePaint that is still running is never mistaken for a crash.

## What LitePaint remembers

The recent files, the folder the file dialogs start in, your custom colors, **Wheel Zooms** and **Smooth
edges** are kept between runs in `settings.txt`:

- Windows: `%APPDATA%\LitePaint`
- Linux: `$XDG_CONFIG_HOME/litepaint`, or `~/.config/litepaint`

Delete the file to start over; a missing or damaged one is never an error. **Help, About LitePaint** shows
the exact folder.

## Keyboard shortcuts

| Keys | Action |
|---|---|
| Ctrl+N, Ctrl+O | New, Open |
| Ctrl+S | Save (asks only the first time) |
| F12, Ctrl+Shift+S | Save As |
| Ctrl+Z, Ctrl+Y | Undo, Redo |
| Ctrl+X, Ctrl+C, Ctrl+V | Cut, Copy, Paste |
| Ctrl+A | Select All |
| Delete | Delete the selection |
| Enter | Keep the shape, text or selection you are editing |
| Esc | Close the open menu, popup or dialog; otherwise cancel what the tool is doing |
| Ctrl+E | Image Properties |
| Ctrl+W | Resize and Skew |
| Ctrl+PgUp, Ctrl+PgDn | Zoom in, zoom out (Ctrl+= and Ctrl+- too) |
| Ctrl+1, Ctrl+0 | 100%, fit to window |
| Ctrl+R, Ctrl+G | Rulers, Gridlines |
| B P E F I M L U R G S O T H | Pen, Pencil, Eraser, Fill, Pick color, Magnifier, Line, Curve, Shapes, Polygon, Select, Free-form select, Text, Hand |
| [ and ] | Smaller, larger brush size |
| Space + drag | Pan (while the canvas has focus) |
| Shift (while drawing) | Straight or constrained: 45-degree lines, squares, circles |
| Alt (while drawing) | Draw a line or shape from its center |

Plain letter keys do not change the tool while you are typing in a text box or a dialog field.

## Not there yet

These parts of Microsoft Paint are not in LitePaint at the moment: Paint's nine brushes, textured
outlines and fills for shapes, the corner radius of the rounded rectangle, printing, full-screen view, and
a built-in help window. Problems and requests: <https://github.com/IAmTheFool/litepaint/issues>.
