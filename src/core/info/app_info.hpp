#pragma once
#include <string>

// What the program says about itself: the About dialog, `--version` and the usage text read it here, so
// the two never disagree. The version is not written down in this file: CMakeLists.txt's
// `project(litepaint VERSION x.y.z)` is the one place it is set, and it reaches every file through the
// `LITEPAINT_VERSION` definition of the `litepaint_core` target. A release tag has to match it
// (.github/release/release_notes.py, run by the release workflow, refuses a tag that does not).
#ifndef LITEPAINT_VERSION
#define LITEPAINT_VERSION "0.0.0" // a build outside CMake (an IDE, a single-file compile)
#endif

namespace appinfo
{
inline constexpr const char* kName = "LitePaint";
inline constexpr const char* kVersion = LITEPAINT_VERSION;
inline constexpr const char* kUrl = "https://github.com/IAmTheFool/litepaint";
inline constexpr const char* kLicense = "MIT License";
inline constexpr const char* kCopyright = "Copyright (c) 2026 IAmTheFool";

// Who built this binary, for a bug report: "GCC 14.2.0", "MSVC 19.44", "Clang 20.1.0".
inline std::string compilerText()
{
#if defined(__clang__)
    return "Clang " + std::to_string(__clang_major__) + "." + std::to_string(__clang_minor__) + "." +
           std::to_string(__clang_patchlevel__);
#elif defined(__GNUC__)
    return "GCC " + std::to_string(__GNUC__) + "." + std::to_string(__GNUC_MINOR__) + "." +
           std::to_string(__GNUC_PATCHLEVEL__);
#elif defined(_MSC_VER)
    return "MSVC " + std::to_string(_MSC_VER / 100) + "." + std::to_string(_MSC_VER % 100);
#else
    return "an unknown compiler";
#endif
}

// "Windows" or "Linux": the platform this binary was built for.
inline const char* platformText()
{
#if defined(_WIN32)
    return "Windows";
#else
    return "Linux";
#endif
}
} // namespace appinfo
