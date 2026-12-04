#pragma once

#include "tmui/Overlay.hpp"
#include "tmui/components/Component.hpp"

#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace Rml {
class Element;
}

namespace tmui {

/** TmMenuItem */
struct MenuItem {
    std::string text;
    /** Runs after the menu closes */
    std::function<void()> onClick;
    /** A kit icon name or SVG path, shown before the text */
    std::string icon;
    /** A colored dot before the text instead, like a status (TmDot) */
    std::optional<ToneName> dot;
    /** Muted text at the end, like a shortcut */
    std::string trailingText;
    /** The current choice: accent color and a check */
    bool selected = false;
    bool enabled = true;
    /** Danger color, for things like delete */
    bool destructive = false;
};

struct MenuOptions {
    /** From the anchor's bottom left corner, in dp */
    float offsetX = 0.f;
    float offsetY = 4.f;
    float minWidth = 160.f;
    /** After the menu closed without a choice (outside press, Escape, resize) */
    std::function<void()> onDismiss;
    /** After the menu closed, whatever the reason */
    std::function<void()> onClose;
};

/**
 * TmMenu: a glass menu under [anchor], or above it when there's more room there. Opening it focuses the selected
 * item (or the first); Up, Down, Home and End move between items, Enter or Space picks one, Escape or a press outside
 * closes it, and focus goes back to the anchor. Picking an item closes the menu, then runs its onClick
 */
Overlay openMenu(Rml::Element* anchor, std::vector<MenuItem> items, MenuOptions options = {});

} // namespace tmui
