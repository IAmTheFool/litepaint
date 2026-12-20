#pragma once
#include <string>

// "C:\a\b\pic.litepaint" or "/a/b/pic.litepaint" -> "pic.litepaint"
inline std::string baseName(const std::string& path)
{
    const size_t slash = path.find_last_of("/\\");
    return slash == std::string::npos ? path : path.substr(slash + 1);
}

// The folder of a path, without its last separator: "C:\a\b\pic.png" -> "C:\a\b", "/a/pic.png" -> "/a".
// A root keeps its separator ("/pic.png" -> "/", "C:\pic.png" -> "C:\" with the backslash), and a bare
// name has no folder: "pic.png" -> "".
inline std::string folderOf(const std::string& path)
{
    const size_t slash = path.find_last_of("/\\");
    if (slash == std::string::npos)
        return {};
    if (slash == 0 || (slash == 2 && path[1] == ':'))
        return path.substr(0, slash + 1);
    return path.substr(0, slash);
}
