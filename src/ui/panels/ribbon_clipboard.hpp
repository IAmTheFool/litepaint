#pragma once
#include <functional>
#include "liteui.hpp"
#include "ui/selection_file_commands.hpp"
#include "ui/widgets/group_box.hpp"
#include "ui/widgets/labeled_icon_button.hpp"

namespace ribbon_clipboard_detail
{
inline void pasteIcon(CanvasContext& ctx, float w, float h)
{
    ctx.setStrokeColor(Color{235, 235, 235});
    ctx.setLineWidth(1.5f);
    ctx.strokeRect(w * 0.22f, h * 0.20f, w * 0.56f, h * 0.68f);
    ctx.strokeRect(w * 0.38f, h * 0.12f, w * 0.24f, h * 0.16f);
}

inline void copyIcon(CanvasContext& ctx, float w, float h)
{
    ctx.setStrokeColor(Color{235, 235, 235});
    ctx.setLineWidth(1.5f);
    ctx.strokeRect(w * 0.18f, h * 0.14f, w * 0.46f, h * 0.56f);
    ctx.strokeRect(w * 0.36f, h * 0.32f, w * 0.46f, h * 0.56f);
}

inline void cutIcon(CanvasContext& ctx, float w, float h)
{
    ctx.setStrokeColor(Color{235, 235, 235});
    ctx.setLineWidth(1.5f);
    ctx.beginPath();
    ctx.moveTo(w * 0.25f, h * 0.15f);
    ctx.lineTo(w * 0.68f, h * 0.70f);
    ctx.moveTo(w * 0.75f, h * 0.15f);
    ctx.lineTo(w * 0.32f, h * 0.70f);
    ctx.stroke();
    ctx.strokeRect(w * 0.16f, h * 0.70f, w * 0.18f, h * 0.18f);
    ctx.strokeRect(w * 0.66f, h * 0.70f, w * 0.18f, h * 0.18f);
}
} // namespace ribbon_clipboard_detail

// The buttons do nothing without a selection (Paste always works).
inline View makeClipboardGroup(AppState& state)
{
    using namespace ribbon_clipboard_detail;
    View row;
    row.style.direction = FlexDirection::Row;
    row.style.gap = 4;
    const auto add = [&row](const char* label, void (*icon)(CanvasContext&, float, float), const char* tip,
                            std::function<void()> action) {
        row.addChild(makeLabeledIconButton(48, label, icon, [] { return false; }, std::move(action), tip));
    };
    add("Paste", pasteIcon, "Paste (Ctrl+V)", [&state] { pasteClipboard(state); });
    add("Cut", cutIcon, "Cut (Ctrl+X)", [&state] { cutSelection(state); });
    add("Copy", copyIcon, "Copy (Ctrl+C)", [&state] { copySelection(state); });
    return makeGroupBox("Clipboard", std::move(row));
}
