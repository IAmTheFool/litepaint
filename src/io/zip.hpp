#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>
#include "io/inflate.hpp"

// The zip container of an OpenRaster file (io/ora_file.hpp). Pure functions on bytes, no files, no
// globals: safe on a worker thread.
//
// WRITING stores every entry (method 0, no compression): the entries are PNGs, which are compressed
// already, so deflating them again would cost time and gain nothing. No zip64: a file or an entry of 4 GiB
// or more is refused.
//
// READING takes stored and deflated entries (every zip tool writes deflate) from the central directory,
// checks each entry's CRC-32 and never trusts a size: offsets and lengths are checked against the file,
// the count of entries is limited, and an entry is refused when it would inflate to more than the limit
// the caller gives (a zip bomb makes an error, not an out-of-memory crash). Encrypted entries, split
// archives and other methods are refused.
namespace zip
{

inline constexpr std::size_t kMaxEntries = 4096;
inline constexpr std::uint64_t kLimit32 = 0xFFFFFFFFull;

inline std::uint32_t crc32(std::span<const std::uint8_t> data)
{
    static const std::array<std::uint32_t, 256> table = []
    {
        std::array<std::uint32_t, 256> t{};
        for (std::uint32_t i = 0; i < 256; ++i)
        {
            std::uint32_t c = i;
            for (int k = 0; k < 8; ++k)
                c = (c & 1u) ? 0xEDB88320u ^ (c >> 1) : c >> 1;
            t[i] = c;
        }
        return t;
    }();
    std::uint32_t c = 0xFFFFFFFFu;
    for (const std::uint8_t b : data)
        c = table[(c ^ b) & 0xFFu] ^ (c >> 8);
    return c ^ 0xFFFFFFFFu;
}

namespace detail
{
inline void put16(std::vector<std::uint8_t>& o, std::uint32_t v)
{
    o.push_back(static_cast<std::uint8_t>(v));
    o.push_back(static_cast<std::uint8_t>(v >> 8));
}
inline void put32(std::vector<std::uint8_t>& o, std::uint32_t v)
{
    put16(o, v & 0xFFFFu);
    put16(o, v >> 16);
}
inline std::uint32_t get16(std::span<const std::uint8_t> d, std::size_t at) { return d[at] | (static_cast<std::uint32_t>(d[at + 1]) << 8); }
inline std::uint32_t get32(std::span<const std::uint8_t> d, std::size_t at) { return get16(d, at) | (get16(d, at + 2) << 16); }
} // namespace detail

// Builds a zip in memory, entry by entry, in the order added (OpenRaster wants "mimetype" first).
class Writer
{
public:
    // False for a name that is empty or longer than 65535 bytes, or data of 4 GiB or more.
    bool add(const std::string& name, std::span<const std::uint8_t> data)
    {
        using namespace detail;
        if (name.empty() || name.size() > 0xFFFF || data.size() >= kLimit32 || out_.size() >= kLimit32 || entries_.size() >= 0xFFFF)
            return false;
        const std::uint32_t crc = crc32(data);
        const std::uint32_t offset = static_cast<std::uint32_t>(out_.size());
        const std::uint32_t size = static_cast<std::uint32_t>(data.size());
        put32(out_, 0x04034B50u);
        put16(out_, 20);   // version needed
        put16(out_, 0);    // flags
        put16(out_, 0);    // stored
        put16(out_, 0);    // time
        put16(out_, 33);   // date: 1980-01-01 (a fixed one, so the same picture gives the same bytes)
        put32(out_, crc);
        put32(out_, size); // compressed size
        put32(out_, size); // uncompressed size
        put16(out_, static_cast<std::uint32_t>(name.size()));
        put16(out_, 0); // extra
        out_.insert(out_.end(), name.begin(), name.end());
        out_.insert(out_.end(), data.begin(), data.end());
        entries_.push_back(Entry{name, crc, size, offset});
        return true;
    }
    bool add(const std::string& name, const std::string& text)
    {
        return add(name, std::span<const std::uint8_t>(reinterpret_cast<const std::uint8_t*>(text.data()), text.size()));
    }

