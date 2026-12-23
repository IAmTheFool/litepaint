#include "io/command_line.hpp"

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shellapi.h> // CommandLineToArgvW

#include <cstdio>

namespace cmdline
{
namespace
{
// A NUL-terminated UTF-16 string as UTF-8; empty for an empty or unconvertible one.
std::string toUtf8(const wchar_t* wide)
{
    const int bytes = WideCharToMultiByte(CP_UTF8, 0, wide, -1, nullptr, 0, nullptr, nullptr);
    if (bytes <= 1) // 1 is the terminator alone
        return {};
    std::string out(static_cast<std::size_t>(bytes), '\0');
    WideCharToMultiByte(CP_UTF8, 0, wide, -1, out.data(), bytes, nullptr, nullptr);
    out.resize(static_cast<std::size_t>(bytes) - 1); // without the terminator
    return out;
}
} // namespace

std::vector<std::string> arguments(int /*argc*/, char** /*argv*/)
{
    // argv is in the ANSI code page: a file called "Fotó.png" would arrive damaged. The wide command
    // line has it whole.
    std::vector<std::string> out;
    int count = 0;
    LPWSTR* wide = CommandLineToArgvW(GetCommandLineW(), &count);
    if (wide == nullptr)
        return out;

    for (int i = 1; i < count; ++i) // 0 is the program
        out.push_back(toUtf8(wide[i]));

    LocalFree(static_cast<HLOCAL>(wide));
    return out;
}

std::string currentDirectory()
{
    const DWORD needed = GetCurrentDirectoryW(0, nullptr); // with the terminator
    if (needed == 0)
        return {};
    std::wstring wide(static_cast<std::size_t>(needed), L'\0');
    const DWORD got = GetCurrentDirectoryW(needed, wide.data()); // without it
    if (got == 0 || got >= needed)
        return {};
    wide.resize(got);
    return toUtf8(wide.c_str());
}

void attachConsole()
{
    if (AttachConsole(ATTACH_PARENT_PROCESS) == 0)
        return; // started from Explorer or a shortcut: there is no console to print on
    FILE* stream = nullptr;
    freopen_s(&stream, "CONOUT$", "w", stdout);
    freopen_s(&stream, "CONOUT$", "w", stderr);
}
} // namespace cmdline

#else
#include <filesystem>
#include <system_error>

namespace cmdline
{
std::vector<std::string> arguments(int argc, char** argv)
{
    std::vector<std::string> out;
    for (int i = 1; i < argc; ++i) // 0 is the program
        if (argv[i] != nullptr)
            out.emplace_back(argv[i]);
    return out;
}

std::string currentDirectory()
{
    std::error_code ec;
    const std::filesystem::path dir = std::filesystem::current_path(ec);
    return ec ? std::string() : dir.string(); // bytes as the system has them, UTF-8 in practice
}

void attachConsole() {}
} // namespace cmdline
#endif
