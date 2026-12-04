#pragma once

#include <cstdint>
#include <string>

namespace tmui {

/** An sRGB color with straight (not premultiplied) alpha */
struct Color {
    std::uint8_t r = 0, g = 0, b = 0, a = 255;

    constexpr bool operator==(const Color&) const = default;

    /** As RCSS, like #7cc4ff29 */
    std::string rcss() const;
};

/**
 * A color with what goes on top of it, plus a faint version for backgrounds like badges and selected rows (TmTone)
 * @param color Solid fills, and text or icons sitting on [soft]
 * @param on Text or icons on a solid [color] fill
 * @param soft Faint fill made from [color]
 */
struct Tone {
    Color color;
    Color on;
    Color soft;

    constexpr bool operator==(const Tone&) const = default;
};

/**
 * Every color the kit uses, one set for dark and one for light (TmColors).
 * Back to front: background (with glow), surface cards, surfaceRaised for things on cards. glass is for floating
 * layers that blur what's behind them, surfaceSunken for input fills
 */
struct Colors {
    bool isDark = true;
    Color background;
    Color glow;
    Color glass;
    Color surface;
    Color surfaceRaised;
    Color surfaceSunken;
    Color hairline;
    Color outline;
    Color text;
    Color textMuted;
    Color textFaint;
    Tone accent;
    Tone success;
    Tone warning;
    Tone danger;
    Tone neutral;
    Color scrim;

    constexpr bool operator==(const Colors&) const = default;
};

} // namespace tmui
