#pragma once
#include <string>

// "C:\a\b\pic.litepaint" or "/a/b/pic.litepaint" -> "pic.litepaint"
inline std::string baseName(const std::string& path)
{
    const size_t slash = path.find_last_of("/\\");
    return slash == std::string::npos ? path : path.substr(slash + 1);
}
