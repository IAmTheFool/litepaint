#pragma once
#include <algorithm>
#include <cstddef>
#include <string>
#include <utility>
#include <vector>
#include "core/text/text_engine.hpp"

// The text being typed, its caret, selection and undo. Where the caret may go
// comes from a TextShape; this class only keeps what was chosen.
class TextEditor
{
public:
    const std::string& text() const { return text_; }
    TextPos caret() const { return caret_; }
    std::size_t anchor() const { return anchor_; }
    bool hasSelection() const { return anchor_ != caret_.index; }
    std::size_t selectionStart() const { return std::min(anchor_, caret_.index); }
    std::size_t selectionEnd() const { return std::max(anchor_, caret_.index); }
    std::string selected() const { return text_.substr(selectionStart(), selectionEnd() - selectionStart()); }

    void clear() { *this = TextEditor{}; }

    // Moves the caret; `extend` keeps the other end of the selection where it is.
    void moveTo(TextPos pos, bool extend)
    {
        pos.index = std::min(pos.index, text_.size());
        caret_ = pos;
        if (!extend)
            anchor_ = pos.index;
        typing_ = false;
    }

    void select(std::size_t from, std::size_t to)
    {
        moveTo(TextPos{from, false}, false);
        moveTo(TextPos{to, false}, true);
    }
    void selectAll() { select(0, text_.size()); }

    // Replaces the selection. A run of typed characters is one undo step.
    // '\r' and other control characters are dropped (a pasted CRLF is one '\n').
    void insert(const std::string& utf8, bool typed)
    {
        std::string clean;
        for (const char c : utf8)
            if (static_cast<unsigned char>(c) >= 0x20 ? c != 0x7F : (c == '\n' || c == '\t'))
                clean += c;
        if (clean.empty() || text_.size() + clean.size() > kMaxBytes)
            return;
        if (!(typed && typing_ && !hasSelection()))
            remember();
        const std::size_t from = selectionStart();
        text_.replace(from, selectionEnd() - from, clean);
        caret_ = TextPos{from + clean.size(), false};
        anchor_ = caret_.index;
        typing_ = typed && clean != " " && clean != "\n";
    }

    // Removes the selection, or without one the bytes between the caret and `other`.
    void erase(std::size_t other)
    {
        const std::size_t end = std::min(other, text_.size());
        const std::size_t from = hasSelection() ? selectionStart() : std::min(caret_.index, end);
        const std::size_t to = hasSelection() ? selectionEnd() : std::max(caret_.index, end);
        if (from == to)
            return;
        remember();
        text_.erase(from, to - from);
        caret_ = TextPos{from, false};
        anchor_ = from;
        typing_ = false;
    }

    bool undo() { return step(undo_, redo_); }
    bool redo() { return step(redo_, undo_); }

private:
    static constexpr std::size_t kMaxBytes = 20000; // far more than a picture can show
    static constexpr std::size_t kMaxSteps = 100;

    struct Snapshot
    {
        std::string text;
        std::size_t caret = 0, anchor = 0;
    };

    Snapshot now() const { return Snapshot{text_, caret_.index, anchor_}; }

    void remember()
    {
        undo_.push_back(now());
        if (undo_.size() > kMaxSteps)
            undo_.erase(undo_.begin());
        redo_.clear();
    }

    bool step(std::vector<Snapshot>& from, std::vector<Snapshot>& to)
    {
        if (from.empty())
            return false;
        to.push_back(now());
        const Snapshot s = std::move(from.back());
        from.pop_back();
        text_ = s.text;
        caret_ = TextPos{s.caret, false};
        anchor_ = s.anchor;
        typing_ = false;
        return true;
    }

    std::string text_;
    TextPos caret_;
    std::size_t anchor_ = 0;
    bool typing_ = false;
    std::vector<Snapshot> undo_, redo_;
};
