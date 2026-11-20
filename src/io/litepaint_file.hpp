#pragma once
#include <algorithm>
#include <fstream>
#include <istream>
#include <ostream>
#include <string>
#include <utility>
#include <vector>
#include "core/document/drawing.hpp"

// The .litepaint file: the stroke list as plain whitespace-separated text,
// one stroke per block:
//   LITEPAINT1
//   <strokeCount>
//   <r> <g> <b> <a> <width> <pointCount>
//   <x> <y>
//   <x> <y>
//   ...
// repeated per stroke. Coordinates are in document units (not scaled by zoom),
// so a save/open round-trip is zoom-independent. Depends on core/ only.
namespace litepaint
{
inline constexpr const char* kMagic = "LITEPAINT1";

inline void write(std::ostream& out, const Drawing& drawing)
{
    out << kMagic << "\n";
    out << drawing.strokes().size() << "\n";
    for (const Stroke& s : drawing.strokes())
    {
        out << static_cast<int>(s.color.r) << ' ' << static_cast<int>(s.color.g) << ' '
            << static_cast<int>(s.color.b) << ' ' << static_cast<int>(s.color.a) << ' '
            << s.width << ' ' << s.pts.size() << "\n";
        for (const Point& p : s.pts)
            out << p.x << ' ' << p.y << "\n";
    }
}

// Replaces `drawing` only if the whole stream parses.
inline bool read(std::istream& in, Drawing& drawing)
{
    std::string magic;
    if (!(in >> magic) || magic != kMagic)
        return false;

    size_t strokeCount = 0;
    if (!(in >> strokeCount))
        return false;

    std::vector<Stroke> loaded;
    // Don't trust the count for a huge up-front allocation.
    loaded.reserve(std::min<size_t>(strokeCount, 4096));
    for (size_t i = 0; i < strokeCount; ++i)
    {
        int r = 0, g = 0, b = 0, a = 255;
        float width = 1.0f;
        size_t pointCount = 0;
        if (!(in >> r >> g >> b >> a >> width >> pointCount))
            return false;

        Stroke s;
        s.color = Rgba8{static_cast<uint8_t>(std::clamp(r, 0, 255)),
                        static_cast<uint8_t>(std::clamp(g, 0, 255)),
                        static_cast<uint8_t>(std::clamp(b, 0, 255)),
                        static_cast<uint8_t>(std::clamp(a, 0, 255))};
        s.width = width;
        s.pts.reserve(std::min<size_t>(pointCount, 65536));
        for (size_t j = 0; j < pointCount; ++j)
        {
            Point p;
            if (!(in >> p.x >> p.y))
                return false;
            s.pts.push_back(p);
        }
        loaded.push_back(std::move(s));
    }

    drawing.setStrokes(std::move(loaded));
    return true;
}

inline bool save(const Drawing& drawing, const std::string& path)
{
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out)
        return false;
    write(out, drawing);
    return static_cast<bool>(out);
}

inline bool load(Drawing& drawing, const std::string& path)
{
    std::ifstream in(path, std::ios::binary);
    if (!in)
        return false;
    return read(in, drawing);
}
} // namespace litepaint
