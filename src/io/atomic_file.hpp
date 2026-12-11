#pragma once
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <ostream>
#include <string>
#include <system_error>
#include <vector>

// Writing a file so that a failed or interrupted save never leaves a half-written
// file where the old one was: the bytes go to "<path>.tmp", which is renamed over
// `path` only when everything was written. Depends on nothing of ours.
namespace fileio
{
// `writeTo(std::ostream&)` makes the bytes. False if the file could not be written
// (the old file, if any, is untouched, and no .tmp file is left behind).
template <class WriteTo>
bool writeAtomically(const std::string& path, WriteTo writeTo)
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

inline bool writeBytesAtomically(const std::string& path, const std::vector<std::uint8_t>& bytes)
{
    return writeAtomically(path, [&](std::ostream& out)
                           { out.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size())); });
}
} // namespace fileio
