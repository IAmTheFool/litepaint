#pragma once
#include <cstddef>
#include <string>
#include <vector>

// The command line: which pictures to open, and the two options that print something and exit.
//
//   litepaint [options] [file...]
//
// This is what makes "Open with" work: Explorer runs `litepaint.exe "C:\a\pic.png"` (the file
// associations of packaging/windows/litepaint.iss) and a Linux desktop runs `litepaint %f`
// (packaging/linux/litepaint.desktop). The parsing is plain text work, so it is tested without a
// window; the three functions at the end need the operating system and are in command_line.cpp.
//
// Paths are UTF-8 `std::string`s, like the ones liteui's pickers and file drops give. On Windows
// the program's own `argv` is in the ANSI code page, so `arguments` reads the wide command line
// and converts it instead.
namespace cmdline
{
struct Options
{
    std::vector<std::string> files; // in the order given; an empty argument is left out
    bool help = false;
    bool version = false;
    std::string error; // the first problem ("Unknown option: --x"); empty when the line is fine
};

// `args` are the arguments after the program's name. An argument is an option when it starts
// with '-' (a lone "-" is a file name); `--` ends the options, so a file whose name starts with
// '-' can still be given. An option that is not known is an error, and the first one is the one
// reported. Nothing here throws.
inline Options parse(const std::vector<std::string>& args)
{
    Options out;
    bool optionsEnded = false;
    for (const std::string& a : args)
    {
        if (a.empty())
            continue;
        if (optionsEnded || a[0] != '-' || a == "-")
            out.files.push_back(a);
        else if (a == "--")
            optionsEnded = true;
        else if (a == "-h" || a == "--help")
            out.help = true;
        else if (a == "-v" || a == "--version")
            out.version = true;
        else if (out.error.empty())
            out.error = "Unknown option: " + a;
    }
    return out;
}

// What `--help` prints. `version` is the program's own ("1.0.0").
inline std::string usage(const std::string& version)
{
    return "LitePaint " + version +
           "\n\n"
           "Usage: litepaint [options] [file...]\n\n"
           "Opens a picture: PNG, JPEG, BMP, GIF, TIFF, OpenRaster (.ora) or an old .litepaint file.\n"
           "LitePaint shows one picture per window: with several files, the first one that opens\n"
           "is shown.\n\n"
           "Options:\n"
           "  -h, --help       show this help and exit\n"
           "  -v, --version    show the version and exit\n"
           "  --               everything after it is a file name, even one that starts with '-'\n";
}

// What `--version` prints.
inline std::string versionLine(const std::string& version) { return "LitePaint " + version + "\n"; }

namespace detail
{
inline bool isSeparator(char c) { return c == '/' || c == '\\'; }

// "/a", "\a", "\\server\share" and "C:\a" or "C:/a"; also "C:a", which is on a drive's own current
// folder and which only the system can resolve, so it is left as it is.
inline bool isRooted(const std::string& p)
{
    if (p.empty())
        return false;
    if (isSeparator(p[0]))
        return true;
    const bool letter = (p[0] >= 'A' && p[0] <= 'Z') || (p[0] >= 'a' && p[0] <= 'z');
    return p.size() >= 2 && letter && p[1] == ':';
}
} // namespace detail

// A relative path made absolute against `cwd`, as text only (no file is looked at, and `..` is left
// for the system to resolve: a link in the folder would make a textual `..` point somewhere else).
// A path that is already absolute is returned as it is; so is any path when `cwd` is empty. The
// separator of `cwd` is the one used: "C:\work" + "pic.png" is "C:\work\pic.png", "/home/a" +
// "pic.png" is "/home/a/pic.png". Why: the recent files list and the folder the dialogs start in
// keep the path, and a relative one would mean something else the next time the program starts.
inline std::string makeAbsolute(std::string path, const std::string& cwd)
{
    if (cwd.empty() || detail::isRooted(path))
        return path;
    const char sep = (cwd.find('\\') != std::string::npos && cwd.find('/') == std::string::npos) ? '\\' : '/';
    // "./pic.png" and ".\pic.png" (any number of them) are the file itself.
    while (path.size() >= 2 && path[0] == '.' && detail::isSeparator(path[1]))
    {
        std::size_t skip = 2;
        while (skip < path.size() && detail::isSeparator(path[skip]))
            ++skip;
        path.erase(0, skip);
    }
    if (path.empty() || path == ".")
        return cwd;
    std::string base = cwd;
    // A root ("/", "C:\") keeps its separator; any other folder gets one added.
    if (!detail::isSeparator(base.back()))
        base += sep;
    return base + path;
}

// ---- needs the operating system (command_line.cpp) ----

// The arguments after the program's name, as UTF-8. POSIX: argv as it is. Windows: the command line
// read as UTF-16 and converted (`argc` and `argv` are ignored there).
std::vector<std::string> arguments(int argc, char** argv);

// The folder the program was started in, as UTF-8; empty when it cannot be told.
std::string currentDirectory();

// Windows: a program of the GUI subsystem has no console, so --help would print into nothing; this
// attaches to the console of the program that started us (a command prompt), when there is one.
// Elsewhere it does nothing. Call it before printing.
void attachConsole();
} // namespace cmdline
