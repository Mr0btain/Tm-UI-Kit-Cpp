#include "tmui/components/Inputs.hpp"

#include "KitElement.hpp"
#include "tmui/Kit.hpp"

#include <RmlUi/Core.h>

#include <cctype>
#include <cstdlib>
#include <memory>

namespace tmui {

PasswordStrength passwordStrength(std::string_view password)
{
    bool lower = false, upper = false, digit = false, symbol = false;
    std::size_t characters = 0;
    for (const char c : password) {
        const auto byte = static_cast<unsigned char>(c);
        if ((byte & 0xC0) != 0x80) // count characters, not UTF-8 continuation bytes
            ++characters;
        if (byte >= 'a' && byte <= 'z')
            lower = true;
        else if (byte >= 'A' && byte <= 'Z')
            upper = true;
        else if (byte >= '0' && byte <= '9')
            digit = true;
        else
            symbol = true;
    }
    return lower && upper && digit && symbol && characters >= 8 ? PasswordStrength::Strong : PasswordStrength::Weak;
}

std::vector<std::pair<std::size_t, std::size_t>> findMatches(std::string_view text, std::string_view query)
{
    std::vector<std::pair<std::size_t, std::size_t>> matches;
    bool blank = true;
    for (const char c : query)
        if (!std::isspace(static_cast<unsigned char>(c)))
            blank = false;
    if (blank || query.size() > text.size())
        return matches;

    auto lower = [](char c) { return char(std::tolower(static_cast<unsigned char>(c))); };
    for (std::size_t i = 0; i + query.size() <= text.size();) {
        bool same = true;
        for (std::size_t j = 0; j < query.size() && same; ++j)
            same = lower(text[i + j]) == lower(query[j]);
        if (same) {
            matches.emplace_back(i, i + query.size());
            i += query.size();
        } else {
            ++i;
        }
    }
    return matches;
}

std::string highlightMatch(std::string_view text, std::string_view query)
{
    std::string rml;
    std::size_t at = 0;
    for (const auto& [start, end] : findMatches(text, query)) {
        rml += escapeRml(text.substr(at, start - at));
        rml += "<span class=\"tm-match\">" + escapeRml(text.substr(start, end - start)) + "</span>";
        at = end;
    }
    rml += escapeRml(text.substr(at));
    return rml;
}

namespace detail {

namespace {

void setText(Rml::Element* element, std::string_view text)
{
    element->SetInnerRML(escapeRml(text));
    if (text.empty())
        element->SetProperty("display", "none");
    else
        element->RemoveProperty("display");
}

/**
 * <tm-field>: label, a well with an optional icon and prefix, the input, buttons at the end (show password, clear
 * search), then the help or error and, for passwords, the strength meter
 */
class ElementField final : public KitElement {
public:
    RMLUI_RTTI_DeclareWithParent(ElementField, KitElement)
    using KitElement::KitElement;

    Rml::Element* input() const { return input_; }

protected:
    Names watched() const override
    {
        static constexpr const char* names[] = {"type", "lines", "icon", "prefix", "show-strength"};
        return names;
    }

    void build() override
    {
        const std::string type = attribute(this, "type", "text");
        const int lines = std::atoi(attribute(this, "lines", "0").c_str());

        label_ = generated("p", "tm-field-label");
        well_ = generated("div", "tm-field-well");

        std::string icon = attribute(this, "icon");
        if (icon.empty() && type == "search")
            icon = "search";
        if (!icon.empty())
            addIcon(well_, icon, "tm-icon tm-field-icon");
        if (const std::string prefix = attribute(this, "prefix"); !prefix.empty())
            addText(addElement(well_, "span", "tm-field-prefix"), prefix);

        if (lines > 0) {
            input_ = addElement(well_, "textarea", "tm-field-input");
            input_->SetAttribute("rows", lines);
            SetClass("tm-multiline", true);
        } else {
            input_ = addElement(well_, "input", "tm-field-input");
            input_->SetAttribute("type", Rml::String(type == "password" ? "password" : "text"));
            SetClass("tm-multiline", false);
        }
        input_->SetAttribute("value", attribute(this, "value"));

        trailing_ = addElement(well_, "div", "tm-field-trailing");
        reveal_ = clear_ = spinner_ = nullptr;
        if (type == "password") {
            reveal_ = addElement(trailing_, "tm-icon-button");
            reveal_->SetAttribute("size", Rml::String("small"));
            setRevealed(false);
            listen(reveal_, Rml::EventId::Click, [this](Rml::Event&) {
                setRevealed(input_->GetAttribute<Rml::String>("type", "") == "password");
                tmui::focus(input_);
                caretToEnd();
            });
        } else if (type == "search") {
            spinner_ = addIcon(trailing_, "spinner", "tm-spinner tm-field-spinner");
            clear_ = addElement(trailing_, "tm-icon-button");
            clear_->SetAttribute("size", Rml::String("small"));
            clear_->SetAttribute("icon", Rml::String("x"));
            clear_->SetAttribute("label", Rml::String("Clear search"));
            listen(clear_, Rml::EventId::Click, [this](Rml::Event&) {
                SetAttribute("value", Rml::String());
                input_->DispatchEvent(Rml::EventId::Change, {{"value", Rml::Variant(Rml::String())}, {"linebreak", Rml::Variant(false)}});
                tmui::focus(input_);
            });
        }

        message_ = generated("p", "tm-field-message");
        meter_ = nullptr;
        if (type == "password" && flag(this, "show-strength")) {
            meter_ = generated("div", "tm-strength");
            Rml::Element* bars = addElement(meter_, "div", "tm-strength-bars");
            addElement(bars, "div", "tm-strength-bar");
            addElement(bars, "div", "tm-strength-bar");
            addElement(meter_, "p", "tm-strength-text");
        }

        // Typing: keep value= in step, and update what depends on the text
        listen(input_, Rml::EventId::Change, [this](Rml::Event& event) {
            if (event.GetTargetElement() != input_)
                return;
            mirroring_ = true;
            SetAttribute("value", event.GetParameter<Rml::String>("value", ""));
            mirroring_ = false;
            updateTrailing();
        });
        listen(input_, Rml::EventId::Focus, [this](Rml::Event&) { SetClass("tm-focused", !flag(this, "readonly")); });
        listen(input_, Rml::EventId::Blur, [this](Rml::Event&) { SetClass("tm-focused", false); });
        // A press anywhere in the well but on its buttons puts the caret in the field
        listen(well_, Rml::EventId::Mousedown, [this](Rml::Event& event) {
            for (Rml::Element* e = event.GetTargetElement(); e && e != well_; e = e->GetParentNode())
                if (e == input_ || e == trailing_)
                    return;
            if (!flag(this, "disabled"))
                input_->Focus();
        });
    }

