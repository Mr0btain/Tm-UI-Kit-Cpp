#pragma once

#include "tmui/components/Button.hpp"
#include "tmui/components/Component.hpp"

#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace tmui {

/**
 * One choice in a dropdown or segmented control. In markup: <tm-option value="open" tone="accent">Open</tm-option>
 * inside the control
 */
struct Option {
    std::string value;
    std::string label;
    /** A colored dot before the label, like a status (TmDropdown's optionLeading) */
    std::optional<ToneName> dot;
    /** A count after the label, for tabs (TmTabs' badges). <tm-option badge="12"> */
    std::string badge;
    /** A kit icon name or SVG path, for the nav rail and bottom nav (TmNavItem's icon). <tm-option icon="home"> */
    std::string icon;
};

/**
 * Base for the controls that pick one of several options: the options are <tm-option> children, the picked one is the
 * value attribute, and picking sends a change event with a value parameter
 */
class Choice : public Component {
public:
    using Component::Component;

    std::string value() const;
    Choice& setValue(std::string_view value);
    /** Replaces the options */
    Choice& setOptions(const std::vector<Option>& options);
    Choice& setDisabled(bool disabled);
    /** Called with the value the user picked */
    Choice& onSelect(std::function<void(const std::string& value)> handler);
};

struct DropdownOptions {
    std::string label;
    std::string placeholder = "Choose one";
    std::string supportingText;
    std::string error;
    bool disabled = false;
    Size size = Size::Medium;
    std::string leadingIcon;
};

/**
 * TmDropdown: pick one of the options from a menu. Looks like a text field so it lines up in forms.
 *
 *     <tm-dropdown label="State" placeholder="Choose one" value="open">
 *         <tm-option value="open" tone="accent">Open</tm-option>
 *         <tm-option value="done" tone="success">Done</tm-option>
 *     </tm-dropdown>
 */
class Dropdown : public Choice {
public:
    Dropdown() = default;
    Dropdown(Rml::Element* parent, const std::vector<Option>& options, std::string_view value = {},
        const DropdownOptions& settings = {});
    explicit Dropdown(Rml::Element* element) : Choice(element) {}

    /** Opens the menu, as a click would */
    void open();
};

struct SegmentedOptions {
    std::string label;
    bool disabled = false;
    Size size = Size::Medium;
};

/**
 * TmSegmented: a few options side by side where one is always picked, like Dark / Light. When they don't fit the
 * width it shows a dropdown of the same options instead.
 *
 *     <tm-segmented label="Mode" value="dark"><tm-option value="dark">Dark</tm-option><tm-option value="light">Light</tm-option></tm-segmented>
 */
class Segmented : public Choice {
public:
    Segmented() = default;
    Segmented(Rml::Element* parent, const std::vector<Option>& options, std::string_view value,
        const SegmentedOptions& settings = {});
    explicit Segmented(Rml::Element* element) : Choice(element) {}
};

/**
 * Base for the controls that turn on and off: the checked (or selected) attribute is the state, and clicking it
 * flips the state and sends a change event with a checked parameter
 */
class Toggle : public Component {
public:
    using Component::Component;

    bool checked() const;
    Toggle& setChecked(bool checked);
    Toggle& setDisabled(bool disabled);
    /** Called with the new state when the user flips it */
    Toggle& onChange(std::function<void(bool checked)> handler);
};

/** TmSwitch: on or off. <tm-switch checked="true" label="Sample switch"/>; label is for screen readers */
class Switch : public Toggle {
public:
    Switch() = default;
    Switch(Rml::Element* parent, bool checked, std::string_view label = {});
    explicit Switch(Rml::Element* element) : Toggle(element) {}
};

/** TmCheckbox, with its label to the right; clicking the label flips it too. <tm-checkbox checked="true">Charge tax</tm-checkbox> */
class Checkbox : public Toggle {
public:
    Checkbox() = default;
    Checkbox(Rml::Element* parent, std::string_view label, bool checked = false);
    explicit Checkbox(Rml::Element* element) : Toggle(element) {}
};

/**
 * TmRadio: one option of a group where only one is picked. Radios with the same name in a document are a group:
 * picking one clears the others. <tm-radio name="pay" value="card" checked="true">Card</tm-radio>
 */
class Radio : public Toggle {
public:
    Radio() = default;
    Radio(Rml::Element* parent, std::string_view group, std::string_view value, std::string_view label, bool checked = false);
    explicit Radio(Rml::Element* element) : Toggle(element) {}
};

/** TmFilterChip: a chip that turns on and off, for filters like "Open only". <tm-chip checked="true" icon="user">Mine</tm-chip> */
class FilterChip : public Toggle {
public:
    FilterChip() = default;
    FilterChip(Rml::Element* parent, std::string_view text, bool checked = false, std::string_view icon = {});
    explicit FilterChip(Rml::Element* element) : Toggle(element) {}
};

} // namespace tmui
