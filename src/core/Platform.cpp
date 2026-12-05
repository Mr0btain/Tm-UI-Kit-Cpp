// The platform pieces that don't need SDL: settings, dropped paths, and which platform is current
#include "tmui/Platform.hpp"

#include <RmlUi/Core/Log.h>

#include <cctype>
#include <charconv>
#include <fstream>
#include <locale>
#include <sstream>
#include <system_error>

namespace tmui {

// --- SettingsStore ---

bool SettingsStore::validKey(std::string_view key)
{
    return !key.empty() && key.find_first_of("=\n\r") == std::string_view::npos;
}

std::string SettingsStore::getString(std::string_view key, std::string_view fallback) const
{
    std::optional<std::string> value = get(key);
    return value ? *value : std::string(fallback);
}

bool SettingsStore::getBool(std::string_view key, bool fallback) const
{
    const std::optional<std::string> value = get(key);
    if (value == "true")
        return true;
    if (value == "false")
        return false;
    return fallback;
}

long long SettingsStore::getInt(std::string_view key, long long fallback) const
{
    const std::optional<std::string> value = get(key);
    if (!value)
        return fallback;
    long long result = 0;
    const char* end = value->data() + value->size();
    const auto [stop, error] = std::from_chars(value->data(), end, result);
    return error == std::errc() && stop == end ? result : fallback;
}

double SettingsStore::getDouble(std::string_view key, double fallback) const
{
    const std::optional<std::string> value = get(key);
    if (!value)
        return fallback;
    // The classic locale, so a saved 1.5 reads back the same whatever the user's locale writes for decimals
    std::istringstream in(*value);
    in.imbue(std::locale::classic());
    double result = 0;
    in >> result;
    return in && in.peek() == std::char_traits<char>::eof() ? result : fallback;
}

void SettingsStore::setBool(std::string_view key, bool value) { set(key, value ? "true" : "false"); }

void SettingsStore::setInt(std::string_view key, long long value) { set(key, std::to_string(value)); }

void SettingsStore::setDouble(std::string_view key, double value)
{
    std::ostringstream out;
    out.imbue(std::locale::classic());
    out.precision(17);
    out << value;
    set(key, out.str());
}

// --- MemorySettings ---

std::optional<std::string> MemorySettings::get(std::string_view key) const
{
    const auto found = values_.find(key);
    return found == values_.end() ? std::nullopt : std::optional<std::string>(found->second);
}

void MemorySettings::set(std::string_view key, std::string_view value)
{
    if (validKey(key))
        values_.insert_or_assign(std::string(key), std::string(value));
}

void MemorySettings::remove(std::string_view key)
{
    if (const auto found = values_.find(key); found != values_.end())
        values_.erase(found);
}

// --- FileSettings ---

namespace {

/** For messages: path::string() can throw on Windows for names outside the code page */
std::string utf8(const std::filesystem::path& path)
{
    const std::u8string text = path.u8string();
    return std::string(text.begin(), text.end());
}

std::string escapeValue(std::string_view value)
{
    std::string out;
    out.reserve(value.size());
    for (const char c : value) {
        switch (c) {
        case '\\': out += "\\\\"; break;
        case '\n': out += "\\n"; break;
        case '\r': out += "\\r"; break;
        default: out += c;
        }
    }
    return out;
}

std::string unescapeValue(std::string_view value)
{
    std::string out;
    out.reserve(value.size());
    for (std::size_t i = 0; i < value.size(); ++i) {
        if (value[i] != '\\' || i + 1 == value.size()) {
            out += value[i];
            continue;
        }
        const char next = value[++i];
        out += next == 'n' ? '\n' : next == 'r' ? '\r' : next;
    }
    return out;
}

} // namespace

FileSettings::FileSettings(std::filesystem::path path) : path_(std::move(path))
{
    std::ifstream in(path_, std::ios::binary);
    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        if (line.empty() || line.front() == '#')
            continue;
        const std::size_t equals = line.find('=');
        if (equals == std::string::npos)
            continue;
        const std::string_view key(line.data(), equals);
        if (validKey(key))
            values_.insert_or_assign(std::string(key), unescapeValue(std::string_view(line).substr(equals + 1)));
    }
}

std::optional<std::string> FileSettings::get(std::string_view key) const
{
    const auto found = values_.find(key);
    return found == values_.end() ? std::nullopt : std::optional<std::string>(found->second);
}

