#pragma once

#include "tmui/components/Component.hpp"

#include <functional>
#include <string>
#include <string_view>

namespace tmui {

/** TmButtonVariant */
enum class Variant {
    /** The one main action in a view */
    Primary,
    /** Other actions next to the main one */
    Secondary,
    /** Low key actions, like cancel or toolbar buttons */
    Ghost,
    /** Actions that delete or can't be undone */
    Danger,
};

/** TmControlSize: 32, 40 or 52dp tall; Large is for touch screens at the counter and kiosk */
enum class Size { Small, Medium, Large };

const char* toString(Variant variant);
const char* toString(Size size);

struct ButtonOptions {
    Variant variant = Variant::Primary;
    Size size = Size::Medium;
    /** Before the text: a kit icon name ("check") or any SVG path or resource ("app://icons/logo.svg") */
    std::string icon;
    /** After the text */
    std::string trailingIcon;
    bool disabled = false;
    /** Shows a spinner in place of the icon and ignores clicks */
    bool loading = false;
    /** Runs the app's handler for action="name" (tmui::onAction) when clicked */
    std::string action;
};

/**
 * TmButton, the button used everywhere. Name it for what happens: "Save customer", not "Submit".
 *
 *     <tm-button variant="secondary" size="small" icon="printer" trailing-icon="chevron-down" action="print">Print</tm-button>
 *     <tm-button loading="true">Saving</tm-button>
 *     <tm-button disabled="disabled">Disabled</tm-button>
 *
 *     tmui::Button(row, "Save customer", {.icon = "check"}).onClick([&] { save(); });
 */
class Button : public Component {
public:
    Button() = default;
    Button(Rml::Element* parent, std::string_view text, const ButtonOptions& options = {});
    explicit Button(Rml::Element* element) : Component(element) {}

    /** Called on click, tap, and Enter or Space while focused; not while disabled or loading */
    Button& onClick(std::function<void()> handler);

    Button& setText(std::string_view text);
    Button& setDisabled(bool disabled);
    Button& setLoading(bool loading);
    Button& setVariant(Variant variant);
    Button& setIcon(std::string_view icon);
};

struct IconButtonOptions {
    Variant variant = Variant::Ghost;
    Size size = Size::Medium;
    bool disabled = false;
    std::string action;
};

/**
 * TmIconButton: a square button with just an icon, ghost by default for toolbars and rows. [label] says what it does,
 * for tooltips and screen readers.
 *
 *     <tm-icon-button icon="edit-2" label="Edit"/>
 */
class IconButton : public Component {
public:
    IconButton() = default;
    IconButton(Rml::Element* parent, std::string_view icon, std::string_view label, const IconButtonOptions& options = {});
    explicit IconButton(Rml::Element* element) : Component(element) {}

    IconButton& onClick(std::function<void()> handler);
    IconButton& setDisabled(bool disabled);
};

struct ButtonRowOptions {
    std::string confirmText;
    std::string cancelText = "Cancel";
    /** Danger when confirming deletes something */
    Variant confirmVariant = Variant::Primary;
    bool confirmEnabled = true;
    bool loading = false;
    Size size = Size::Medium;
};

/**
 * TmButtonRow: cancel (ghost) and confirm, right aligned, confirm last. Name confirm for what it does ("Delete
 * ticket"). In markup it's a <div class="tm-button-row"> with the two buttons in it
 */
struct ButtonRow {
    ButtonRow(Rml::Element* parent, const ButtonRowOptions& options, std::function<void()> onConfirm,
        std::function<void()> onCancel);

    Rml::Element* row = nullptr;
    Button cancel;
    Button confirm;
};

} // namespace tmui
