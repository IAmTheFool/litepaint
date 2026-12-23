// Packaging: the files that make "Open with" work (packaging/linux/litepaint.desktop and
// packaging/windows/litepaint.iss) against what the program really opens (io/file_types.hpp). A new
// format that is added to Open but not to these files would open from inside the program and never from
// the file manager; this fails first. Read from the source tree, like the layering cases.

namespace
{
std::filesystem::path repoRoot() { return std::filesystem::path(__FILE__).parent_path().parent_path().parent_path(); }

std::string readText(const std::filesystem::path& p)
{
    std::ifstream f(p, std::ios::binary);
    std::stringstream text;
    text << f.rdbuf();
    std::string s = text.str();
    s.erase(std::remove(s.begin(), s.end(), '\r'), s.end()); // a Windows checkout has CRLF
    return s;
}

// ".png", ".jpg", ... : every extension the Open dialog lists, without the first "All pictures" row's
// repeats.
std::set<std::string> openableExtensions()
{
    std::set<std::string> out;
    for (const FileType& t : openFileTypes())
    {
        std::istringstream in(t.pattern);
        for (std::string glob; std::getline(in, glob, ';');)
            out.insert(glob.substr(1)); // "*.png" -> ".png"
    }
    return out;
}

// The MIME type a desktop knows each extension by (freedesktop shared-mime-info). `.litepaint` has none:
// an old strokes file is not a type any desktop knows, so it is only reachable through Open.
std::string mimeFor(const std::string& ext)
{
    static const std::map<std::string, std::string> table{
        {".png", "image/png"},   {".jpg", "image/jpeg"}, {".jpeg", "image/jpeg"}, {".bmp", "image/bmp"},
        {".dib", "image/bmp"},   {".gif", "image/gif"},  {".tif", "image/tiff"},  {".tiff", "image/tiff"},
        {".ora", "image/openraster"}};
    const auto it = table.find(ext);
    return it == table.end() ? std::string() : it->second;
}

std::set<std::string> splitSemicolons(const std::string& s)
{
    std::set<std::string> out;
    std::istringstream in(s);
    for (std::string part; std::getline(in, part, ';');)
        if (!part.empty())
            out.insert(part);
    return out;
}

std::string desktopValue(const std::string& text, const std::string& key)
{
    std::istringstream in(text);
    for (std::string line; std::getline(in, line);)
        if (line.starts_with(key + "="))
            return line.substr(key.size() + 1);
    return {};
}
} // namespace

TEST_CASE("Packaging: the .desktop file opens a file named on the command line and claims every picture type", "[packaging]")
{
    const std::filesystem::path file = repoRoot() / "packaging" / "linux" / "litepaint.desktop";
    if (!std::filesystem::exists(file))
        SKIP("packaging/ not found next to tests/");
    const std::string text = readText(file);

    const std::string exec = desktopValue(text, "Exec");
    REQUIRE(exec.starts_with("litepaint "));
    REQUIRE(exec.find("%f") != std::string::npos); // one file a window: LitePaint shows one picture

    std::set<std::string> wanted;
    for (const std::string& ext : openableExtensions())
        if (const std::string mime = mimeFor(ext); !mime.empty())
            wanted.insert(mime);
    REQUIRE(wanted.size() >= 6); // png, jpeg, bmp, gif, tiff, openraster

    const std::set<std::string> claimed = splitSemicolons(desktopValue(text, "MimeType"));
    for (const std::string& mime : wanted)
    {
        INFO("missing from MimeType: " << mime);
        REQUIRE(claimed.contains(mime));
    }
    for (const std::string& mime : claimed)
    {
        INFO("claims a type the program does not open: " << mime);
        REQUIRE(wanted.contains(mime));
    }

    REQUIRE(desktopValue(text, "Icon") == "litepaint");
    REQUIRE(desktopValue(text, "StartupWMClass") == "litepaint"); // = the app id the program sends (app.hpp)
}

TEST_CASE("Packaging: the installer adds an Open with entry for every picture type, and a command that passes the file", "[packaging]")
{
    const std::filesystem::path file = repoRoot() / "packaging" / "windows" / "litepaint.iss";
    if (!std::filesystem::exists(file))
        SKIP("packaging/ not found next to tests/");
    const std::string text = readText(file);

    for (const std::string& ext : openableExtensions())
    {
        INFO("no OpenWithProgids entry for " << ext);
        REQUIRE(text.find("Software\\Classes\\" + ext + "\\OpenWithProgids") != std::string::npos);
        INFO("no SupportedTypes entry for " << ext);
        REQUIRE(text.find("ValueName: \"" + ext + "\"") != std::string::npos);
    }
    // The command: "<exe>" "%1", in Inno's doubled-quote form.
    REQUIRE(text.find("\"\"\"{app}\\{#MyAppExe}\"\" \"\"%1\"\"\"") != std::string::npos);
    REQUIRE(text.find("ChangesAssociations=yes") != std::string::npos);
    // Opt-in: nothing is registered unless the task was chosen, and the task is not unchecked-by-default
    // hijacking (it only adds to "Open with").
    for (std::istringstream in(text); !in.eof();)
    {
        std::string line;
        std::getline(in, line);
        if (line.starts_with("Root: HKA;"))
        {
            INFO("registry line without the task: " << line);
            REQUIRE(line.find("Tasks: openwith") != std::string::npos);
        }
    }
    // The documents it installs exist.
    for (const char* doc : {"LICENSE", "CHANGELOG.md", "docs/user-guide.md"})
    {
        INFO(doc << " is installed but missing from the repository");
        REQUIRE(std::filesystem::exists(repoRoot() / doc));
    }
}
