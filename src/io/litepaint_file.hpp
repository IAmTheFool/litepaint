#pragma once
#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <istream>
#include <optional>
#include <ostream>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>
#include "core/document/drawing.hpp"
#include "io/text_numbers.hpp"

// The .litepaint file: the page size and the stroke list as plain
// whitespace-separated text, one stroke per block:
//   LITEPAINT3
//   <width> <height>
//   <strokeCount>
//   <mode> <r> <g> <b> <a> <width> <pointCount>
//   <x> <y>
//   <x> <y>
//   ...
// repeated per stroke. Coordinates are in document units (not scaled by zoom),
// so a save/open round-trip is zoom-independent. <mode> is 0 (normal) or 1
// (erase), see StrokeMode. Version 2 (LITEPAINT2) is the same without <mode>
// (every stroke is normal). Version 1 (LITEPAINT1) also has no size line and
// means the default page (816 x 1056). Both are still read, never written.
// Numbers are written in the shortest form that reads back as exactly
// the same float, so a save/open round trip loses nothing, and the same way on
// every machine (see io/text_numbers.hpp). The format is documented in
// docs/file-format.md. Depends on core/ only.
namespace litepaint
{
// The version written, and the oldest still read. A file says which one it is
// in its first word, "LITEPAINT" and the number.
inline constexpr int kOldestVersion = 1;
inline constexpr int kCurrentVersion = 3;

namespace detail
{
inline constexpr std::string_view kMagicPrefix = "LITEPAINT";

// What the layout of each version has. A released version never changes, so a
// new version only adds a line here (and raises kCurrentVersion); the versions
// before it keep exactly the reading they had. Never test "is this the current
// version": that is how an old file gets read as a new one when the current
// version moves on.
struct Features
{
    bool pageSize;   // a "<width> <height>" line after the magic (version 2 on)
    bool strokeMode; // a <mode> before each stroke's color (version 3 on)
};

constexpr Features featuresOf(int version)
{
    return Features{version >= 2, version >= 3};
}

// The version a magic word names, or 0 when it is not one: "LITEPAINT" and the
// number written plainly (no sign, no leading zero, no other text).
inline int versionOf(std::string_view magic)
{
    if (magic.size() <= kMagicPrefix.size() || magic.substr(0, kMagicPrefix.size()) != kMagicPrefix)
        return 0;
    const std::string_view digits = magic.substr(kMagicPrefix.size());
    if (digits.size() > 4 || digits[0] == '0')
        return 0;
    int version = 0;
    for (char c : digits)
    {
        if (c < '0' || c > '9')
            return 0;
        version = version * 10 + (c - '0');
    }
    return version;
}

// Writes the whole document: the one body behind every write().
inline void writeDocument(std::ostream& out, int width, int height, const std::vector<Stroke>& strokes)
{
    out.write(kMagicPrefix.data(), static_cast<std::streamsize>(kMagicPrefix.size()));
    textnum::putInt(out, kCurrentVersion);
    out.put('\n');
    textnum::putInt(out, width);
    out.put(' ');
    textnum::putInt(out, height);
    out.put('\n');
    textnum::putSize(out, strokes.size());
    out.put('\n');
    for (const Stroke& s : strokes)
    {
        textnum::putInt(out, static_cast<int>(s.mode));
        for (const int channel : {s.color.r, s.color.g, s.color.b, s.color.a})
        {
            out.put(' ');
            textnum::putInt(out, channel);
        }
        out.put(' ');
        textnum::putFloat(out, s.width);
        out.put(' ');
        textnum::putSize(out, s.pts.size());
        out.put('\n');
        for (const Point& p : s.pts)
        {
            textnum::putFloat(out, p.x);
            out.put(' ');
            textnum::putFloat(out, p.y);
            out.put('\n');
        }
    }
}
} // namespace detail

// A drawing, or a snapshot of one (what a worker thread writes, see
// Drawing::snapshot): the same bytes either way.
inline void write(std::ostream& out, const Drawing& drawing)
{
    detail::writeDocument(out, drawing.width(), drawing.height(), drawing.strokes());
}
inline void write(std::ostream& out, const DrawingSnapshot& snapshot)
{
    detail::writeDocument(out, snapshot.page.width, snapshot.page.height, snapshot.page.strokes);
}

// A document read from a stream, not yet in any drawing.
struct Loaded
{
    std::vector<Stroke> strokes;
    int width = 0;
    int height = 0;
};

// Reads a whole document, or nothing: an empty result means the stream is not a
// valid file, and nothing else is touched. Pure (no drawing, no globals), so it
// can run on a worker thread; the caller applies the result on the UI thread.
// Numbers are read strictly (see textnum::TokenReader), and the file must be
// exactly what its counts say: it cannot stop inside its last number, and
// nothing but whitespace may follow the last stroke. (A count that is too small
// or a missing word would otherwise open as a smaller picture, and saving it
// would replace the original.)
inline std::optional<Loaded> parse(std::istream& in)
{
    textnum::TokenReader tokens(in);

    std::string_view magic;
    if (!tokens.next(magic))
        return std::nullopt;
    const int version = detail::versionOf(magic);
    if (version < kOldestVersion || version > kCurrentVersion)
        return std::nullopt; // not a LitePaint file, or one from a newer LitePaint
    const detail::Features features = detail::featuresOf(version);

    int pageW = static_cast<int>(kPageW), pageH = static_cast<int>(kPageH); // what version 1 means
    if (features.pageSize)
    {
        if (!tokens.readInt(pageW) || !tokens.readInt(pageH))
            return std::nullopt;
        if (pageW < kMinPageSize || pageW > kMaxPageSize || pageH < kMinPageSize || pageH > kMaxPageSize)
            return std::nullopt;
    }

    size_t strokeCount = 0;
    if (!tokens.readSize(strokeCount))
        return std::nullopt;

    std::vector<Stroke> loaded;
    // Don't trust the count for a huge up-front allocation.
    loaded.reserve(std::min<size_t>(strokeCount, 4096));
    for (size_t i = 0; i < strokeCount; ++i)
    {
        int mode = static_cast<int>(StrokeMode::Normal);
        int r = 0, g = 0, b = 0, a = 255;
        float width = 1.0f;
        size_t pointCount = 0;
        if (features.strokeMode && !tokens.readInt(mode))
            return std::nullopt;
        if (mode != static_cast<int>(StrokeMode::Normal) && mode != static_cast<int>(StrokeMode::Erase))
            return std::nullopt; // a mode this version does not know: refuse, never guess
        if (!tokens.readInt(r) || !tokens.readInt(g) || !tokens.readInt(b) || !tokens.readInt(a) ||
            !tokens.readFloat(width) || !tokens.readSize(pointCount))
            return std::nullopt;

        Stroke s;
        s.mode = static_cast<StrokeMode>(mode);
        s.color = Rgba8{static_cast<uint8_t>(std::clamp(r, 0, 255)),
                        static_cast<uint8_t>(std::clamp(g, 0, 255)),
                        static_cast<uint8_t>(std::clamp(b, 0, 255)),
                        static_cast<uint8_t>(std::clamp(a, 0, 255))};
        s.width = width;
        s.pts.reserve(std::min<size_t>(pointCount, 65536));
        for (size_t j = 0; j < pointCount; ++j)
        {
            Point p;
            if (!tokens.readFloat(p.x) || !tokens.readFloat(p.y))
                return std::nullopt;
            s.pts.push_back(p);
        }
        loaded.push_back(std::move(s));
    }

    // A file cut off inside its last number would still read as a number, and
    // more data than the counts allow means a count is wrong.
    if (!tokens.lastTokenTerminated() || !tokens.atEnd())
        return std::nullopt;

    return Loaded{std::move(loaded), pageW, pageH};
}

// Replaces `drawing` (strokes and page size) only if the whole stream parses.
inline bool read(std::istream& in, Drawing& drawing)
{
    std::optional<Loaded> loaded = parse(in);
    if (!loaded)
        return false;
    drawing.setDocument(std::move(loaded->strokes), loaded->width, loaded->height);
    return true;
}

namespace detail
{
// Writes to "<path>.tmp" and renames it over `path`; `writeTo(ostream&)` makes
// the bytes. Shared by every save() so they cannot drift apart.
template <class WriteTo>
bool saveAtomically(const std::string& path, WriteTo writeTo)
{
    const std::string tmp = path + ".tmp";
    {
        std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
        if (!out)
            return false;
        writeTo(out);
        out.flush();
        if (!out)
        {
            out.close();
            std::error_code ignore;
            std::filesystem::remove(tmp, ignore);
            return false;
        }
    }
    std::error_code ec;
    std::filesystem::rename(tmp, path, ec);
    if (ec)
    {
        std::error_code ignore;
        std::filesystem::remove(tmp, ignore);
        return false;
    }
    return true;
}
} // namespace detail

// Writes to "<path>.tmp" and renames it over `path`, so a failed or interrupted
// save never leaves a half-written file where the old one was. False if the
// file could not be written (the old file, if any, is untouched). The snapshot
// form touches nothing shared, so it is the one a worker thread runs.
inline bool save(const Drawing& drawing, const std::string& path)
{
    return detail::saveAtomically(path, [&](std::ostream& out) { write(out, drawing); });
}
inline bool save(const DrawingSnapshot& snapshot, const std::string& path)
{
    return detail::saveAtomically(path, [&](std::ostream& out) { write(out, snapshot); });
}

// Reads the file at `path`, or nothing when it is missing or not a valid file.
// Pure like parse(): safe on a worker thread.
inline std::optional<Loaded> loadFile(const std::string& path)
{
    std::ifstream in(path, std::ios::binary);
    if (!in)
        return std::nullopt;
    return parse(in);
}

inline bool load(Drawing& drawing, const std::string& path)
{
    std::optional<Loaded> loaded = loadFile(path);
    if (!loaded)
        return false;
    drawing.setDocument(std::move(loaded->strokes), loaded->width, loaded->height);
    return true;
}
} // namespace litepaint
