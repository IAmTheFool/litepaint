#pragma once
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

// What the TIFF reader and writer share: the byte order, the tags we read, and reading the
// entries of an image file directory (IFD). Pure, no liteui, no allocation from what a file
// claims: a value list is only read after its bytes are proven to be in the file.
//
// A TIFF is a header (byte order, 42, the offset of the first IFD), then IFDs: a count, 12-byte
// entries (tag, type, count, and the values themselves when they fit in 4 bytes, otherwise
// the offset of the values), and the offset of the next IFD. Only the first IFD is read.
namespace tiff
{
enum Tag : std::uint16_t
{
    ImageWidth = 256,
    ImageLength = 257,
    BitsPerSample = 258,
    Compression = 259,
    Photometric = 262,
    FillOrder = 266,
    StripOffsets = 273,
    Orientation = 274,
    SamplesPerPixel = 277,
    RowsPerStrip = 278,
    StripByteCounts = 279,
    XResolution = 282,
    YResolution = 283,
    PlanarConfig = 284,
    ResolutionUnit = 296,
    ColorMap = 320,
    TileWidth = 322,
    ExtraSamples = 338,
    SampleFormat = 339,
};

enum Type : std::uint16_t
{
    Byte = 1,
    Ascii = 2,
    Short = 3,
    Long = 4,
    Rational = 5,
};

inline bool looksLikeTiff(std::span<const std::uint8_t> b)
{
    if (b.size() < 4)
        return false;
    const bool little = b[0] == 'I' && b[1] == 'I' && (b[2] == 42 || b[2] == 43) && b[3] == 0;
    const bool big = b[0] == 'M' && b[1] == 'M' && b[2] == 0 && (b[3] == 42 || b[3] == 43);
    return little || big;
}

// Reads 16 and 32-bit numbers in the file's byte order. The caller has checked the bounds.
struct Reader
{
    std::span<const std::uint8_t> b;
    bool little = true;

    std::uint32_t u16(std::size_t at) const
    {
        const std::uint32_t lo = b[at], hi = b[at + 1];
        return little ? lo | (hi << 8) : (lo << 8) | hi;
    }
    std::uint32_t u32(std::size_t at) const
    {
        return little ? u16(at) | (u16(at + 2) << 16) : (u16(at) << 16) | u16(at + 2);
    }
};

inline std::size_t typeSize(std::uint32_t type)
{
    switch (type)
    {
    case 1: case 2: case 6: case 7: return 1;      // byte, ascii, signed byte, undefined
    case 3: case 8: return 2;                       // short, signed short
    case 4: case 9: case 11: return 4;              // long, signed long, float
    case 5: case 10: case 12: return 8;             // rational, signed rational, double
    default: return 0;
    }
}

struct Entry
{
    std::uint16_t tag = 0;
    std::uint32_t type = 0;
    std::uint32_t count = 0;
    std::size_t valueAt = 0; // where the values are: inside the entry, or at its offset
};

// The entries of the IFD at `ifdAt`, or false when the directory does not fit in the file.
// Entries whose values are not in the file are kept out, so a later lookup cannot read them.
inline bool readIfd(const Reader& r, std::size_t ifdAt, std::vector<Entry>& entries)
{
    entries.clear();
    if (ifdAt > r.b.size() || r.b.size() - ifdAt < 2)
        return false;
    const std::size_t n = r.u16(ifdAt);
    if ((r.b.size() - ifdAt - 2) / 12 < n)
        return false;
    for (std::size_t i = 0; i < n; ++i)
    {
        const std::size_t at = ifdAt + 2 + i * 12;
        Entry e;
        e.tag = static_cast<std::uint16_t>(r.u16(at));
        e.type = r.u16(at + 2);
        e.count = r.u32(at + 4);
        const std::size_t size = typeSize(e.type);
        if (size == 0 || e.count == 0)
            continue; // a type we do not know, or no values: ignore the entry
        const std::uint64_t bytes = static_cast<std::uint64_t>(e.count) * size;
        if (bytes <= 4)
            e.valueAt = at + 8;
        else
        {
            const std::uint64_t off = r.u32(at + 8);
            if (off > r.b.size() || r.b.size() - off < bytes)
                continue; // the values are outside the file
            e.valueAt = static_cast<std::size_t>(off);
        }
        entries.push_back(e);
    }
    return true;
}

inline const Entry* find(const std::vector<Entry>& entries, std::uint16_t tag)
{
    for (const Entry& e : entries)
        if (e.tag == tag)
            return &e;
    return nullptr;
}

// The values of a byte, short or long entry. False for any other type.
inline bool values(const Reader& r, const Entry& e, std::vector<std::uint32_t>& out)
{
    out.clear();
    if (e.type != Byte && e.type != Short && e.type != Long)
        return false;
    out.reserve(e.count); // the values are in the file, so `count` is no bigger than it
    for (std::uint32_t i = 0; i < e.count; ++i)
    {
        if (e.type == Byte)
            out.push_back(r.b[e.valueAt + i]);
        else if (e.type == Short)
            out.push_back(r.u16(e.valueAt + static_cast<std::size_t>(i) * 2));
        else
            out.push_back(r.u32(e.valueAt + static_cast<std::size_t>(i) * 4));
    }
    return true;
}
} // namespace tiff
