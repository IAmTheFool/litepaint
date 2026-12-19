#pragma once
#include <string>
#include <utility>
#include "core/viewport/viewport.hpp"
#include "core/viewport/zoom_steps.hpp"
#include "state/document_session.hpp"
#include "state/ports.hpp"
#include "state/tool_state.hpp"
#include "state/ui_state.hpp"

// The half of AppState that drives the tools: what a tool is given, choosing
// and finishing tools, and passing keys and typed text to the current one.
struct ToolActions : DocumentSession, ToolState, UiState
{
    Viewport viewport{kPageW, kPageH};
    Ports ports;

    ToolContext toolContext(PointerButton button = PointerButton::Left)
    {
        return ToolContext{artwork,  brush,  viewport.pxScale(), smoothEdges,
                           colorFor(colors, button), otherColorFor(colors, button), &toolRequests_, shapes,
                           textOptions, &ports.textEngine(), &ports.clipboard(),
                           colors.transparentBack || artwork.activeLayer() > 0}; // a layer above the bottom has no page color to leave
    }

    void selectShape(ShapeKind kind)
    {
        shapes.kind = kind;
        selectTool(ToolId::Shape);
    }

    void applyToolRequests()
    {
        const ToolRequests r = std::exchange(toolRequests_, ToolRequests{});
        if (r.notice)
            notice.set(*r.notice);
        if (r.pickColor)
        {
            colors.get(r.pickColor->slot) = r.pickColor->color;
            colors.active = r.pickColor->slot;
        }
        if (r.zoom)
        {
            const Point at = viewport.toLocal(r.zoom->at);
            viewport.zoomAbout(nextMagnifierZoom(viewport.zoom(), r.zoom->zoomIn), at.x, at.y);
        }
        if (r.backToPreviousTool)
            selectTool(previousTool);
    }

    void selectTool(ToolId id)
    {
        if (id == activeTool || static_cast<std::size_t>(id) >= kToolCount)
            return;
        ToolContext ctx = toolContext();
        tools.get(activeTool).deactivate(ctx);
        previousTool = activeTool;
        activeTool = id;
        tools.get(id).activate(ctx);
        // The Text tab comes up with the Text tool and leaves with it.
        if (id == ToolId::Text)
            ribbonTab = kTextTab;
        else if (ribbonTab == kTextTab)
            ribbonTab = 0;
    }

    void finishToolWork()
    {
        ToolContext ctx = toolContext();
        currentTool().deactivate(ctx);
    }

    bool toolKey(const ToolKeyEvent& e)
    {
        ToolContext ctx = toolContext();
        const bool used = currentTool().onKey(ctx, e);
        applyToolRequests();
        return used;
    }

    // ---- Text entry ----
    bool editingText() { return currentTool().editingText(); }

    bool textKey(const TextKeyEvent& e)
    {
        if (!editingText())
            return false;
        // Styles belong to the whole box, so they change the option itself.
        if (e.key == TextKey::Bold)
            textOptions.bold = !textOptions.bold;
        else if (e.key == TextKey::Italic)
            textOptions.italic = !textOptions.italic;
        else if (e.key == TextKey::Underline)
            textOptions.underline = !textOptions.underline;
        else
        {
            ToolContext ctx = toolContext();
            return currentTool().onTextKey(ctx, e);
        }
        refreshTool();
        return true;
    }

    void textInput(const std::string& utf8)
    {
        ToolContext ctx = toolContext();
        currentTool().onText(ctx, utf8);
    }

    void textPreedit(const std::string& utf8, int cursorBegin)
    {
        ToolContext ctx = toolContext();
        currentTool().onPreedit(ctx, utf8, cursorBegin);
    }

    // Once per frame, so ribbon and palette changes show on the open text box.
    void refreshTool()
    {
        ToolContext ctx = toolContext();
        currentTool().refresh(ctx);
    }

private:
    ToolRequests toolRequests_; // what the tool of the current event asked for
};
