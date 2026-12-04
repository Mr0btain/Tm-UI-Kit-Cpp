#pragma once

#include <tmui/theme/Types.hpp>

#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace Rml {
class Context;
class ElementDocument;
} // namespace Rml

namespace tmui {

/**
 * A theme the user can pick, with a dark and a light version (TmPalette)
 * @param id Saved in settings, so don't change it once released
 * @param description Shown under the name in a theme picker
 */
struct Palette {
    std::string id;
    std::string name;
    std::string description;
    Colors dark;
    Colors light;

    const Colors& colors(bool darkMode) const { return darkMode ? dark : light; }
};

/** Every palette the user can pick: the kit's (Bench, Copper, Mono), then any the app adds */
class Palettes {
public:
    static const std::vector<Palette>& all();
    /** Adds an app's own palette, or replaces one with the same id */
    static void add(Palette palette);
    /** The palette with this id, or the default (Bench) if there's none */
    static const Palette& byId(std::string_view id);
    static const Palette& defaultPalette();
};

/** One font file and the weight it's registered as (400 regular, 500 medium, 600 semibold, 700 bold) */
struct FontFace {
    /** A file path, a resource like app://fonts/inter.ttf, or relative to the folder given to Fonts::load */
    std::string path;
    int weight = 400;
};

/**
 * A font the user can pick for text (TmFont). Numbers always use Fonts::mono()
 * @param id Saved in settings, so don't change it once released
 * @param family The name RCSS uses for it
 * @param faces Empty means this device's own font, found when the fonts are loaded
 */
struct Font {
    std::string id;
    std::string name;
    std::string description;
    std::string family;
    std::vector<FontFace> faces;
};

/** Every font the user can pick: Barlow, Atkinson Hyperlegible, System, then any the app adds */
class Fonts {
public:
    static const std::vector<Font>& all();
    /** Adds an app's own font, or replaces one with the same id. Call before load */
    static void add(Font font);
    /** The font with this id, or the default (Barlow) if there's none */
    static const Font& byId(std::string_view id);
    static const Font& defaultFont();
    /** JetBrains Mono, for ticket numbers, money, PINs and SKUs */
    static const Font& mono();

    /**
     * Loads every font into RmlUi; tmui::initialise calls it with "tm://fonts". Add app fonts before that. Finds
     * the device's own font for "System" (Barlow stands in if there isn't one) and fonts for scripts the kit's fonts
     * don't cover, like Chinese, Japanese and Korean. Returns false if a kit font couldn't be loaded
     */
    static bool load(const std::string& fontsDir);
};

/** What the user picked */
struct ThemeSettings {
    std::string palette = "bench";
    std::string font = "barlow";
    bool dark = true;
    /** Draws glass as a solid surface, for readability or slower machines */
    bool reduceTransparency = false;
};

/**
 * The theme for an app's documents (TmTheme). Changing it does nothing until apply is called
 *
 * apply sets every color and the text font as --tm-* variables on each document's body, and these classes:
 * tm-dark or tm-light, tm-solid when reduce transparency is on, and tm-palette-<id>
 */
class Theme {
public:
    explicit Theme(ThemeSettings settings = {});

    const ThemeSettings& settings() const { return settings_; }
    void setSettings(ThemeSettings settings) { settings_ = std::move(settings); }
    void setPalette(std::string_view id) { settings_.palette = std::string(id); }
    void setFont(std::string_view id) { settings_.font = std::string(id); }
    void setDark(bool dark) { settings_.dark = dark; }
    void setReduceTransparency(bool reduce) { settings_.reduceTransparency = reduce; }

    const Palette& palette() const { return Palettes::byId(settings_.palette); }
    const Colors& colors() const { return palette().colors(settings_.dark); }
    const Font& font() const { return Fonts::byId(settings_.font); }

    /** The palette's dark colors whatever the mode, for things drawn like a terminal (TmLogTerminal) */
    const Colors& terminalColors() const { return palette().dark; }

    /**
     * Applies the theme to every document in the context, and to documents loaded into it later (dialogs, menus).
     * Call again after any change
     */
    void apply(Rml::Context* context) const;
    void apply(Rml::ElementDocument* document) const;

    /** The variables apply sets, like {"--tm-background", "#14171bff"} */
    std::vector<std::pair<std::string, std::string>> variables() const;

private:
    ThemeSettings settings_;
};

} // namespace tmui