void FileSettings::set(std::string_view key, std::string_view value)
{
    if (!validKey(key)) {
        Rml::Log::Message(Rml::Log::LT_WARNING, "Setting not saved: '%.*s' isn't a valid key", int(key.size()), key.data());
        return;
    }
    const auto found = values_.find(key);
    if (found != values_.end() && found->second == value)
        return;
    values_.insert_or_assign(std::string(key), std::string(value));
    save();
}

void FileSettings::remove(std::string_view key)
{
    const auto found = values_.find(key);
    if (found == values_.end())
        return;
    values_.erase(found);
    save();
}

bool FileSettings::save() const
{
    std::error_code error;
    if (path_.has_parent_path())
        std::filesystem::create_directories(path_.parent_path(), error);
    std::filesystem::path temporary = path_;
    temporary += ".tmp";
    {
        std::ofstream out(temporary, std::ios::binary | std::ios::trunc);
        out << "# Settings, one key=value a line. \\n is a line break and \\\\ a backslash\n";
        for (const auto& [key, value] : values_)
            out << key << '=' << escapeValue(value) << '\n';
        out.flush();
        if (!out) {
            Rml::Log::Message(Rml::Log::LT_WARNING, "Couldn't write settings to %s", utf8(temporary).c_str());
            std::filesystem::remove(temporary, error);
            return false;
        }
    }
    std::filesystem::rename(temporary, path_, error);
    if (error) {
        Rml::Log::Message(Rml::Log::LT_WARNING, "Couldn't save settings as %s: %s", utf8(path_).c_str(),
            error.message().c_str());
        std::filesystem::remove(temporary, error);
        return false;
    }
    return true;
}

// --- Theme ---

namespace {
constexpr const char* paletteKey = "tm.theme.palette";
constexpr const char* fontKey = "tm.theme.font";
constexpr const char* darkKey = "tm.theme.dark";
constexpr const char* reduceTransparencyKey = "tm.theme.reduceTransparency";
} // namespace

ThemeSettings loadThemeSettings(const SettingsStore& settings, const ThemeSettings& defaults)
{
    ThemeSettings theme = defaults;
    theme.palette = settings.getString(paletteKey, defaults.palette);
    theme.font = settings.getString(fontKey, defaults.font);
    theme.dark = settings.getBool(darkKey, defaults.dark);
    theme.reduceTransparency = settings.getBool(reduceTransparencyKey, defaults.reduceTransparency);
    return theme;
}

void saveThemeSettings(SettingsStore& settings, const ThemeSettings& theme)
{
    settings.set(paletteKey, theme.palette);
    settings.set(fontKey, theme.font);
    settings.setBool(darkKey, theme.dark);
    settings.setBool(reduceTransparencyKey, theme.reduceTransparency);
}

// --- Dropped files ---

