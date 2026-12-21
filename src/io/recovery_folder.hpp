#pragma once
#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <fstream>
#include <iterator>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>
#include "core/document/artwork_snapshot.hpp"
#include "core/image/image_codec.hpp"
#include "io/atomic_file.hpp"
#include "io/config_folder.hpp"
#include "io/ora_file.hpp"
#include "io/recovery_meta.hpp"

// Where autosaved pictures live and how they are found again after a crash. A set is two files in the
// `recovery` folder of the configuration folder (io/config_folder.hpp):
//
//     autosave-<pid>-<start>.ora   the picture, every layer, as OpenRaster (io/ora_file.hpp)
//     autosave-<pid>-<start>.txt   what it was (io/recovery_meta.hpp)
//
// <pid> is the id of the process that wrote it and <start> the second it started, so two windows never
// share a set and a new run never writes over the leftovers of an old one that had the same process id.
//
// Who owns a set. A program that exits normally removes its own set, so a set that is still there belongs
// to a program that did not. But another window of LitePaint may be working right now, and a process id
// comes back after a while (and after a reboot), so a set counts as LIVE only when its process exists AND
// its owner wrote `beat` within kGraceSeconds. Anything else is an orphan, and orphans are what the next
// start offers to recover. A set whose files cannot be used (a crash in the middle of the first write
// leaves a half-named file) is deleted once its owner is gone.
//
// Nothing here is fatal and nothing throws: a folder that is missing, cannot be read or cannot be written is
// "no sets" or "false". No liteui, no globals: the clock and the process check are passed in.
namespace recoveryfile
{
inline constexpr std::string_view kFolderName = "recovery";
inline constexpr std::string_view kPrefix = "autosave-";
inline constexpr std::int64_t kGraceSeconds = 180;                // a beat older than this: the owner is gone or stuck
inline constexpr std::int64_t kKeepSeconds = 30LL * 24 * 3600;    // an orphan older than this is deleted unseen

using Alive = std::function<bool(std::uint32_t pid)>;

// Which run wrote a set.
struct Session
{
    std::uint32_t pid = 0;
    std::int64_t start = 0; // seconds since 1970 when the program started
};

namespace detail
{
inline std::string stemOf(Session s)
{
    std::string out(kPrefix);
    char buf[24];
    out.append(buf, std::to_chars(buf, buf + sizeof buf, s.pid).ptr);
    out += '-';
    out.append(buf, std::to_chars(buf, buf + sizeof buf, s.start).ptr);
    return out;
}

// "autosave-4242-1766199900" -> the session; nothing for any other text.
inline std::optional<Session> sessionOf(std::string_view stem)
{
    if (!stem.starts_with(kPrefix))
        return std::nullopt;
    stem.remove_prefix(kPrefix.size());
    const std::size_t dash = stem.find('-');
    if (dash == std::string_view::npos)
        return std::nullopt;
    const auto pid = parseNumber<std::uint32_t>(stem.substr(0, dash));
    const auto start = parseNumber<std::int64_t>(stem.substr(dash + 1));
    if (!pid || !start || *start < 0)
        return std::nullopt;
    return Session{*pid, *start};
}

// "autosave-4242-1766199900.txt.tmp" -> "autosave-4242-1766199900": the part before the first dot, when what
// follows is one of the four endings a set can have.
inline std::optional<std::string> stemInName(std::string_view name)
{
    const std::size_t dot = name.find('.');
    if (dot == std::string_view::npos)
        return std::nullopt;
    const std::string_view ending = name.substr(dot);
    if (ending != ".ora" && ending != ".txt" && ending != ".ora.tmp" && ending != ".txt.tmp")
        return std::nullopt;
    if (!sessionOf(name.substr(0, dot)))
        return std::nullopt;
    return std::string(name.substr(0, dot));
}

inline void removeQuietly(const std::filesystem::path& p)
{
    std::error_code ec;
    std::filesystem::remove(p, ec);
}
} // namespace detail

// `<config>/recovery`, or nothing when there is no configuration folder (then nothing is autosaved).
inline std::optional<std::filesystem::path> folderIn(const std::optional<std::filesystem::path>& config)
{
    if (!config)
        return std::nullopt;
    return *config / std::string(kFolderName);
}

inline std::filesystem::path metaPath(const std::filesystem::path& folder, Session s) { return folder / (detail::stemOf(s) + ".txt"); }
inline std::filesystem::path imagePath(const std::filesystem::path& folder, Session s) { return folder / (detail::stemOf(s) + ".ora"); }
inline std::string imageName(Session s) { return detail::stemOf(s) + ".ora"; }

// One autosaved picture that can be recovered.
struct Set
{
    std::filesystem::path metaFile;
    std::filesystem::path imageFile;
    Meta meta;
};

// Writes the meta file alone (atomically): the owner's sign of life, or the last step of a full write.
inline bool writeMeta(const std::filesystem::path& folder, Session s, const Meta& m)
{
    std::error_code ec;
    std::filesystem::create_directories(folder, ec);
    const std::string text = serialize(m);
    return fileio::writeBytesAtomically(metaPath(folder, s).string(), std::vector<std::uint8_t>(text.begin(), text.end()));
}

// Writes the picture, then the meta file (so a meta file never names a picture that is not there). `meta.image`
// is filled in. False with `error` when either could not be written; a picture that was written then stays
// (the owner removes it when it is no longer needed).
inline bool writeSet(const std::filesystem::path& folder, Session s, const ArtworkSnapshot& snap, Meta meta, const ImageCodec& codec,
                     std::string& error)
{
    std::error_code ec;
    std::filesystem::create_directories(folder, ec);
    meta.image = imageName(s);
    if (!ora::save(snap, imagePath(folder, s).string(), codec, error))
        return false;
    if (!writeMeta(folder, s, meta))
    {
        error = "The recovery file cannot be written";
        return false;
    }
    return true;
}

// Both files of the session's set are there.
inline bool exists(const std::filesystem::path& folder, Session s)
{
    std::error_code ec;
    return std::filesystem::exists(metaPath(folder, s), ec) && std::filesystem::exists(imagePath(folder, s), ec);
}

// Removes every file of the session's set, including a half-written one.
inline void removeSession(const std::filesystem::path& folder, Session s)
{
    const std::string stem = detail::stemOf(s);
    for (const char* ending : {".ora", ".txt", ".ora.tmp", ".txt.tmp"})
        detail::removeQuietly(folder / (stem + ending));
}

// Removes a set found by orphans().
inline void remove(const Set& set)
{
    const std::string stem = set.imageFile.stem().string();
    const std::filesystem::path folder = set.imageFile.parent_path();
    if (const auto s = detail::sessionOf(stem))
        removeSession(folder, *s);
    else
    {
        detail::removeQuietly(set.imageFile);
        detail::removeQuietly(set.metaFile);
    }
}

// The meta file at `file`, or nothing when it is missing, too big, unreadable or not one.
inline std::optional<Meta> readMeta(const std::filesystem::path& file)
{
    std::error_code ec;
    const std::uintmax_t size = std::filesystem::file_size(file, ec);
    if (ec || size > kMaxFileBytes)
        return std::nullopt;
    std::ifstream in(file, std::ios::binary);
    if (!in)
        return std::nullopt;
    const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    return parse(text);
}

// The sets in `folder` whose owner is gone, newest first. Call it once at start-up, before this run writes
// anything: a set of this very process id is then an old one (`ownPid` says which id is ours). `now` is
// seconds since 1970. Sets older than kKeepSeconds and sets that cannot be used (and whose owner is gone) are
// deleted on the way.
inline std::vector<Set> orphans(const std::filesystem::path& folder, std::int64_t now, std::uint32_t ownPid, const Alive& alive)
{
    std::set<std::string> stems;
    std::error_code ec;
    for (std::filesystem::directory_iterator it(folder, ec), end; !ec && it != end; it.increment(ec))
    {
        std::error_code entryEc;
        if (it->is_regular_file(entryEc))
            if (auto stem = detail::stemInName(it->path().filename().string()))
                stems.insert(std::move(*stem));
    }
    std::vector<Set> found;
    for (const std::string& stem : stems)
    {
        const std::optional<Session> parsed = detail::sessionOf(stem);
        if (!parsed) // stemInName only lets real ones through, so this does not happen
            continue;
        const Session s = *parsed;
        const std::optional<Meta> meta = readMeta(metaPath(folder, s));
        const bool usable = meta && meta->image == imageName(s) && exists(folder, s);
        const bool running = s.pid != ownPid && alive(s.pid);
        if (usable)
        {
            if (running && now - meta->beat <= kGraceSeconds)
                continue; // another window, working
            if (now - meta->saved > kKeepSeconds)
                removeSession(folder, s);
            else
                found.push_back(Set{metaPath(folder, s), imagePath(folder, s), *meta});
        }
        else if (!running)
            removeSession(folder, s);
    }
    std::ranges::sort(found, [](const Set& a, const Set& b) { return a.meta.saved != b.meta.saved ? a.meta.saved > b.meta.saved : a.imageFile < b.imageFile; });
    return found;
}
} // namespace recoveryfile
