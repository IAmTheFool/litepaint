# Known issues

Anything that behaves oddly or is missing on purpose, with the phase that fixes it.

| Issue | Since | Fix planned |
|---|---|---|
| The eraser cannot erase to transparency: the document records it as an `Erase` stroke, but the canvas paints those in the page colour (opaque white), because the page and its backdrop share one surface and liteui's Windows backend has no `DestinationOut`. Erased areas are stored as strokes, so they count in the stroke total and in the file. | Phase 1, step 3 | Phase 2: strokes are drawn into their own layer and `Erase` is composited with `DestinationOut` (one function, `paintColor()` in `canvas_paint.hpp`, plus the layer) |
| A `.litepaint` file written before version 3 opens its eraser strokes as plain white strokes: the old format did not say which white strokes were erasing. They look the same. | Version 3 | not planned: it cannot be told apart |
| The eraser ignores the opacity setting: it always paints opaque page color, since partial erasing needs real transparency. | Phase 1, step 6 | Phase 2: opacity scales how much alpha the eraser removes |