namespace {

PathStyle resolve(PathStyle style)
{
    if (style != PathStyle::Native)
        return style;
#if defined(_WIN32)
    return PathStyle::Windows;
#else
    return PathStyle::Posix;
#endif
}

bool isAlpha(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }

bool equalsIgnoringCase(std::string_view a, std::string_view b)
{
    if (a.size() != b.size())
        return false;
    for (std::size_t i = 0; i < a.size(); ++i)
        if (std::tolower(static_cast<unsigned char>(a[i])) != std::tolower(static_cast<unsigned char>(b[i])))
            return false;
    return true;
}

int hexValue(char c)
{
    if (c >= '0' && c <= '9')
        return c - '0';
    if (c >= 'a' && c <= 'f')
        return c - 'a' + 10;
    if (c >= 'A' && c <= 'F')
        return c - 'A' + 10;
    return -1;
}

/** %XX decoded; nothing for a broken escape or a NUL, which no path can hold */
std::optional<std::string> percentDecode(std::string_view text)
{
    std::string out;
    out.reserve(text.size());
    for (std::size_t i = 0; i < text.size(); ++i) {
        if (text[i] != '%') {
            out += text[i];
            continue;
        }
        if (i + 2 >= text.size())
            return std::nullopt;
        const int high = hexValue(text[i + 1]), low = hexValue(text[i + 2]);
        if (high < 0 || low < 0 || (high == 0 && low == 0))
            return std::nullopt;
        out += char(high * 16 + low);
        i += 2;
    }
    return out;
}

/** The local path of one file: URI, or nothing */
std::optional<std::string> pathOf(std::string_view uri, PathStyle style)
{
    // A URI has no spaces or control characters (they come %-escaped), and a file: one has no query or fragment
    for (const char c : uri)
        if (static_cast<unsigned char>(c) <= 0x20 || c == 0x7f || c == '?' || c == '#')
            return std::nullopt;
    const std::size_t colon = uri.find(':');
    if (colon == std::string_view::npos || !equalsIgnoringCase(uri.substr(0, colon), "file"))
        return std::nullopt;
    std::string_view rest = uri.substr(colon + 1);

    std::string_view host;
    if (rest.substr(0, 2) == "//") {
        rest.remove_prefix(2);
        const std::size_t slash = rest.find('/');
        host = rest.substr(0, slash);
        rest = slash == std::string_view::npos ? std::string_view() : rest.substr(slash);
        if (equalsIgnoringCase(host, "localhost"))
            host = {};
    }
    if (rest.empty() || rest.front() != '/')
        return std::nullopt;
    std::optional<std::string> path = percentDecode(rest);
    if (!path)
        return std::nullopt;

    if (style == PathStyle::Posix) {
        if (!host.empty())
            return std::nullopt; // on another computer
        while (path->size() > 1 && path->back() == '/')
            path->pop_back();
        return path;
    }

    std::string windows;
    if (!host.empty()) {
        // file://server/share/a.mkv is \\server\share\a.mkv
        const std::optional<std::string> server = percentDecode(host);
        if (!server || server->find_first_of("\\/") != std::string::npos)
            return std::nullopt;
        windows = "\\\\" + *server + *path;
    } else if (path->size() >= 3 && isAlpha((*path)[1]) && ((*path)[2] == ':' || (*path)[2] == '|') &&
               (path->size() == 3 || (*path)[3] == '/')) {
        // /C:/Users is C:\Users
        windows = std::string(1, (*path)[1]) + ':' + path->substr(3);
        if (windows.size() == 2)
            windows += '\\';
    } else {
        return std::nullopt; // no drive: not a Windows path
    }
    for (char& c : windows)
        if (c == '/')
            c = '\\';
    const std::size_t root = host.empty() ? 3 : 2; // keep C:\ whole
    while (windows.size() > root && windows.back() == '\\')
        windows.pop_back();
    return windows;
}

bool unreserved(char c)
{
    return isAlpha(c) || (c >= '0' && c <= '9') || c == '-' || c == '.' || c == '_' || c == '~' || c == '/';
}

std::string percentEncode(std::string_view text)
{
    static constexpr char hex[] = "0123456789ABCDEF";
    std::string out;
    for (const char c : text) {
        if (unreserved(c)) {
            out += c;
        } else {
            const auto byte = static_cast<unsigned char>(c);
            out += '%';
            out += hex[byte >> 4];
            out += hex[byte & 15];
        }
    }
    return out;
}

} // namespace

std::vector<std::string> droppedPaths(const std::vector<std::string>& uris, PathStyle style)
{
    style = resolve(style);
    std::vector<std::string> paths;
    for (const std::string& uri : uris)
        if (std::optional<std::string> path = pathOf(uri, style))
            paths.push_back(std::move(*path));
    return paths;
}

std::vector<std::string> droppedPathsFromText(std::string_view text, PathStyle style)
{
    std::vector<std::string> uris;
    std::size_t from = 0;
    while (from < text.size()) {
        std::size_t end = text.find('\n', from);
        if (end == std::string_view::npos)
            end = text.size();
        std::string_view line = text.substr(from, end - from);
        from = end + 1;
        while (!line.empty() && (line.back() == '\r' || line.back() == ' ' || line.back() == '\t'))
            line.remove_suffix(1);
        while (!line.empty() && (line.front() == ' ' || line.front() == '\t'))
            line.remove_prefix(1);
        if (!line.empty() && line.front() != '#')
            uris.emplace_back(line);
    }
    return droppedPaths(uris, style);
}

std::string fileUri(std::string_view path, PathStyle style)
{
    if (resolve(style) == PathStyle::Posix)
        return "file://" + percentEncode(path);
    std::string forward(path);
    for (char& c : forward)
        if (c == '\\')
            c = '/';
    if (forward.substr(0, 2) == "//") // \\server\share
        return "file:" + percentEncode(forward);
    if (forward.size() >= 2 && isAlpha(forward[0]) && forward[1] == ':')
        return "file:///" + forward.substr(0, 2) + percentEncode(std::string_view(forward).substr(2));
    return "file:///" + percentEncode(forward);
}

// --- The current platform ---

namespace {
Platform*& current()
{
    static Platform* platform = nullptr;
    return platform;
}
} // namespace

Platform* platform() { return current(); }

void setPlatform(Platform* platform) { current() = platform; }

} // namespace tmui
