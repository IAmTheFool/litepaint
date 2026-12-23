// The command line (io/command_line.hpp): what "Open with" and `litepaint pic.png` hand to the program,
// the two options that print and exit, and how a relative name becomes an absolute one. Plain text
// work, so every case runs without a window. The version header (core/info/app_info.hpp) is checked
// here too: it must be the version CMakeLists.txt sets.

TEST_CASE("Command line: no arguments means no files and no options", "[cmdline]")
{
    const cmdline::Options o = cmdline::parse({});
    REQUIRE(o.files.empty());
    REQUIRE_FALSE(o.help);
    REQUIRE_FALSE(o.version);
    REQUIRE(o.error.empty());
}

TEST_CASE("Command line: file names are kept in order, empty ones are dropped", "[cmdline]")
{
    const cmdline::Options o = cmdline::parse({"a.png", "", "C:\\pics\\b c.jpg", "-"});
    REQUIRE(o.files == std::vector<std::string>{"a.png", "C:\\pics\\b c.jpg", "-"});
    REQUIRE(o.error.empty());
}

TEST_CASE("Command line: help and version, short and long, with files alongside", "[cmdline]")
{
    for (const char* flag : {"-h", "--help"})
        REQUIRE(cmdline::parse({flag}).help);
    for (const char* flag : {"-v", "--version"})
        REQUIRE(cmdline::parse({flag}).version);
    const cmdline::Options o = cmdline::parse({"x.png", "--version"});
    REQUIRE(o.version);
    REQUIRE(o.files == std::vector<std::string>{"x.png"});
}

TEST_CASE("Command line: an unknown option is an error, the first one is reported", "[cmdline]")
{
    REQUIRE(cmdline::parse({"--nope"}).error == "Unknown option: --nope");
    REQUIRE(cmdline::parse({"-x", "--y"}).error == "Unknown option: -x");
    REQUIRE(cmdline::parse({"-hv"}).error == "Unknown option: -hv"); // no bundling
    REQUIRE(cmdline::parse({"--HELP"}).error == "Unknown option: --HELP");
    REQUIRE(cmdline::parse({"a.png", "--nope"}).error == "Unknown option: --nope");
}

TEST_CASE("Command line: -- ends the options, so a file may start with a dash", "[cmdline]")
{
    const cmdline::Options o = cmdline::parse({"--", "-odd.png", "--help", "b.png"});
    REQUIRE(o.error.empty());
    REQUIRE_FALSE(o.help);
    REQUIRE(o.files == std::vector<std::string>{"-odd.png", "--help", "b.png"});
    // Options before it still count.
    REQUIRE(cmdline::parse({"-v", "--", "-v"}).version);
    REQUIRE(cmdline::parse({"-v", "--", "-v"}).files == std::vector<std::string>{"-v"});
}

TEST_CASE("Command line: the help text names the program, the version and every option", "[cmdline]")
{
    const std::string text = cmdline::usage("9.8.7");
    REQUIRE(text.starts_with("LitePaint 9.8.7\n"));
    for (const char* needle : {"Usage: litepaint", "--help", "--version", "-h", "-v", "--  ", ".ora", "first one that opens"})
        REQUIRE(text.find(needle) != std::string::npos);
    REQUIRE(cmdline::versionLine("9.8.7") == "LitePaint 9.8.7\n");
}

TEST_CASE("Command line: makeAbsolute joins a relative name onto the folder, text only", "[cmdline]")
{
    REQUIRE(cmdline::makeAbsolute("pic.png", "/home/a") == "/home/a/pic.png");
    REQUIRE(cmdline::makeAbsolute("sub/pic.png", "/home/a/") == "/home/a/sub/pic.png"); // no doubled separator
    REQUIRE(cmdline::makeAbsolute("pic.png", "/") == "/pic.png");                       // a root keeps its own
    REQUIRE(cmdline::makeAbsolute("./pic.png", "/home/a") == "/home/a/pic.png");
    REQUIRE(cmdline::makeAbsolute("././//pic.png", "/home/a") == "/home/a/pic.png");
    REQUIRE(cmdline::makeAbsolute("../pic.png", "/home/a") == "/home/a/../pic.png"); // left to the system
    REQUIRE(cmdline::makeAbsolute(".", "/home/a") == "/home/a");
    REQUIRE(cmdline::makeAbsolute("", "/home/a") == "/home/a");
    REQUIRE(cmdline::makeAbsolute(".hidden.png", "/home/a") == "/home/a/.hidden.png"); // a dot name is not "./"
}

TEST_CASE("Command line: makeAbsolute uses the separator of the folder it joins to", "[cmdline]")
{
    REQUIRE(cmdline::makeAbsolute("pic.png", "C:\\work") == "C:\\work\\pic.png");
    REQUIRE(cmdline::makeAbsolute("pic.png", "C:\\") == "C:\\pic.png");
    REQUIRE(cmdline::makeAbsolute(".\\sub\\pic.png", "C:\\work") == "C:\\work\\sub\\pic.png");
    REQUIRE(cmdline::makeAbsolute("pic.png", "\\\\server\\share") == "\\\\server\\share\\pic.png");
    REQUIRE(cmdline::makeAbsolute("Fot\xC3\xB3.png", "C:\\Users\\Jos\xC3\xA9") == "C:\\Users\\Jos\xC3\xA9\\Fot\xC3\xB3.png"); // UTF-8 passes through
}

TEST_CASE("Command line: makeAbsolute leaves an absolute path, or any path with no folder, alone", "[cmdline]")
{
    for (const char* p : {"/a/b.png", "\\a\\b.png", "C:\\a\\b.png", "c:/a/b.png", "\\\\server\\share\\b.png", "D:b.png"})
        REQUIRE(cmdline::makeAbsolute(p, "/home/a") == p);
    REQUIRE(cmdline::makeAbsolute("pic.png", "") == "pic.png");
}

TEST_CASE("Command line: the OS part gives a folder, and arguments after the program name", "[cmdline]")
{
    REQUIRE_FALSE(cmdline::currentDirectory().empty());
#if !defined(_WIN32)
    char prog[] = "litepaint";
    char one[] = "a.png";
    char two[] = "--help";
    char* argv[] = {prog, one, two, nullptr};
    REQUIRE(cmdline::arguments(3, argv) == std::vector<std::string>{"a.png", "--help"});
    REQUIRE(cmdline::arguments(1, argv).empty());
    REQUIRE(cmdline::arguments(0, argv).empty());
#endif
}

TEST_CASE("App info: the version is the one CMakeLists.txt sets", "[cmdline][appinfo]")
{
    const std::string version = appinfo::kVersion;
    REQUIRE_FALSE(version.empty());
    REQUIRE(version != "0.0.0"); // the fallback for a build outside CMake: the definition did not arrive
    REQUIRE(std::count(version.begin(), version.end(), '.') == 2);

    const std::filesystem::path cmake = std::filesystem::path(__FILE__).parent_path().parent_path().parent_path() / "CMakeLists.txt";
    if (!std::filesystem::exists(cmake))
        SKIP("CMakeLists.txt not found next to tests/");
    std::ifstream in(cmake, std::ios::binary);
    std::stringstream text;
    text << in.rdbuf();
    REQUIRE(text.str().find("project(litepaint VERSION " + version + " ") != std::string::npos);

    REQUIRE_FALSE(appinfo::compilerText().empty());
    REQUIRE((std::string(appinfo::platformText()) == "Windows" || std::string(appinfo::platformText()) == "Linux"));
}
