#pragma once

#include <functional>
#include <string>
#include <string_view>

namespace Rml {
class Element;
}

namespace tmui {

/** TmButtonVariant */
enum class Variant { Primary, Secondary, Ghost, Danger };
/** TmControlSize: 32, 40 or 52dp tall */
enum class Size { Small, Medium, Large };

struct ButtonOptions {
    Variant variant = Variant::Primary;
    Size size = Size::Medium;
    /** A kit icon name ("check"), or any SVG path or resource ("app://icons/logo.svg") */
    std::string icon;
    bool disabled = false;
    /** Runs the app's handler for action="name" (tmui::onAction) when clicked */
    std::string action;
};

/**
 * TmButton. In markup:
 *
 *     <tm-button variant="secondary" size="small" icon="check" action="save">Save customer</tm-button>
 *
 * or from code, appended to [parent]:
 *
 *     tmui::Button(row, "Save customer", {.icon = "check"}).onClick([&] { save(); });
 *
 * The wrapper is a handle to the element; copies share it, and it doesn't own it
 */
class Button {
public:
    Button(Rml::Element* parent, std::string_view text, const ButtonOptions& options = {});
    /** Wraps an existing tm-button, like one from markup */
    explicit Button(Rml::Element* element) : element_(element) {}

    /** Called on click, tap, and Enter or Space while focused; not while disabled */
    Button& onClick(std::function<void()> handler);

    Button& setText(std::string_view text);
    Button& setDisabled(bool disabled);
    Button& setVariant(Variant variant);
    Button& setIcon(std::string_view icon);

    Rml::Element* element() const { return element_; }

private:
    Rml::Element* element_ = nullptr;
};

const char* toString(Variant variant);
const char* toString(Size size);

} // namespace tmui
