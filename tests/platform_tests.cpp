#include <doctest/doctest.h>

#include <tmui/Platform.hpp>

#include <chrono>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace fs = std::filesystem;
using Paths = std::vector<std::string>;

namespace {

/** A folder of its own under the system's temp folder, removed afterwards */
struct TempFolder {
    TempFolder()
    {
        const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
        path = fs::temp_directory_path() / ("tmui-tests-" + std::to_string(stamp));
        fs::create_directories(path);
    }
    ~TempFolder()
    {
        std::error_code error;
        if (path.filename().string().rfind("tmui-tests-", 0) == 0)
            fs::remove_all(path, error);
    }
    fs::path path;
};

std::string read(const fs::path& path)
{
    std::ifstream in(path, std::ios::binary);
    std::ostringstream text;
    text << in.rdbuf();
    return text.str();
}

} // namespace

TEST_CASE("droppedPaths keeps local files only (DroppedPathsTest)")
{
    const Paths uris = {"file:/home/me/Videos/ep%201.mkv", "file:///home/me/Videos/Season%202/", "https://example.com/clip.mp4",
        "not a uri at all"};
    CHECK(tmui::droppedPaths(uris, tmui::PathStyle::Posix) == Paths{"/home/me/Videos/ep 1.mkv", "/home/me/Videos/Season 2"});
}

TEST_CASE("droppedPaths: hosts, broken escapes, queries and the root")
{
    using tmui::PathStyle;
    CHECK(tmui::droppedPaths({"FILE://localhost/tmp/a"}, PathStyle::Posix) == Paths{"/tmp/a"});
    CHECK(tmui::droppedPaths({"file:///"}, PathStyle::Posix) == Paths{"/"});
    CHECK(tmui::droppedPaths({"file:///caf%C3%A9.txt"}, PathStyle::Posix) == Paths{"/caf\xC3\xA9.txt"});
    CHECK(tmui::droppedPaths({"file:///a%0Ab"}, PathStyle::Posix) == Paths{"/a\nb"}); // a newline is a legal name
    // Left out: another computer, broken or NUL escapes, a query or fragment, relative, no scheme
    CHECK(tmui::droppedPaths({"file://server/share/a", "file:///a%2", "file:///a%zz", "file:///a%00b", "file:///a?b",
                                 "file:///a#b", "file:a", "/home/me/a", "", "file:"},
              PathStyle::Posix)
              .empty());
}

TEST_CASE("droppedPaths on Windows: drives, shares, backslashes")
{
    using tmui::PathStyle;
    CHECK(tmui::droppedPaths({"file:///C:/Users/Dana/ep%201.mkv", "file:///d:/", "file:///C|/Old/", "file://server/share/Videos/"},
              PathStyle::Windows) == Paths{"C:\\Users\\Dana\\ep 1.mkv", "d:\\", "C:\\Old", "\\\\server\\share\\Videos"});
    CHECK(tmui::droppedPaths({"file:///home/me/a", "file://ser%2Fver/x"}, PathStyle::Windows).empty());
}

TEST_CASE("droppedPathsFromText reads text/uri-list")
{
    const std::string text = "# dragged from the file manager\r\nfile:///home/me/a.mkv\r\n\r\nhttps://example.com/b.mp4\r\n"
                             "  file:///home/me/Season%202/  \nfile:///home/me/c";
    CHECK(tmui::droppedPathsFromText(text, tmui::PathStyle::Posix) == Paths{"/home/me/a.mkv", "/home/me/Season 2", "/home/me/c"});
}

