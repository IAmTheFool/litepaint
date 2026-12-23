#include <cstdio>
#include <exception>
#include <string>
#include <vector>
#include "app/app.hpp"
#include "core/info/app_info.hpp"
#include "io/command_line.hpp"

int main(int argc, char** argv)
{
    // The command line first, before any window: --help, --version and a mistake in the options end
    // here with a message and an exit code. Windows: argv is in the ANSI code page, so the arguments
    // are read as UTF-16 (io/command_line.cpp), and a program of the GUI subsystem has to attach to
    // the console it was started from before it can print on it.
    const cmdline::Options options = cmdline::parse(cmdline::arguments(argc, argv));
    if (!options.error.empty())
    {
        cmdline::attachConsole();
        std::fprintf(stderr, "litepaint: %s\nTry 'litepaint --help'.\n", options.error.c_str());
        return 2;
    }
    if (options.help || options.version)
    {
        cmdline::attachConsole();
        const std::string text = options.help ? cmdline::usage(appinfo::kVersion) : cmdline::versionLine(appinfo::kVersion);
        std::fputs(text.c_str(), stdout);
        return 0;
    }

    // Relative names are made absolute now: the recent-files list keeps the path, and "pic.png" would
    // mean another file the next time the program starts somewhere else.
    std::vector<std::string> files;
    const std::string cwd = cmdline::currentDirectory();
    for (const std::string& file : options.files)
        files.push_back(cmdline::makeAbsolute(file, cwd));

    // A failure to start (no display, no GPU context) ends with a message and
    // an exit code, not with std::terminate and a core dump.
    try
    {
        App app(std::move(files));
        return app.run();
    }
    catch (const std::exception& e)
    {
        std::fprintf(stderr, "litepaint: %s\n", e.what());
    }
    catch (...)
    {
        std::fprintf(stderr, "litepaint: unknown error\n");
    }
    return 1;
}
