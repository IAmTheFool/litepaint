#pragma once
#include <algorithm>
#include <charconv>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <istream>
#include <ostream>
#include <string>
#include <system_error>
#include <utility>
#include <vector>
#include "core/document/drawing.hpp"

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
// the same float, so a save/open round trip loses nothing. The format is
// documented in docs/file-format.md. Depends on core/ only.
namespace litepaint
{
inline constexpr const char* kMagicV1 = "LITEPAINT1";
inline constexpr const char* kMagicV2 = "LITEPAINT2";
inline constexpr const char* kMagic = "LITEPAINT3"; // the version written

namespace detail
{
// The shortest text that reads back as exactly `v`. A non-finite value (which
// no tool produces) is written as 0 so the file stays readable.
inline void putFloat(std::ostream& out, float v)
{
    if (!std::isfinite(v))
        v = 0.0f;
    char buf[32];
    const auto res = std::to_chars(buf, buf + sizeof buf, v);
    out.write(buf, res.ptr - buf);
}
} // namespace detail

inline void write(std::ostream& out, const Drawing& drawing)
{
    out << kMagic << "\n";
    out << drawing.width() << ' ' << drawing.height() << "\n";
    out << drawing.strokes().size() << "\n";
    for (const Stroke& s : drawing.strokes())
    {
        out << static_cast<int>(s.mode) << ' ' << static_cast<int>(s.color.r) << ' ' << static_cast<int>(s.color.g) << ' '
            << static_cast<int>(s.color.b) << ' ' << static_cast<int>(s.color.a) << ' ';
        detail::putFloat(out, s.width);
        out << ' ' << s.pts.size() << "\n";
        for (const Point& p : s.pts)
        {
            detail::putFloat(out, p.x);
            out << ' ';
            detail::putFloat(out, p.y);
            out << "\n";
        }
    }
}

// Replaces `drawing` (strokes and page size) only if the whole stream parses.
inline bool read(std::istream& in, Drawing& drawing)
{
    std::string magic;
    if (!(in >> magic) || (magic != kMagic && magic != kMagicV2 && magic != kMagicV1))
        return false;
    const bool hasSize = magic != kMagicV1;   // version 1 has no size line
    const bool hasMode = magic == kMagic;     // versions 1 and 2 have no stroke mode

    int pageW = static_cast<int>(kPageW), pageH = static_cast<int>(kPageH); // what version 1 means
    if (hasSize)
    {
        if (!(in >> pageW >> pageH))
            return false;
        if (pageW < kMinPageSize || pageW > kMaxPageSize || pageH < kMinPageSize || pageH > kMaxPageSize)
            return false;
    }

    size_t strokeCount = 0;
    if (!(in >> strokeCount))
        return false;

    std::vector<Stroke> loaded;
    // Don't trust the count for a huge up-front allocation.
    loaded.reserve(std::min<size_t>(strokeCount, 4096));
    for (size_t i = 0; i < strokeCount; ++i)
    {
        int mode = 0, r = 0, g = 0, b = 0, a = 255;
        float width = 1.0f;
        size_t pointCount = 0;
        if (hasMode && !(in >> mode))
            return false;
        if (mode != static_cast<int>(StrokeMode::Normal) && mode != static_cast<int>(StrokeMode::Erase))
            return false; // a mode this version does not know: refuse, never guess
        if (!(in >> r >> g >> b >> a >> width >> pointCount) || !std::isfinite(width))
            return false;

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
            if (!(in >> p.x >> p.y) || !std::isfinite(p.x) || !std::isfinite(p.y))
                return false;
            s.pts.push_back(p);
        }
        loaded.push_back(std::move(s));
    }

    drawing.setDocument(std::move(loaded), pageW, pageH);
    return true;
}

// Writes to "<path>.tmp" and renames it over `path`, so a failed or interrupted
// save never leaves a half-written file where the old one was. False if the
// file could not be written (the old file, if any, is untouched).
inline bool save(const Drawing& drawing, const std::string& path)
{
    const std::string tmp = path + ".tmp";
    {
        std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
        if (!out)
            return false;
        write(out, drawing);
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

inline bool load(Drawing& drawing, const std::string& path)
{
    std::ifstream in(path, std::ios::binary);
    if (!in)
        return false;
    return read(in, drawing);
}
} // namespace litepaint