    // The finished file (central directory and end record added). The writer is spent afterwards.
    std::optional<std::vector<std::uint8_t>> finish()
    {
        using namespace detail;
        if (out_.size() >= kLimit32)
            return std::nullopt;
        const std::uint32_t cdOffset = static_cast<std::uint32_t>(out_.size());
        for (const Entry& e : entries_)
        {
            put32(out_, 0x02014B50u);
            put16(out_, 20); // made by
            put16(out_, 20); // needed
            put16(out_, 0);
            put16(out_, 0);
            put16(out_, 0);
            put16(out_, 33);
            put32(out_, e.crc);
            put32(out_, e.size);
            put32(out_, e.size);
            put16(out_, static_cast<std::uint32_t>(e.name.size()));
            put16(out_, 0); // extra
            put16(out_, 0); // comment
            put16(out_, 0); // disk
            put16(out_, 0); // internal attributes
            put32(out_, 0); // external attributes
            put32(out_, e.offset);
            out_.insert(out_.end(), e.name.begin(), e.name.end());
        }
        const std::uint32_t cdSize = static_cast<std::uint32_t>(out_.size()) - cdOffset;
        put32(out_, 0x06054B50u);
        put16(out_, 0);
        put16(out_, 0);
        put16(out_, static_cast<std::uint32_t>(entries_.size()));
        put16(out_, static_cast<std::uint32_t>(entries_.size()));
        put32(out_, cdSize);
        put32(out_, cdOffset);
        put16(out_, 0);
        if (out_.size() >= kLimit32)
            return std::nullopt;
        return std::move(out_);
    }

private:
    struct Entry
    {
        std::string name;
        std::uint32_t crc, size, offset;
    };
    std::vector<std::uint8_t> out_;
    std::vector<Entry> entries_;
};

// The entries of a zip held in memory (the bytes must outlive the Reader).
class Reader
{
public:
    // Parses the central directory. False, with the reason in `error`, for anything that is not a zip this
    // reader can use.
    bool open(std::span<const std::uint8_t> bytes, std::string& error)
    {
        using namespace detail;
        data_ = bytes;
        entries_.clear();
        if (bytes.size() < 22)
            return fail(error, "Not a zip file");
        // The end record is the last 22 bytes unless a comment follows (at most 65535 bytes).
        std::size_t eocd = std::string::npos;
        const std::size_t lowest = bytes.size() > 22 + 0xFFFF ? bytes.size() - 22 - 0xFFFF : 0;
        for (std::size_t at = bytes.size() - 22 + 1; at-- > lowest;)
            if (get32(bytes, at) == 0x06054B50u)
            {
                eocd = at;
                break;
            }
        if (eocd == std::string::npos)
            return fail(error, "Not a zip file");
        if (get16(bytes, eocd + 4) != 0 || get16(bytes, eocd + 6) != 0)
            return fail(error, "Split zip files are not supported");
        const std::size_t count = get16(bytes, eocd + 10);
        const std::size_t cdSize = get32(bytes, eocd + 12), cdOffset = get32(bytes, eocd + 16);
        if (count == 0xFFFF || cdSize == 0xFFFFFFFFu || cdOffset == 0xFFFFFFFFu)
            return fail(error, "Zip64 files are not supported");
        if (count > kMaxEntries || cdOffset > eocd || cdSize > eocd - cdOffset)
            return fail(error, "The zip file is damaged");
        std::size_t at = cdOffset;
        for (std::size_t i = 0; i < count; ++i)
        {
            if (cdOffset + cdSize - at < 46 || get32(bytes, at) != 0x02014B50u)
                return fail(error, "The zip file is damaged");
            Entry e;
            const std::uint32_t flags = get16(bytes, at + 8);
            e.method = get16(bytes, at + 10);
            e.crc = get32(bytes, at + 16);
            e.csize = get32(bytes, at + 20);
            e.usize = get32(bytes, at + 24);
            const std::size_t nameLen = get16(bytes, at + 28), extraLen = get16(bytes, at + 30), commentLen = get16(bytes, at + 32);
            e.offset = get32(bytes, at + 42);
            if (cdOffset + cdSize - at - 46 < nameLen + extraLen + commentLen)
                return fail(error, "The zip file is damaged");
            if ((flags & 1u) != 0)
                return fail(error, "Encrypted zip files are not supported");
            e.name.assign(reinterpret_cast<const char*>(bytes.data() + at + 46), nameLen);
            entries_.push_back(std::move(e));
            at += 46 + nameLen + extraLen + commentLen;
        }
        return true;
    }

    bool has(const std::string& name) const { return find(name) != nullptr; }

    // The contents of the entry `name`, or nothing with the reason in `error`. At most `limit` bytes.
    std::optional<std::vector<std::uint8_t>> read(const std::string& name, std::size_t limit, std::string& error) const
    {
        using namespace detail;
        const Entry* e = find(name);
        if (!e)
        {
            error = "The file has no " + name;
            return std::nullopt;
        }
        // The local header says where the data starts (its name and extra lengths can differ from the central ones).
        if (e->offset > data_.size() || data_.size() - e->offset < 30 || get32(data_, e->offset) != 0x04034B50u)
        {
            error = "The zip file is damaged";
            return std::nullopt;
        }
        const std::size_t start = e->offset + 30 + get16(data_, e->offset + 26) + get16(data_, e->offset + 28);
        if (start > data_.size() || data_.size() - start < e->csize)
        {
            error = "The zip file is damaged";
            return std::nullopt;
        }
        if (e->usize > limit)
        {
            error = "An entry of the file is too big";
            return std::nullopt;
        }
        const std::span<const std::uint8_t> raw = data_.subspan(start, e->csize);
        std::vector<std::uint8_t> out;
        if (e->method == 0)
        {
            if (e->csize != e->usize)
            {
                error = "The zip file is damaged";
                return std::nullopt;
            }
            out.assign(raw.begin(), raw.end());
        }
        else if (e->method == 8)
        {
            out.reserve(e->usize);
            if (!inflate(raw, out, e->usize) || out.size() != e->usize)
            {
                error = "The zip file is damaged";
                return std::nullopt;
            }
        }
        else
        {
            error = "The zip file uses a compression that is not supported";
            return std::nullopt;
        }
        if (crc32(out) != e->crc)
        {
            error = "The zip file is damaged";
            return std::nullopt;
        }
        return out;
    }

private:
    struct Entry
    {
        std::string name;
        std::uint32_t method = 0, crc = 0, csize = 0, usize = 0, offset = 0;
    };
    const Entry* find(const std::string& name) const
    {
        for (const Entry& e : entries_)
            if (e.name == name)
                return &e;
        return nullptr;
    }
    static bool fail(std::string& error, const char* why)
    {
        error = why;
        return false;
    }

    std::span<const std::uint8_t> data_;
    std::vector<Entry> entries_;
};

} // namespace zip
