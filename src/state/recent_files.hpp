#pragma once
#include <algorithm>
#include <cstddef>
#include <functional>
#include <string>
#include <utility>
#include <vector>
#include "io/file_name.hpp"
#include "io/recent_files_file.hpp"

// The files opened or saved last, newest first, at most kMax (10): what the File menu lists. A
// plain list with no liteui and no disk: AppState adds a path when a file was opened or saved
// (state/app_state.hpp), the File menu reads it, and `onChange` lets whoever owns the
// config file (App) write it out. Paths are compared as they are given, so the same path
// is never listed twice and opening a listed file moves it to the top.
class RecentFiles
{
public:
    static constexpr std::size_t kMax = recentfile::kMaxEntries;

    const std::vector<std::string>& paths() const { return paths_; }
    std::size_t size() const { return paths_.size(); }
    bool empty() const { return paths_.empty(); }

    // Moves `path` to the top (or puts it there), dropping the oldest past kMax. An empty path
    // is ignored.
    void add(const std::string& path)
    {
        if (path.empty())
            return;
        std::vector<std::string> next{path};
        for (const std::string& p : paths_)
            if (p != path && next.size() < kMax)
                next.push_back(p);
        replace(std::move(next));
    }

    // Takes a path out (a file that could no longer be opened). No change when it is not listed.
    void remove(const std::string& path)
    {
        std::vector<std::string> next;
        for (const std::string& p : paths_)
            if (p != path)
                next.push_back(p);
        replace(std::move(next));
    }

    void clear() { replace({}); }

    // Fills the list from what was read from the config file: empty paths and repeats are
    // dropped, at most kMax kept, in the order given. Does not call `onChange`: nothing needs
    // writing back.
    void load(const std::vector<std::string>& paths)
    {
        std::vector<std::string> next;
        for (const std::string& p : paths)
            if (!p.empty() && next.size() < kMax && std::find(next.begin(), next.end(), p) == next.end())
                next.push_back(p);
        if (next != paths_)
        {
            paths_ = std::move(next);
            ++revision_;
        }
    }

    // Bumped by every change, so a view can tell the list moved.
    unsigned revision() const { return revision_; }

    // Called after a change that came from the user's actions (not from load()), with the new list.
    std::function<void(const std::vector<std::string>&)> onChange;

    // The menu text of entry `i`: "1  name.png" (numbered from 1), the file name only, and a long
    // name cut in the middle so the extension stays visible. Empty when there is no entry `i`.
    std::string label(std::size_t i, std::size_t maxNameBytes = 36) const
    {
        if (i >= paths_.size())
            return {};
        return std::to_string(i + 1) + "  " + shorten(baseName(paths_[i]), maxNameBytes);
    }

    // `name` cut to about `maxBytes` with "..." in the middle, never inside a UTF-8 character.
    static std::string shorten(const std::string& name, std::size_t maxBytes)
    {
        if (name.size() <= maxBytes || maxBytes < 8)
            return name;
        const std::size_t keep = maxBytes - 3;
        std::size_t head = keep - keep / 2, tail = keep / 2;
        auto isTrail = [](char c) { return (static_cast<unsigned char>(c) & 0xC0u) == 0x80u; };
        while (head > 0 && isTrail(name[head]))
            --head; // do not end the head in the middle of a character
        std::size_t from = name.size() - tail;
        while (from < name.size() && isTrail(name[from]))
            ++from; // nor start the tail in the middle of one
        return name.substr(0, head) + "..." + name.substr(from);
    }

private:
    void replace(std::vector<std::string> next)
    {
        if (next == paths_)
            return;
        paths_ = std::move(next);
        ++revision_;
        if (onChange)
            onChange(paths_);
    }

    std::vector<std::string> paths_;
    unsigned revision_ = 0;
};