    void sync() override
    {
        setText(label_, attribute(this, "label"));
        const std::string error = attribute(this, "error");
        SetClass("tm-error", !error.empty());
        setText(message_, error.empty() ? attribute(this, "supporting") : error);

        input_->SetAttribute("placeholder", attribute(this, "placeholder"));
        setFlag(input_, "disabled", flag(this, "disabled"));
        setFlag(input_, "readonly", flag(this, "readonly"));
        if (!mirroring_) {
            const std::string value = attribute(this, "value");
            if (input_->GetAttribute<Rml::String>("value", "") != value)
                input_->SetAttribute("value", value);
        }
        if (flag(this, "disabled") && IsClassSet("tm-focused"))
            SetClass("tm-focused", false);
        updateTrailing();
        // autofocus="true": take the focus once built, with the caret after the text
        if (flag(this, "autofocus")) {
            RemoveAttribute("autofocus");
            if (tmui::focus(input_))
                caretToEnd();
        }
    }

private:
    void setRevealed(bool revealed)
    {
        // RmlUi makes a new text widget when the type changes. It doesn't know the text's layout until the value is
        // set again (End and arrows go nowhere), and if the input already had focus it never hears about it
        const bool focused = input_->IsPseudoClassSet("focus");
        input_->SetAttribute("type", Rml::String(revealed ? "text" : "password"));
        if (auto* input = rmlui_dynamic_cast<Rml::ElementFormControlInput*>(input_)) {
            const Rml::String value = input->GetValue();
            input->SetValue("");
            input->SetValue(value);
        }
        if (focused) {
            input_->Blur();
            input_->Focus();
        }
        reveal_->SetAttribute("icon", Rml::String(revealed ? "eye-off" : "eye"));
        reveal_->SetAttribute("label", Rml::String(revealed ? "Hide password" : "Show password"));
    }

    void caretToEnd()
    {
        if (auto* input = rmlui_dynamic_cast<Rml::ElementFormControlInput*>(input_)) {
            const int end = int(input->GetValue().size());
            input->SetSelectionRange(end, end);
        }
    }

    void updateTrailing()
    {
        const std::string value = attribute(this, "value");
        if (clear_) {
            const bool loading = flag(this, "loading");
            spinner_->SetProperty("display", loading ? "inline-block" : "none");
            clear_->SetProperty("display", !loading && !value.empty() ? "inline-block" : "none");
        }
        if (meter_) {
            const bool strong = passwordStrength(value) == PasswordStrength::Strong;
            meter_->SetProperty("display", value.empty() ? "none" : "block");
            meter_->SetAttribute("tone", Rml::String(strong ? "success" : "danger"));
            meter_->SetClass("tm-strong", strong);
            meter_->GetLastChild()->SetInnerRML(strong ? "Strong password"
                                                       : "Use 8 or more characters with upper and lower case letters, "
                                                         "a number and a symbol");
        }
    }

