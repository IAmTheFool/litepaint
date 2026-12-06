#pragma once
#include <cstddef>
#include <deque>
#include <memory>
#include <utility>
#include <vector>
#include "core/document/stroke.hpp"

// The part of a document that edits change: the strokes and the page size.
struct Page
{
    std::vector<Stroke> strokes;
    int width = 0;
    int height = 0;
};

// One undoable edit. apply() does it, revert() takes it back; both must leave
// the page exactly as it was before the matching call. A command owns whatever
// it removed from the page, so a stroke is moved, never copied.
class Command
{
public:
    virtual ~Command() = default;
    virtual void apply(Page& page) = 0;
    virtual void revert(Page& page) = 0;
};

// Puts one stroke at the top of the page. Built with a stroke (addStroke), or
// empty when the stroke was already drawn live and is only being recorded.
class AddStrokeCommand final : public Command
{
public:
    AddStrokeCommand() = default;
    explicit AddStrokeCommand(Stroke stroke) : held_{std::move(stroke)} {}

    void apply(Page& page) override
    {
        page.strokes.push_back(std::move(held_.back()));
        held_.pop_back();
    }
    void revert(Page& page) override
    {
        held_.push_back(std::move(page.strokes.back()));
        page.strokes.pop_back();
    }

private:
    // Holds the stroke while the command is not applied. Empty while it is.
    std::vector<Stroke> held_;
};

// Removes every stroke. Reverting puts them back, in order.
class ClearCommand final : public Command
{
public:
    void apply(Page& page) override
    {
        held_ = std::move(page.strokes);
        page.strokes.clear();
    }
    void revert(Page& page) override
    {
        page.strokes = std::move(held_);
        held_.clear();
    }

private:
    std::vector<Stroke> held_;
};

// Changes the page size. The strokes are untouched, so reverting only needs
// the old size.
class ResizeCommand final : public Command
{
public:
    ResizeCommand(int oldW, int oldH, int newW, int newH) : oldW_(oldW), oldH_(oldH), newW_(newW), newH_(newH) {}

    void apply(Page& page) override
    {
        page.width = newW_;
        page.height = newH_;
    }
    void revert(Page& page) override
    {
        page.width = oldW_;
        page.height = oldH_;
    }

private:
    int oldW_, oldH_, newW_, newH_;
};

// The undo and redo stacks. It does not know what a Drawing is: it applies
// commands to a Page it is handed.
class History
{
public:
    History() = default;
    // Commands are owned, so a History moves but is never copied. Spelled out
    // because std::deque<unique_ptr> still reports itself copyable to
    // std::is_copy_constructible: the error would only show where it is used.
    History(const History&) = delete;
    History& operator=(const History&) = delete;
    History(History&&) noexcept = default;
    History& operator=(History&&) noexcept = default;

    // The most undo steps kept. The oldest is dropped past this, which is safe
    // because a command only needs the page as the step after it left it.
    static constexpr std::size_t kMaxSteps = 1000;

    bool canUndo() const { return !undo_.empty(); }
    bool canRedo() const { return !redo_.empty(); }

    // Applies `cmd` to the page and records it. Discards the redo steps.
    void execute(Page& page, std::unique_ptr<Command> cmd)
    {
        cmd->apply(page);
        record(std::move(cmd));
    }

    // Records an edit that is already on the page. Discards the redo steps.
    void record(std::unique_ptr<Command> cmd)
    {
        redo_.clear();
        undo_.push_back(std::move(cmd));
        if (undo_.size() > kMaxSteps)
            undo_.pop_front();
    }

    void discardRedo() { redo_.clear(); }

    bool undo(Page& page)
    {
        if (undo_.empty())
            return false;
        std::unique_ptr<Command> cmd = std::move(undo_.back());
        undo_.pop_back();
        cmd->revert(page);
        redo_.push_back(std::move(cmd));
        return true;
    }

    bool redo(Page& page)
    {
        if (redo_.empty())
            return false;
        std::unique_ptr<Command> cmd = std::move(redo_.back());
        redo_.pop_back();
        cmd->apply(page);
        undo_.push_back(std::move(cmd));
        return true;
    }

    void reset()
    {
        undo_.clear();
        redo_.clear();
    }

    std::size_t undoSteps() const { return undo_.size(); }
    std::size_t redoSteps() const { return redo_.size(); }

private:
    std::deque<std::unique_ptr<Command>> undo_;
    std::vector<std::unique_ptr<Command>> redo_;
};
