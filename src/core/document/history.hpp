#pragma once
#include <cstddef>
#include <deque>
#include <memory>
#include <optional>
#include <utility>
#include <vector>
#include "core/geometry/irect.hpp"
#include "core/raster/bitmap.hpp"

// The part of a document that edits change: the picture. (Layers will
// grow this struct.)
struct Page
{
    Bitmap bitmap;
};

// One undoable edit. apply() does it, revert() takes it back; both must leave the
// page exactly as it was before the matching call, and both return the box of
// pixels they changed (a box that is too big is fine, one that is too small is a
// bug: the canvas repaints only that). bytes() is the memory the command holds,
// which the history counts against its budget.
class Command
{
public:
    virtual ~Command() = default;
    virtual IRect apply(Page& page) = 0;
    virtual IRect revert(Page& page) = 0;
    virtual std::size_t bytes() const { return 0; }
};

// The undo and redo stacks. It does not know what an Artwork is: it applies
// commands to a Page it is handed.
//
// It keeps at most kMaxSteps undo steps AND at most `budget` bytes of them (the
// default is 256 MiB), dropping the OLDEST first. The newest step is never dropped
// to meet the budget, even when it alone is bigger: the last thing the user did
// can always be undone. Redo steps are not counted: they hold what undo steps held.
// A change of picture size (Crop): both whole bitmaps, counted against the budget.
class ReplaceBitmapCommand final : public Command
{
public:
    // Holds ONE bitmap: the one that is not on the page. apply and revert swap it
    // with the page's, so they must alternate, starting with apply (History does).
    explicit ReplaceBitmapCommand(Bitmap after) : held_(std::move(after)) {}
    IRect apply(Page& page) override { return swapWith(page); }
    IRect revert(Page& page) override { return swapWith(page); }
    // Asked after apply: the old picture.
    std::size_t bytes() const override { return held_.byteSize(); }

private:
    IRect swapWith(Page& page)
    {
        std::swap(page.bitmap, held_);
        return page.bitmap.bounds();
    }
    Bitmap held_;
};

class History
{
public:
    static constexpr std::size_t kMaxSteps = 50; // what classic Paint keeps
    static constexpr std::size_t kDefaultByteBudget = std::size_t{256} << 20;

    explicit History(std::size_t byteBudget = kDefaultByteBudget) : budget_(byteBudget) {}
    // Commands are owned, so a History moves but is never copied. Spelled out
    // because std::deque<unique_ptr> still reports itself copyable to
    // std::is_copy_constructible: the error would only show where it is used.
    History(const History&) = delete;
    History& operator=(const History&) = delete;
    History(History&&) noexcept = default;
    History& operator=(History&&) noexcept = default;

    bool canUndo() const { return !undo_.empty(); }
    bool canRedo() const { return !redo_.empty(); }
    std::size_t undoSteps() const { return undo_.size(); }
    std::size_t redoSteps() const { return redo_.size(); }
    std::size_t undoBytes() const { return undoBytes_; }
    std::size_t byteBudget() const { return budget_; }

    // Applies `cmd` to the page and records it. Discards the redo steps. Returns
    // what apply() changed.
    IRect execute(Page& page, std::unique_ptr<Command> cmd)
    {
        const IRect box = cmd->apply(page);
        record(std::move(cmd));
        return box;
    }

    // Records an edit that is already on the page. Discards the redo steps.
    void record(std::unique_ptr<Command> cmd)
    {
        redo_.clear();
        const std::size_t bytes = cmd->bytes();
        undo_.push_back(Entry{std::move(cmd), bytes});
        undoBytes_ += bytes;
        while (undo_.size() > kMaxSteps || (undoBytes_ > budget_ && undo_.size() > 1))
        {
            undoBytes_ -= undo_.front().bytes;
            undo_.pop_front();
        }
    }

    void discardRedo() { redo_.clear(); }

    // Takes back the newest step; the box of changed pixels, or nothing when there is none.
    std::optional<IRect> undo(Page& page)
    {
        if (undo_.empty())
            return std::nullopt;
        Entry e = std::move(undo_.back());
        undo_.pop_back();
        undoBytes_ -= e.bytes;
        const IRect box = e.cmd->revert(page);
        redo_.push_back(std::move(e));
        return box;
    }

    std::optional<IRect> redo(Page& page)
    {
        if (redo_.empty())
            return std::nullopt;
        Entry e = std::move(redo_.back());
        redo_.pop_back();
        const IRect box = e.cmd->apply(page);
        undoBytes_ += e.bytes;
        undo_.push_back(std::move(e));
        return box;
    }

    void reset()
    {
        undo_.clear();
        redo_.clear();
        undoBytes_ = 0;
    }

private:
    struct Entry
    {
        std::unique_ptr<Command> cmd;
        std::size_t bytes = 0;
    };

    std::deque<Entry> undo_;
    std::vector<Entry> redo_;
    std::size_t undoBytes_ = 0;
    std::size_t budget_;
};