    Rml::Element* label_ = nullptr;
    Rml::Element* well_ = nullptr;
    Rml::Element* input_ = nullptr;
    Rml::Element* trailing_ = nullptr;
    Rml::Element* reveal_ = nullptr;
    Rml::Element* clear_ = nullptr;
    Rml::Element* spinner_ = nullptr;
    Rml::Element* message_ = nullptr;
    Rml::Element* meter_ = nullptr;
    bool mirroring_ = false;
};

RMLUI_RTTI_Define(ElementField)

ElementField* asField(Rml::Element* element)
{
    return rmlui_dynamic_cast<ElementField*>(element);
}

} // namespace

void registerInputs()
{
    static Rml::ElementInstancerGeneric<ElementField> field;
    Rml::Factory::RegisterElementInstancer("tm-field", &field);
}

} // namespace detail

namespace {

void applyCommon(Component& field, const std::string& label, const std::string& value, bool disabled, Size size)
{
    if (!label.empty())
        field.setAttribute("label", label);
    if (!value.empty())
        field.setAttribute("value", value);
    if (disabled)
        field.setAttribute("disabled", "disabled");
    field.setAttribute("size", toString(size));
}

} // namespace

TextField::TextField(Rml::Element* parent, const TextFieldOptions& options) : Component(create(parent, "tm-field"))
{
    if (!element_)
        return;
    applyCommon(*this, options.label, options.value, options.disabled, options.size);
    auto set = [this](const char* name, const std::string& value) {
        if (!value.empty())
            setAttribute(name, value);
    };
    set("placeholder", options.placeholder);
    set("supporting", options.supportingText);
    set("error", options.error);
    set("icon", options.leadingIcon);
    set("prefix", options.prefix);
    if (options.readOnly)
        setAttribute("readonly", "readonly");
    if (options.lines > 0)
        setAttribute("lines", std::to_string(options.lines));
}

std::string TextField::value() const
{
    return element_ ? detail::attribute(element_, "value") : std::string();
}

TextField& TextField::setValue(std::string_view value)
{
    setAttribute("value", value);
    return *this;
}

TextField& TextField::setError(std::string_view error)
{
    if (error.empty())
        removeAttribute("error");
    else
        setAttribute("error", error);
    return *this;
}

TextField& TextField::setSupportingText(std::string_view text)
{
    setAttribute("supporting", text);
    return *this;
}

TextField& TextField::setDisabled(bool disabled)
{
    if (element_)
        detail::setFlag(element_, "disabled", disabled);
    return *this;
}

TextField& TextField::onChange(std::function<void(const std::string&)> handler)
{
    if (element_ && handler)
        listen(element_, Rml::EventId::Change, [this_element = element_, handler = std::move(handler)](Rml::Event& event) {
            if (event.GetParameter<bool>("linebreak", false))
                return;
            handler(detail::attribute(this_element, "value"));
        });
    return *this;
}

TextField& TextField::onSubmit(std::function<void(const std::string&)> handler)
{
    if (element_ && handler)
        listen(element_, Rml::EventId::Change, [this_element = element_, handler = std::move(handler)](Rml::Event& event) {
            if (event.GetParameter<bool>("linebreak", false))
                handler(detail::attribute(this_element, "value"));
        });
    return *this;
}

Rml::Element* TextField::input() const
{
    detail::ElementField* field = element_ ? detail::asField(element_) : nullptr;
    return field ? field->input() : nullptr;
}

void TextField::focus()
{
    if (Rml::Element* field = input())
        tmui::focus(field);
    else
        setAttribute("autofocus", "true");
}

PasswordField::PasswordField(Rml::Element* parent, const PasswordFieldOptions& options)
    : TextField(create(parent, "tm-field"))
{
    if (!element_)
        return;
    setAttribute("type", "password");
    applyCommon(*this, options.label, options.value, options.disabled, options.size);
    if (!options.error.empty())
        setAttribute("error", options.error);
    if (options.showStrength)
        setAttribute("show-strength", "true");
}

PasswordField& PasswordField::onStrengthChange(std::function<void(bool strong)> handler)
{
    if (!element_ || !handler)
        return *this;
    auto last = std::make_shared<int>(-1);
    auto report = [handler, last](const std::string& value) {
        const int strong = passwordStrength(value) == PasswordStrength::Strong ? 1 : 0;
        if (strong != *last) {
            *last = strong;
            handler(strong == 1);
        }
    };
    report(value());
    onChange(report);
    return *this;
}

SearchField::SearchField(Rml::Element* parent, const SearchFieldOptions& options) : TextField(create(parent, "tm-field"))
{
    if (!element_)
        return;
    setAttribute("type", "search");
    applyCommon(*this, options.label, options.query, options.disabled, options.size);
    setAttribute("placeholder", options.placeholder);
    setLoading(options.loading);
}

SearchField& SearchField::setLoading(bool loading)
{
    if (element_)
        detail::setFlag(element_, "loading", loading);
    return *this;
}

Rml::Element* addFieldPair(Rml::Element* parent)
{
    return parent ? detail::addElement(parent, "div", "tm-field-pair") : nullptr;
}

} // namespace tmui
