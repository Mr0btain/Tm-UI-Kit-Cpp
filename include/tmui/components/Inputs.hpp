#pragma once

#include "tmui/components/Button.hpp"
#include "tmui/components/Component.hpp"

#include <chrono>
#include <functional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace tmui {

/** PasswordStrength: strong is 8 or more characters with upper and lower case letters, a number and a symbol */
enum class PasswordStrength { Weak, Strong };
PasswordStrength passwordStrength(std::string_view password);

/**
 * The parts of [text] that match [query], ignoring case, as byte ranges [start, end). Nothing for a blank query.
 * Case is folded for ASCII letters only
 */
std::vector<std::pair<std::size_t, std::size_t>> findMatches(std::string_view text, std::string_view query);

/**
 * highlightMatch: [text] as RML, escaped, with each match wrapped in <span class="tm-match"> (bold, in the text's own
 * color; restyle .tm-match to color it). Put it in an element with SetInnerRML
 */
std::string highlightMatch(std::string_view text, std::string_view query);

/** TM_SEARCH_DEBOUNCE: how long typing has to pause before a search runs */
inline constexpr std::chrono::milliseconds searchDebounce{350};

struct TextFieldOptions {
    std::string label;
    std::string placeholder;
    /** Help under the field */
    std::string supportingText;
    /** Shown in place of the help, in red, and turns the border red */
    std::string error;
    std::string value;
    bool disabled = false;
    bool readOnly = false;
    Size size = Size::Medium;
    /** A kit icon name or SVG path before the text */
    std::string leadingIcon;
    /** Text before the value that can't be edited, like "$" */
    std::string prefix;
    /** More than 0 makes it a multi-line field this many lines tall */
    int lines = 0;
};

/**
 * TmTextField, and TmFieldFrame's look: label above, a sunken well, help or error below. The accent border shows
 * while it has focus.
 *
 *     <tm-field label="Email" icon="mail" supporting="Receipts go here" value="dana@example.com"/>
 *     <tm-field label="Phone" error="Phone numbers need 10 digits"/>
 *     <tm-field label="Notes" lines="3"/>
 *     <tm-field type="password" label="Password" show-strength="true"/>
 *     <tm-field type="search" placeholder="Search" loading="true"/>
 *
 * The field's value attribute follows what's typed. Typing sends a change event (parameters value, and linebreak
 * when Enter was pressed) that bubbles up from the tm-field
 */
class TextField : public Component {
public:
    TextField() = default;
    TextField(Rml::Element* parent, const TextFieldOptions& options);
    explicit TextField(Rml::Element* element) : Component(element) {}

    std::string value() const;
    TextField& setValue(std::string_view value);
    TextField& setError(std::string_view error);
    TextField& setSupportingText(std::string_view text);
    TextField& setDisabled(bool disabled);

    /** Called with the new value as it's typed */
    TextField& onChange(std::function<void(const std::string&)> handler);
    /** Called when Enter is pressed in a one-line field */
    TextField& onSubmit(std::function<void(const std::string&)> handler);

    /** The <input> or <textarea> inside, once built (after the first update) */
    Rml::Element* input() const;
    /** Moves the keyboard focus into the field, now or (before it's built) as soon as it's built */
    void focus();
};

struct PasswordFieldOptions {
    std::string label = "Password";
    std::string error;
    std::string value;
    bool disabled = false;
    Size size = Size::Medium;
    /** A meter under the field saying whether it's strong enough */
    bool showStrength = false;
};

/** TmPasswordField: a text field that hides what's typed, with a button to show it */
class PasswordField : public TextField {
public:
    PasswordField() = default;
    PasswordField(Rml::Element* parent, const PasswordFieldOptions& options);
    explicit PasswordField(Rml::Element* element) : TextField(element) {}

    /** Called when the password turns strong or weak, and once at the start */
    PasswordField& onStrengthChange(std::function<void(bool strong)> handler);
};

struct SearchFieldOptions {
    std::string placeholder = "Search";
    std::string label;
    std::string query;
    bool disabled = false;
    /** A spinner in place of the clear button, while results load */
    bool loading = false;
    Size size = Size::Medium;
};

/** TmSearchField: a search icon, and a button that clears it. Enter runs onSubmit */
class SearchField : public TextField {
public:
    SearchField() = default;
    SearchField(Rml::Element* parent, const SearchFieldOptions& options);
    explicit SearchField(Rml::Element* element) : TextField(element) {}

    SearchField& setLoading(bool loading);
};

/** TmFieldPair: two fields side by side, splitting the row evenly. In markup: <div class="tm-field-pair"> */
Rml::Element* addFieldPair(Rml::Element* parent);

} // namespace tmui
