#include "tmui/components/Button.hpp"

#include "Elements.hpp"
#include "KitElement.hpp"
#include "tmui/Kit.hpp"

#include <RmlUi/Core.h>

namespace tmui {

namespace detail {

std::string iconSource(std::string_view icon)
{
    if (icon.find('/') != std::string_view::npos || icon.find('.') != std::string_view::npos)
        return std::string(icon);
    return "tm://icons/" + std::string(icon) + ".svg";
}

namespace {

/**
 * <tm-button> and <tm-icon-button>: a tint layer, then a spinner or the icon, the label, and a trailing icon.
 * Variant, size, disabled and loading are attributes the stylesheet reads (tm-components.rcss)
 */
class ElementButton final : public KitElement {
public:
    explicit ElementButton(const Rml::String& tag) : KitElement(tag) { SetClass("tm-clickable", true); }

protected:
    Names watched() const override
    {
        static constexpr const char* names[] = {"icon", "trailing-icon", "loading"};
        return names;
    }

    void build() override
    {
        generated("div", "tm-tint");
        if (flag(this, "loading"))
            addIcon(this, "spinner", "tm-gen tm-spinner", firstOwnChild());
        else if (const std::string icon = attribute(this, "icon"); !icon.empty())
            addIcon(this, icon, "tm-gen tm-icon", firstOwnChild());
        if (const std::string trailing = attribute(this, "trailing-icon"); !trailing.empty())
            addIcon(this, trailing, "tm-gen tm-gen-end tm-icon tm-trailing");
        SetClass("tm-has-trailing", !attribute(this, "trailing-icon").empty());
    }

    void OnAttributeChange(const Rml::ElementAttributes& changed) override
    {
        KitElement::OnAttributeChange(changed);
        if ((changed.count("disabled") || changed.count("loading")) && isDisabled(this) && IsPseudoClassSet("focus"))
            Blur();
    }
};

} // namespace

void registerButtons()
{
    static Rml::ElementInstancerGeneric<ElementButton> instancer;
    Rml::Factory::RegisterElementInstancer("tm-button", &instancer);
    Rml::Factory::RegisterElementInstancer("tm-icon-button", &instancer);
}

} // namespace detail

const char* toString(Variant variant)
{
    switch (variant) {
    case Variant::Secondary: return "secondary";
    case Variant::Ghost: return "ghost";
    case Variant::Danger: return "danger";
    default: return "primary";
    }
}

const char* toString(Size size)
{
    switch (size) {
    case Size::Small: return "small";
    case Size::Large: return "large";
    default: return "medium";
    }
}

Button::Button(Rml::Element* parent, std::string_view text, const ButtonOptions& options)
    : Component(create(parent, "tm-button"))
{
    if (!element_)
        return;
    setAttribute("variant", toString(options.variant));
    setAttribute("size", toString(options.size));
    if (!options.icon.empty())
        setAttribute("icon", options.icon);
    if (!options.trailingIcon.empty())
        setAttribute("trailing-icon", options.trailingIcon);
    if (!options.action.empty())
        setAttribute("action", options.action);
    setDisabled(options.disabled);
    setLoading(options.loading);
    setText(text);
}

Button& Button::onClick(std::function<void()> handler)
{
    tmui::onClick(element_, std::move(handler));
    return *this;
}

Button& Button::setText(std::string_view text)
{
    replaceText(text);
    return *this;
}

Button& Button::setDisabled(bool disabled)
{
    if (element_)
        detail::setFlag(element_, "disabled", disabled);
    return *this;
}

Button& Button::setLoading(bool loading)
{
    if (element_)
        detail::setFlag(element_, "loading", loading);
    return *this;
}

Button& Button::setVariant(Variant variant)
{
    setAttribute("variant", toString(variant));
    return *this;
}

Button& Button::setIcon(std::string_view icon)
{
    if (icon.empty())
        removeAttribute("icon");
    else
        setAttribute("icon", icon);
    return *this;
}

IconButton::IconButton(Rml::Element* parent, std::string_view icon, std::string_view label, const IconButtonOptions& options)
    : Component(create(parent, "tm-icon-button"))
{
    if (!element_)
        return;
    setAttribute("variant", toString(options.variant));
    setAttribute("size", toString(options.size));
    setAttribute("label", label);
    if (!options.action.empty())
        setAttribute("action", options.action);
    setDisabled(options.disabled);
    setAttribute("icon", icon);
}

IconButton& IconButton::onClick(std::function<void()> handler)
{
    tmui::onClick(element_, std::move(handler));
    return *this;
}

IconButton& IconButton::setDisabled(bool disabled)
{
    if (element_)
        detail::setFlag(element_, "disabled", disabled);
    return *this;
}

ButtonRow::ButtonRow(Rml::Element* parent, const ButtonRowOptions& options, std::function<void()> onConfirm,
    std::function<void()> onCancel)
{
    if (!parent)
        return;
    row = detail::addElement(parent, "div", "tm-button-row");
    cancel = Button(row, options.cancelText, {.variant = Variant::Ghost, .size = options.size});
    cancel.onClick(std::move(onCancel));
    confirm = Button(row, options.confirmText,
        {.variant = options.confirmVariant, .size = options.size, .disabled = !options.confirmEnabled, .loading = options.loading});
    confirm.onClick(std::move(onConfirm));
}

} // namespace tmui
