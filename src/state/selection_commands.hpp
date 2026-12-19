#pragma once
#include <algorithm>
#include <cmath>
#include "core/document/properties.hpp"
#include "core/tools/select_tool.hpp"
#include "io/image_file.hpp"
#include "state/app_state.hpp"

// The Edit menu's selection commands. Free functions: app_state.hpp is at its
// size limit.

// The active tool when it is one of the two selection tools, else null.
inline SelectTool* activeSelection(AppState& s)
{
    return dynamic_cast<SelectTool*>(&s.tools.get(s.activeTool));
}

// Switches to Select unless a selection tool is already in use.
inline void ensureSelectionTool(AppState& s)
{
    if (!activeSelection(s))
        s.selectTool(ToolId::Select);
}

inline void selectAll(AppState& s)
{
    ensureSelectionTool(s);
    if (SelectTool* t = activeSelection(s))
    {
        ToolContext ctx = s.toolContext();
        t->selectAll(ctx);
    }
}

inline void invertSelection(AppState& s)
{
    ensureSelectionTool(s);
    if (SelectTool* t = activeSelection(s))
    {
        ToolContext ctx = s.toolContext();
        t->invert(ctx);
    }
}

inline bool canCrop(AppState& s)
{
    const SelectTool* t = activeSelection(s);
    return t && t->canCrop();
}

inline void cropToSelection(AppState& s)
{
    if (SelectTool* t = activeSelection(s))
    {
        ToolContext ctx = s.toolContext();
        t->crop(ctx);
        s.syncViewportToArtwork();
    }
}

inline bool transparentSelection(AppState& s)
{
    const auto* t = dynamic_cast<SelectTool*>(&s.tools.get(ToolId::Select));
    return t && t->transparent();
}

inline void toggleTransparentSelection(AppState& s)
{
    const bool on = !transparentSelection(s);
    ToolContext ctx = s.toolContext();
    for (const ToolId id : {ToolId::Select, ToolId::FreeSelect}) // one setting for both
        if (auto* t = dynamic_cast<SelectTool*>(&s.tools.get(id)))
            t->setTransparent(ctx, on);
}

// ---- clipboard ----
inline bool hasSelection(AppState& s)
{
    const SelectTool* t = activeSelection(s);
    return t && t->hasSelection();
}

// False when there was nothing to copy or it could not be stored.
inline bool copySelection(AppState& s)
{
    if (s.editingText())
        return s.textKey(TextKeyEvent{TextKey::Copy});
    SelectTool* t = activeSelection(s);
    if (!t)
        return false;
    ToolContext ctx = s.toolContext();
    const Bitmap image = t->selectedImage(ctx);
    if (image.empty())
        return false;
    const ClipboardStore stored = s.ports.clipboard().setImage(image.toImage());
    if (stored == ClipboardStore::Failed)
        s.notice.set("Could not copy the selection");
    else if (stored == ClipboardStore::ProcessOnly)
        s.notice.set("Copied inside LitePaint only: the system clipboard refused it");
    return stored != ClipboardStore::Failed;
}

inline void cutSelection(AppState& s)
{
    if (s.editingText())
    {
        s.textKey(TextKeyEvent{TextKey::Cut});
        return;
    }
    if (copySelection(s))
        s.toolKey(ToolKeyEvent{ToolKey::Delete, PointerMods{}});
}

// Puts `image` down as a floating selection at the top-left of the view. With
// `enlarge` a page too small for it grows first (its own undo step, filled with
// Color 2 or transparent); without, what hangs over the edge is cut when it is dropped.
inline void placePaste(AppState& s, Bitmap image, bool enlarge)
{
    ensureSelectionTool(s);
    SelectTool* t = activeSelection(s);
    if (!t)
        return;
    s.finishToolWork();
    ToolContext ctx = s.toolContext();
    int w = s.artwork.width(), h = s.artwork.height();
    if (enlarge && (image.width() > w || image.height() > h))
    {
        w = std::max(w, image.width());
        h = std::max(h, image.height());
        s.artwork.mapLayers([&](const Bitmap& b, std::size_t i)
                            { return resizedCanvas(b, w, h, i > 0 ? Rgba8{0, 0, 0, 0} : ctx.blank()); });
        s.syncViewportToArtwork();
    }
    const Point corner = s.viewport.toDoc(0, 0);
    const int x = std::clamp(static_cast<int>(std::ceil(corner.x)), 0, std::max(0, w - image.width()));
    const int y = std::clamp(static_cast<int>(std::ceil(corner.y)), 0, std::max(0, h - image.height()));
    ToolContext after = s.toolContext();
    t->paste(after, std::move(image), x, y);
}

