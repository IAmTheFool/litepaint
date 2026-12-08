// Layering: the include rules of docs/architecture.md, checked on the source tree.
//
//   core     -> core
//   workers  -> core, workers
//   io       -> core, io
//   state    -> core, io, workers, state
//   ui       -> core, io, workers, state, ui       (and liteui.hpp)
//   app      -> core, io, workers, state, ui, app  (and liteui.hpp)
//
// So core/, workers/, io/ and state/ never see liteui and never see the layers
// above them, which is what lets the unit tests build without a window. workers/
// and io/ do not see each other: a worker runs whatever job it is handed, and
// state/ is where a job (write this file) is put together from the two.
//
// The same scan also holds the size rule of docs/architecture.md: no source file
// is longer than kMaxSourceLines.

namespace
{
const std::map<std::string, std::set<std::string>>& layerMayInclude()
{
    static const std::map<std::string, std::set<std::string>> rules{
        {"core", {"core"}},
        {"workers", {"core", "workers"}},
        {"io", {"core", "io"}},
        {"state", {"core", "io", "workers", "state"}},
        {"ui", {"core", "io", "workers", "state", "ui"}},
        {"app", {"core", "io", "workers", "state", "ui", "app"}},
    };
    return rules;
}

bool layerMayUseLiteui(const std::string& layer) { return layer == "ui" || layer == "app"; }

// src/ next to tests/, found from this file's own path.
std::filesystem::path sourceRoot()
{
    return std::filesystem::path(__FILE__).parent_path().parent_path().parent_path() / "src";
}

// What `layer`'s file `text` includes that its layer may not. One message each.
std::vector<std::string> layeringViolations(const std::string& layer, const std::string& file, const std::string& text)
{
    std::vector<std::string> bad;
    std::istringstream in(text);
    for (std::string line; std::getline(in, line);)
    {
        const auto q = line.find("#include \"");
        if (q == std::string::npos)
            continue;
        const std::string path = line.substr(q + 10, line.find('"', q + 10) - (q + 10));
        const auto slash = path.find('/');
        if (slash == std::string::npos)
        {
            if (path == "liteui.hpp" && !layerMayUseLiteui(layer))
                bad.push_back(file + " includes liteui.hpp");
            continue;
        }
        const std::string target = path.substr(0, slash);
        if (!layerMayInclude().at(layer).contains(target))
            bad.push_back(file + " (" + layer + ") includes " + path + " (" + target + ")");
    }
    return bad;
}
} // namespace

TEST_CASE("Layering: the checker flags what a layer may not include", "[layering]")
{
    REQUIRE(layeringViolations("core", "a.hpp", "#include \"core/x.hpp\"\n#include <vector>\n").empty());
    REQUIRE(layeringViolations("core", "a.hpp", "#include \"io/x.hpp\"\n").size() == 1);
    REQUIRE(layeringViolations("core", "a.hpp", "#include \"liteui.hpp\"\n").size() == 1);
    REQUIRE(layeringViolations("io", "a.hpp", "#include \"state/x.hpp\"\n").size() == 1);
    REQUIRE(layeringViolations("workers", "a.hpp", "#include \"core/x.hpp\"\n#include <thread>\n").empty());
    REQUIRE(layeringViolations("workers", "a.hpp", "#include \"io/x.hpp\"\n").size() == 1);
    REQUIRE(layeringViolations("workers", "a.hpp", "#include \"state/x.hpp\"\n").size() == 1);
    REQUIRE(layeringViolations("workers", "a.hpp", "#include \"liteui.hpp\"\n").size() == 1);
    REQUIRE(layeringViolations("io", "a.hpp", "#include \"workers/x.hpp\"\n").size() == 1);
    REQUIRE(layeringViolations("core", "a.hpp", "#include \"workers/x.hpp\"\n").size() == 1);
    REQUIRE(layeringViolations("state", "a.hpp", "#include \"workers/x.hpp\"\n").empty());
    REQUIRE(layeringViolations("state", "a.hpp", "#include \"ui/x.hpp\"\n").size() == 1);
    REQUIRE(layeringViolations("state", "a.hpp", "#include \"app/x.hpp\"\n").size() == 1);
    REQUIRE(layeringViolations("state", "a.hpp", "#include \"liteui.hpp\"\n").size() == 1);
    REQUIRE(layeringViolations("ui", "a.hpp", "#include \"liteui.hpp\"\n#include \"state/s.hpp\"\n").empty());
    REQUIRE(layeringViolations("ui", "a.hpp", "#include \"app/app.hpp\"\n").size() == 1);
    REQUIRE(layeringViolations("app", "a.hpp", "#include \"ui/r.hpp\"\n#include \"state/s.hpp\"\n").empty());
}

TEST_CASE("Layering: every source file includes only what its layer may", "[layering]")
{
    const std::filesystem::path root = sourceRoot();
    if (!std::filesystem::is_directory(root))
        SKIP("src/ not found next to tests/ (tests built away from the source tree)");

    std::vector<std::string> bad;
    std::map<std::string, int> filesPerLayer;
    for (const auto& rule : layerMayInclude())
    {
        const std::string& layer = rule.first;
        const std::filesystem::path dir = root / layer;
        REQUIRE(std::filesystem::is_directory(dir)); // a layer that vanished would pass vacuously
        for (const auto& entry : std::filesystem::recursive_directory_iterator(dir))
        {
            const std::string ext = entry.path().extension().string();
            if (!entry.is_regular_file() || (ext != ".hpp" && ext != ".cpp"))
                continue;
            std::ifstream f(entry.path(), std::ios::binary);
            std::stringstream text;
            text << f.rdbuf();
            ++filesPerLayer[layer];
            for (std::string& v : layeringViolations(layer, std::filesystem::relative(entry.path(), root).generic_string(), text.str()))
                bad.push_back(std::move(v));
        }
    }
    REQUIRE(filesPerLayer["core"] > 10);
    REQUIRE(filesPerLayer["workers"] >= 1);
    REQUIRE(filesPerLayer["state"] >= 5);
    REQUIRE(filesPerLayer["ui"] > 10);

    std::string all;
    for (const std::string& v : bad)
        all += "\n  " + v;
    INFO("layer violations:" << all);
    REQUIRE(bad.empty());
}

TEST_CASE("Source size: no file under src/ is longer than 300 lines", "[layering][size]")
{
    // std::count over istreambuf_iterator returns std::streamoff (64-bit on
    // every platform); long is only 32-bit on Windows, so keep the count's type.
    constexpr std::streamoff kMaxSourceLines = 300;
    const std::filesystem::path root = sourceRoot();
    if (!std::filesystem::is_directory(root))
        SKIP("src/ not found next to tests/ (tests built away from the source tree)");

    std::vector<std::string> tooLong;
    size_t files = 0;
    for (const auto& entry : std::filesystem::recursive_directory_iterator(root))
    {
        const std::string ext = entry.path().extension().string();
        if (!entry.is_regular_file() || (ext != ".hpp" && ext != ".cpp"))
            continue;
        std::ifstream f(entry.path(), std::ios::binary);
        const std::streamoff lines = std::count(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>(), '\n');
        ++files;
        if (lines > kMaxSourceLines)
            tooLong.push_back(std::filesystem::relative(entry.path(), root).generic_string() + " has " +
                              std::to_string(lines) + " lines");
    }
    REQUIRE(files > 50); // it did look at the sources

    std::string all;
    for (const std::string& v : tooLong)
        all += "\n  " + v;
    INFO("split these by responsibility (see architecture.md):" << all);
    REQUIRE(tooLong.empty());
}
