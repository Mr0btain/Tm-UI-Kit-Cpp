#include "tmui/Resources.hpp"
#include "tmui/Theme.hpp"
#include "tmui/theme/Tokens.hpp"

#include <RmlUi/Core/Core.h>
#include <RmlUi/Core/Log.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <set>

namespace tmui {

namespace {

Font fromTokens(const tokens::FontData& data)
{
    Font font{data.id, data.name, data.description, data.family, {}};
    for (int i = 0; i < data.faceCount; ++i)
        font.faces.push_back({data.faces[i].file, data.faces[i].weight});
    return font;
}

std::vector<Font>& fontList()
{
    static std::vector<Font> list = [] {
        std::vector<Font> fonts;
        for (const tokens::FontData& data : tokens::fonts)
            fonts.push_back(fromTokens(data));
        return fonts;
    }();
    return list;
}

bool exists(const std::string& path)
{
    std::error_code error;
    return !path.empty() && std::filesystem::is_regular_file(path, error);
}

#if defined(__linux__) || defined(__FreeBSD__)
// Asks fontconfig which file it would use, like `fc-match -f '%{file}' 'sans-serif:weight=200'`
std::string fcMatch(const std::string& pattern)
{
    const std::string command = "fc-match -f '%{file}' '" + pattern + "' 2>/dev/null";
    FILE* pipe = popen(command.c_str(), "r");
    if (!pipe)
        return {};
    char buffer[1024];
    std::string result;
    while (std::fgets(buffer, sizeof(buffer), pipe))
        result += buffer;
    pclose(pipe);
    return result;
}
#endif

#if defined(_WIN32)
std::string windowsFontsDir()
{
    const char* windir = std::getenv("WINDIR");
    return std::string(windir ? windir : "C:\\Windows") + "\\Fonts\\";
}
#endif

/** The device's own UI font, with the weights it has */
std::vector<FontFace> systemFaces()
{
    std::vector<FontFace> faces;
#if defined(_WIN32)
    const std::string dir = windowsFontsDir();
    for (const FontFace& face : {FontFace{"segoeui.ttf", 400}, FontFace{"seguisb.ttf", 600}, FontFace{"segoeuib.ttf", 700}}) {
        if (exists(dir + face.path))
            faces.push_back({dir + face.path, face.weight});
    }
#elif defined(__APPLE__)
    // San Francisco is a variable font; weight 0 loads every weight it has
    if (exists("/System/Library/Fonts/SFNS.ttf"))
        faces.push_back({"/System/Library/Fonts/SFNS.ttf", 0});
    else if (exists("/System/Library/Fonts/HelveticaNeue.ttc"))
        faces.push_back({"/System/Library/Fonts/HelveticaNeue.ttc", 0});
#elif defined(__linux__) || defined(__FreeBSD__)
    // fontconfig weights: 80 regular, 100 medium, 180 semibold, 200 bold. It gives its nearest file when it
    // doesn't have a weight, so each file is loaded once, at the weight the file itself says (weight 0)
    std::set<std::string> seen;
    for (int fcWeight : {80, 100, 180, 200}) {
        const std::string file = fcMatch("sans-serif:weight=" + std::to_string(fcWeight));
        if (exists(file) && seen.insert(file).second)
            faces.push_back({file, 0});
    }
#endif
    return faces;
}

/** Fonts for scripts the kit's fonts don't have, like Chinese, Japanese and Korean */
std::vector<std::string> fallbackFiles()
{
    std::vector<std::string> files;
#if defined(_WIN32)
    const std::string dir = windowsFontsDir();
    for (const char* name : {"msyh.ttc", "YuGothR.ttc", "malgun.ttf", "seguisym.ttf"}) {
        if (exists(dir + name))
            files.push_back(dir + name);
    }
#elif defined(__APPLE__)
    for (const char* path : {"/System/Library/Fonts/PingFang.ttc", "/System/Library/Fonts/Hiragino Sans GB.ttc",
             "/System/Library/Fonts/AppleSDGothicNeo.ttc", "/System/Library/Fonts/Apple Symbols.ttf"}) {
        if (exists(path))
            files.push_back(path);
    }
#elif defined(__linux__) || defined(__FreeBSD__)
    std::set<std::string> seen;
    for (const char* pattern : {"sans-serif:lang=zh-cn", "sans-serif:lang=ja", "sans-serif:lang=ko", "symbol"}) {
        const std::string file = fcMatch(pattern);
        if (exists(file) && seen.insert(file).second)
            files.push_back(file);
    }
#endif
    return files;
}

// Relative face paths are inside fontsDir, which may be tm://fonts or a folder on disk
std::string resolve(const std::string& fontsDir, const std::string& path)
{
    return Resources::join(fontsDir + "/", path);
}

bool loadFace(const std::string& file, const std::string& family, int weight)
{
    return Rml::LoadFontFace(file, family, Rml::Style::FontStyle::Normal,
        weight > 0 ? Rml::Style::FontWeight(weight) : Rml::Style::FontWeight::Auto);
}

} // namespace

const std::vector<Font>& Fonts::all() { return fontList(); }

void Fonts::add(Font font)
{
    auto& list = fontList();
    auto existing = std::find_if(list.begin(), list.end(), [&](const Font& f) { return f.id == font.id; });
    if (existing != list.end())
        *existing = std::move(font);
    else
        list.push_back(std::move(font));
}

const Font& Fonts::byId(std::string_view id)
{
    const auto& list = fontList();
    auto found = std::find_if(list.begin(), list.end(), [&](const Font& f) { return f.id == id; });
    return found != list.end() ? *found : defaultFont();
}

const Font& Fonts::defaultFont() { return fontList().front(); }

const Font& Fonts::mono()
{
    static const Font font = fromTokens(tokens::mono);
    return font;
}

bool Fonts::load(const std::string& fontsDir)
{
    bool ok = true;
    auto loadFont = [&](const Font& font, const std::vector<FontFace>& faces) {
        for (const FontFace& face : faces) {
            const std::string file = resolve(fontsDir, face.path);
            if (!loadFace(file, font.family, face.weight)) {
                Rml::Log::Message(Rml::Log::LT_ERROR, "Couldn't load %s for the %s font", file.c_str(), font.name.c_str());
                ok = false;
            }
        }
    };

    loadFont(mono(), mono().faces);
    for (const Font& font : fontList()) {
        if (!font.faces.empty()) {
            loadFont(font, font.faces);
            continue;
        }
        // The device's own font, or Barlow under the same family name if it can't be found
        std::vector<FontFace> faces = systemFaces();
        if (faces.empty()) {
            Rml::Log::Message(Rml::Log::LT_WARNING, "Couldn't find this device's font, %s uses %s", font.name.c_str(),
                defaultFont().name.c_str());
            faces = defaultFont().faces;
        }
        const bool kitOk = ok;
        loadFont(font, faces);
        ok = kitOk; // a missing system font isn't the kit's fault
    }

    for (const std::string& file : fallbackFiles()) {
        if (!Rml::LoadFontFace(file, true))
            Rml::Log::Message(Rml::Log::LT_WARNING, "Couldn't load the fallback font %s", file.c_str());
    }
    return ok;
}

} // namespace tmui
