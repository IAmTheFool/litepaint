#include "io/process_id.hpp"

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

namespace procid
{
std::uint32_t current() { return static_cast<std::uint32_t>(GetCurrentProcessId()); }

bool alive(std::uint32_t pid)
{
    if (pid == 0)
        return false;
    HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, static_cast<DWORD>(pid));
    if (h == nullptr)
        return GetLastError() == ERROR_ACCESS_DENIED; // it exists, it is only not ours to open
    DWORD code = 0;
    const bool got = GetExitCodeProcess(h, &code) != 0;
    CloseHandle(h);
    return got && code == STILL_ACTIVE;
}
} // namespace procid

#else
#include <cerrno>
#include <climits>
#include <csignal>
#include <sys/types.h>
#include <unistd.h>

namespace procid
{
std::uint32_t current() { return static_cast<std::uint32_t>(getpid()); }

bool alive(std::uint32_t pid)
{
    if (pid == 0 || pid > static_cast<std::uint32_t>(INT_MAX)) // 0 would be "my whole process group"
        return false;
    if (kill(static_cast<pid_t>(pid), 0) == 0) // signal 0 sends nothing: it only asks whether it could
        return true;
    return errno == EPERM; // there, but not ours to signal
}
} // namespace procid
#endif