// Asks first when the picture is larger than the page.
inline void pasteImage(AppState& s, Bitmap image)
{
    if (image.width() > kMaxPageSize || image.height() > kMaxPageSize)
        return s.notice.set("That picture is too large to paste");
    if (image.width() > s.artwork.width() || image.height() > s.artwork.height())
    {
        s.pendingPaste = std::move(image);
        return s.openOverlay(Overlay::ConfirmEnlarge);
    }
    placePaste(s, std::move(image), false);
}

// The dialog's Enlarge (true) and Keep size (false). Cancel only closes it.
inline void answerEnlarge(AppState& s, bool enlarge)
{
    s.closeOverlay(Overlay::ConfirmEnlarge);
    std::optional<Bitmap> image = std::exchange(s.pendingPaste, std::nullopt);
    if (image)
        placePaste(s, std::move(*image), enlarge);
}

inline void pasteClipboard(AppState& s)
{
    if (s.editingText()) // the Paste button, while typing, pastes text
    {
        s.textKey(TextKeyEvent{TextKey::Paste});
        return;
    }
    const std::optional<RasterImage> in = s.ports.clipboard().getImage();
    Bitmap image = in ? Bitmap::fromImage(*in) : Bitmap();
    if (image.empty())
        return s.notice.set("There is no picture on the clipboard");
    pasteImage(s, std::move(image));
}

// ---- "Copy to" and "Paste from" a file ----
inline void pasteFromFile(AppState& s, const std::string& path)
{
    std::string error;
    std::optional<Bitmap> image = imagefile::open(path, s.ports.imageCodec(), error);
    if (!image || image->empty())
        return s.notice.set("Could not paste from that file: " + error);
    pasteImage(s, std::move(*image));
}

// The format follows the file name, as in Save As.
inline bool copySelectionToFile(AppState& s, const std::string& path)
{
    SelectTool* t = activeSelection(s);
    if (!t)
        return false;
    ToolContext ctx = s.toolContext();
    const Bitmap image = t->selectedImage(ctx);
    if (image.empty())
        return false;
    std::string error;
    const bool ok = imagefile::save(image, path, s.ports.imageCodec(), error);
    if (!ok)
        s.notice.set("Could not save the selection: " + error);
    return ok;
}

// ---- rotate, flip, invert colors ----
inline void transformSelection(AppState& s, Transform t)
{
    if (SelectTool* tool = activeSelection(s))
    {
        ToolContext ctx = s.toolContext();
        tool->transform(ctx, t);
        s.syncViewportToArtwork();
    }
}

// ---- the right-click menu ----
inline constexpr float kMenuWidth = 194, kMenuHeight = 13 * 28 + 12;

inline std::vector<ContextItem> selectionMenu(AppState& s)
{
    const auto selected = [&s] { return hasSelection(s); };
    const auto boxed = [&s] { return canCrop(s); }; // false for an inverted one
    const auto turn = [&s](const char* label, Transform t, std::function<bool()> when) {
        return ContextItem{label, [&s, t] { transformSelection(s, t); }, std::move(when)};
    };
    return {
        {"Cut", [&s] { cutSelection(s); }, selected},
        {"Copy", [&s] { copySelection(s); }, selected},
        {"Paste", [&s] { pasteClipboard(s); }, {}},
        {"Delete", [&s] { s.toolKey(ToolKeyEvent{ToolKey::Delete, PointerMods{}}); }, selected},
        {"Select All", [&s] { selectAll(s); }, {}},
        {"Invert Selection", [&s] { invertSelection(s); }, {}},
        {"Crop", [&s] { cropToSelection(s); }, boxed},
        turn("Rotate Right 90", Transform::RotateRight, boxed),
        turn("Rotate Left 90", Transform::RotateLeft, boxed),
        turn("Rotate 180", Transform::Rotate180, boxed),
        turn("Flip Horizontal", Transform::FlipHorizontal, boxed),
        turn("Flip Vertical", Transform::FlipVertical, boxed),
        turn("Invert Colors", Transform::InvertColors, selected),
    };
}

// (x, y) is the pointer and (right, bottom) the far corner of the canvas, all
// in window coordinates: the menu is kept above and left of that corner.
inline void openSelectionMenu(AppState& s, float x, float y, float right, float bottom)
{
    if (!activeSelection(s))
        return;
    s.openContextMenu(selectionMenu(s), std::max(0.0f, std::min(x, right - kMenuWidth)),
                      std::max(0.0f, std::min(y, bottom - kMenuHeight)));
}

// ---- the timer: marching ants and the status bar's selection size ----
inline void tickSelection(AppState& s)
{
    SelectTool* t = activeSelection(s);
    if (!t || !t->hasSelection())
    {
        s.selectionSize.reset();
        return;
    }
    t->march();
    const IRect r = t->bounds();
    s.selectionSize = std::pair<int, int>{r.width(), r.height()};
}
