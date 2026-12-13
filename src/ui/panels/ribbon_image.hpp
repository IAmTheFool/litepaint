#pragma once
#include <cmath>
#include <functional>
#include <vector>
#include "liteui.hpp"
#include "state/image_commands.hpp"
#include "ui/widgets/group_box.hpp"
#include "ui/widgets/labeled_icon_button.hpp"

namespace ribbon_image_detail
{
inline void cropIcon(CanvasContext& ctx, float w, float h)
{
    ctx.setStrokeColor(Color{235, 235, 235});
    ctx.setLineWidth(1.5f);
    ctx.beginPath();
    ctx.moveTo(w * 0.30f, h * 0.10f);
    ctx.lineTo(w * 0.30f, h * 0.70f);
    ctx.lineTo(w * 0.90f, h * 0.70f);
    ctx.moveTo(w * 0.10f, h * 0.30f);
    ctx.lineTo(w * 0.70f, h * 0.30f);
    ctx.lineTo(w * 0.70f, h * 0.90f);
    ctx.stroke();
}

// An open circle with an arrow head: turn.
inline void rotateIcon(CanvasContext& ctx, float w, float h)
{
    const float cx = w * 0.5f, cy = h * 0.5f, r = w * 0.30f, end = 0.6f;
    ctx.setStrokeColor(Color{235, 235, 235});
    ctx.setLineWidth(1.5f);
    ctx.beginPath();
    ctx.arc(cx, cy, r, -2.4f, end);
    ctx.stroke();
    // The head at the end of the arc, pointing the way the arc runs.
    const float ex = cx + r * std::cos(end), ey = cy + r * std::sin(end);
    const float tx = -std::sin(end), ty = std::cos(end);
    const float nx = -ty, ny = tx;
    const float len = w * 0.16f, half = w * 0.11f;
    ctx.beginPath();
    ctx.moveTo(ex + tx * len, ey + ty * len);
    ctx.lineTo(ex + nx * half, ey + ny * half);
    ctx.lineTo(ex - nx * half, ey - ny * half);
    ctx.closePath();
    ctx.setFillColor(Color{235, 235, 235});
    ctx.fill();
}

// A square, half of it filled: the colors turned over.
inline void invertIcon(CanvasContext& ctx, float w, float h)
{
    ctx.setStrokeColor(Color{235, 235, 235});
    ctx.setLineWidth(1.5f);
    ctx.strokeRect(w * 0.18f, h * 0.18f, w * 0.64f, h * 0.64f);
    ctx.setFillColor(Color{235, 235, 235});
    ctx.fillRect(w * 0.18f, h * 0.18f, w * 0.32f, h * 0.64f);
}

constexpr float kButtonHeight = 58; // makeLabeledIconButton's height

// The rows of the Rotate menu: the four turns and flips of the picture, or of the
// selection when there is one (the same rows, so the menu is the same as the Image menu's).
inline std::vector<ContextItem> rotateMenu(AppState& state)
{
    const auto row = [&state](const char* label, Transform t) {
        return ContextItem{label, [&state, t] { transformImage(state, t); },
                           [&state, t] { return canTransformImage(state, t); }};
    };
    return {row("Rotate Right 90", Transform::RotateRight), row("Rotate Left 90", Transform::RotateLeft),
            row("Rotate 180", Transform::Rotate180),        row("Flip Vertical", Transform::FlipVertical),
            row("Flip Horizontal", Transform::FlipHorizontal)};
}
} // namespace ribbon_image_detail

// The Image group of the Home tab. Crop works with a box selection (it does nothing
// without one, like the Clipboard buttons); Rotate opens a menu under itself; Invert
// turns the colors of the selection, or of the whole picture.
inline View makeImageGroup(AppState& state)
{
    using namespace ribbon_image_detail;
    View row;
    row.style.direction = FlexDirection::Row;
    row.style.gap = 4;
    row.addChild(makeLabeledIconButton(52, "Crop", cropIcon, [] { return false; },
                                       [&state] { cropToSelection(state); }, "Crop to the selection"));

    View rotate = makeLabeledIconButton(52, "Rotate", rotateIcon, [] { return false; }, [] {},
                                        "Rotate or flip the picture, or the selection");
    rotate.onClick = [&state](PointerEvent& e)
    {
        state.openContextMenu(rotateMenu(state), e.windowX - e.x, e.windowY - e.y + kButtonHeight + 2.0f);
        e.stopPropagation();
    };
    row.addChild(std::move(rotate));

    row.addChild(makeLabeledIconButton(52, "Invert", invertIcon, [] { return false; },
                                       [&state] { transformImage(state, Transform::InvertColors); },
                                       "Invert colors of the picture, or of the selection"));
    return makeGroupBox("Image", std::move(row));
}
