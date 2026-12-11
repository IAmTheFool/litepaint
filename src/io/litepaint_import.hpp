#pragma once
#include <algorithm>
#include <cstdint>
#include <istream>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>
#include "core/color/rgba.hpp"
#include "core/document/artwork.hpp"
#include "core/document/painter.hpp"
#include "core/geometry/point.hpp"
#include "core/geometry/smoothing.hpp"
#include "core/raster/bitmap.hpp"
#include "core/raster/lines.hpp"
#include "io/text_numbers.hpp"

// Opening the old .litepaint files. LitePaint used to keep a drawing as a list of
// strokes in this plain text format; it now keeps pixels and saves PNG or JPEG
// (Decision D4), so this file only READS the old format, and turns the strokes into
// a bitmap. Nothing here writes it.
//
//   LITEPAINT3
//   <width> <height>
//   <strokeCount>
//   <mode> <r> <g> <b> <a> <width> <pointCount>
//   <x> <y>
//   <x> <y>
//   ...
// repeated per stroke; <mode> is 0 (normal) or 1 (erase). Version 2 (LITEPAINT2)
// has no <mode> (every stroke is normal). Version 1 (LITEPAINT1) also has no size
// line and means the default page (816 x 1056). The format is documented in
// docs/file-format.md. Depends on core/ only.
namespace litepaint
{
// The oldest and the newest version still read. A file says which one it is in its
// first word, "LITEPAINT" and the number.
inline constexpr int kOldestVersion = 1;
inline constexpr int kNewestVersion = 3;

// How a stroke of an old file painted: normally, or by erasing to the page color.
enum class StrokeMode : std::uint8_t
{
    Normal = 0,
    Erase = 1,
};

// One stroke of an old file: its sampled points, color (alpha is the opacity), line
// width, and mode. Coordinates are document units.
struct Stroke
{
    std::vector<Point> pts;
    Rgba8 color;
    float width = 1.0f;
    StrokeMode mode = StrokeMode::Normal;
};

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

} // namespace detail

// The strokes and page size of an old file, not yet a picture.
struct Loaded
{
    std::vector<Stroke> strokes;
    int width = 0;
    int height = 0;
};

// Reads a whole file, or nothing: an empty result means the stream is not a valid
// file. Pure (no globals), so it can run on a worker thread.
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
    if (version < kOldestVersion || version > kNewestVersion)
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

// True when `bytes` begins like a .litepaint file ("LITEPAINT").
inline bool looksLikeLitepaint(std::string_view bytes)
{
    return bytes.substr(0, detail::kMagicPrefix.size()) == detail::kMagicPrefix;
}

// The picture the strokes make: a white page of the file's size, with each stroke
// painted in order exactly as the pen paints (its points smoothed, drawn as round
// lines, one translucent coat however much a stroke overlaps itself). An erase
// stroke paints the page color. Pure, so it can run on a worker thread.
inline Bitmap rasterize(const Loaded& loaded)
{
    Bitmap bitmap(loaded.width, loaded.height, kPageColor);
    PlainSurface surface(bitmap);
    for (const Stroke& s : loaded.strokes)
    {
        if (s.pts.empty())
            continue;
        Painter painter(surface, s.mode == StrokeMode::Erase ? kPageColor : s.color);
        painter.draw(
            [&](Painter& sink)
            {
                raster::CapsulePath<Painter> path(sink, s.width, sink.clip());
                if (s.pts.size() == 1)
                    path.dot(s.pts[0]);
                else
                    smoothPath(s.pts, path);
            });
    }
    return bitmap;
}
} // namespace litepaint