TEST_CASE("fileUri round trips through droppedPaths")
{
    using tmui::PathStyle;
    for (const std::string path : {"/home/me/ep 1.mkv", "/tmp/100%/a#b?c", "/caf\xC3\xA9", "/"}) {
        CAPTURE(path);
        CHECK(tmui::droppedPaths({tmui::fileUri(path, PathStyle::Posix)}, PathStyle::Posix) == Paths{path});
    }
    CHECK(tmui::fileUri("/home/me/ep 1.mkv", PathStyle::Posix) == "file:///home/me/ep%201.mkv");
    CHECK(tmui::fileUri("C:\\Users\\Dana\\ep 1.mkv", PathStyle::Windows) == "file:///C:/Users/Dana/ep%201.mkv");
    for (const std::string path : {"C:\\Users\\Dana\\ep 1.mkv", "\\\\server\\share\\a b"}) {
        CAPTURE(path);
        CHECK(tmui::droppedPaths({tmui::fileUri(path, PathStyle::Windows)}, PathStyle::Windows) == Paths{path});
    }
}

TEST_CASE("settings: typed values, bad keys and values that don't parse")
{
    tmui::MemorySettings settings;
    CHECK_FALSE(settings.get("a"));
    CHECK(settings.getString("a", "none") == "none");
    settings.setBool("flag", true);
    settings.setInt("count", -42);
    settings.setDouble("scale", 1.25);
    settings.set("word", "12x");
    CHECK(settings.getBool("flag", false));
    CHECK(settings.getInt("count", 0) == -42);
    CHECK(settings.getDouble("scale", 0) == 1.25);
    CHECK(settings.getInt("word", 7) == 7);
    CHECK(settings.getDouble("word", 0.5) == 0.5);
    CHECK(settings.getBool("word", true));
    settings.set("bad=key", "x");
    settings.set("", "x");
    settings.set("line\nbreak", "x");
    CHECK_FALSE(settings.get("bad=key"));
    CHECK_FALSE(settings.get(""));
    settings.remove("flag");
    CHECK_FALSE(settings.get("flag"));
}

TEST_CASE("file settings: saved on every change, read back whole, unreadable lines skipped")
{
    TempFolder folder;
    const fs::path path = folder.path / "nested" / "settings.txt";
    const std::string tricky = "line one\nline two\r\\n is not a break = still the value \xC3\xA9";
    {
        tmui::FileSettings settings(path);
        CHECK_FALSE(settings.get("x"));
        settings.set("last.folder", "/home/dana/Videos");
        settings.set("note", tricky);
        settings.setDouble("scale", 0.1);
        CHECK(fs::exists(path));
        CHECK_FALSE(fs::exists(fs::path(path).concat(".tmp")));
    }
    tmui::FileSettings again(path);
    CHECK(again.getString("last.folder") == "/home/dana/Videos");
    CHECK(again.getString("note") == tricky);
    CHECK(again.getDouble("scale", 0) == 0.1);
    again.remove("last.folder");
    CHECK(read(path).find("last.folder") == std::string::npos);

    // Written by hand: comments, junk, Windows line ends, an = in the value
    std::ofstream(path, std::ios::binary) << "# mine\r\njunk line\r\n=no key\r\nurl=https://example.com/?a=b\r\n";
    tmui::FileSettings edited(path);
    CHECK(edited.getString("url") == "https://example.com/?a=b");
    CHECK_FALSE(edited.get(""));
}

TEST_CASE("theme settings: saved and read back, defaults for what's missing")
{
    tmui::MemorySettings settings;
    const tmui::ThemeSettings defaults{.palette = "copper", .font = "system", .dark = false, .reduceTransparency = true};
    tmui::ThemeSettings loaded = tmui::loadThemeSettings(settings, defaults);
    CHECK(loaded.palette == "copper");
    CHECK(loaded.font == "system");
    CHECK_FALSE(loaded.dark);
    CHECK(loaded.reduceTransparency);

    tmui::saveThemeSettings(settings, {.palette = "mono", .font = "barlow", .dark = true, .reduceTransparency = false});
    loaded = tmui::loadThemeSettings(settings, defaults);
    CHECK(loaded.palette == "mono");
    CHECK(loaded.font == "barlow");
    CHECK(loaded.dark);
    CHECK_FALSE(loaded.reduceTransparency);
}
