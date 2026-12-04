#include "tmui/components/Button.hpp"

#include "Elements.hpp"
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
 * <tm-button>: a tint layer, an optional icon, then the label. Variant, size and disabled are attributes the
 * stylesheet reads (tm-components.rcss); this element only keeps the tint and icon children in place
 */
class ElementButton final : public Rml::Element {
public:
    explicit ElementButton(const Rml::String& tag) : Rml::Element(tag)
    {
        SetClass("tm-clickable", true);
        Rml::ElementPtr tint = Rml::Factory::InstanceElement(this, "div", "div", Rml::XMLAttributes());
        tint->SetClass("tm-tint", true);
        AppendChild(std::move(tint));
    }

protected:
    void OnAttributeChange(const Rml::ElementAttributes& changed) override
    {
        Rml::Element::OnAttributeChange(changed);
        if (changed.count("icon"))
            updateIcon(GetAttribute<Rml::String>("icon", ""));
        if (changed.count("disabled") && HasAttribute("disabled") && IsPseudoClassSet("focus"))
            Blur();
    }

private:
    void updateIcon(const std::string& icon)
    {
        if (icon.empty()) {
            if (icon_)
                RemoveChild(icon_);
            icon_ = nullptr;
            return;
        }
        if (!icon_) {
            Rml::ElementPtr svg = Rml::Factory::InstanceElement(this, "svg", "svg", Rml::XMLAttributes());
            svg->SetClass("tm-icon", true);
            Rml::Element* afterTint = GetNumChildren() > 1 ? GetChild(1) : nullptr;
            icon_ = afterTint ? InsertBefore(std::move(svg), afterTint) : AppendChild(std::move(svg));
        }
        icon_->SetAttribute("src", iconSource(icon));
    }

    Rml::Element* icon_ = nullptr;
};

} // namespace

void registerButton()
{
    static Rml::ElementInstancerGeneric<ElementButton> instancer;
    Rml::Factory::RegisterElementInstancer("tm-button", &instancer);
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
{
    if (!parent || !parent->GetOwnerDocument())
        return;
    Rml::ElementPtr element = parent->GetOwnerDocument()->CreateElement("tm-button");
    element->SetAttribute("variant", Rml::String(toString(options.variant)));
    element->SetAttribute("size", Rml::String(toString(options.size)));
    if (!options.icon.empty())
        element->SetAttribute("icon", options.icon);
    if (options.disabled)
        element->SetAttribute("disabled", Rml::String());
    if (!options.action.empty())
        element->SetAttribute("action", options.action);
    element_ = parent->AppendChild(std::move(element));
    setText(text);
}

Button& Button::onClick(std::function<void()> handler)
{
    tmui::onClick(element_, std::move(handler));
    return *this;
}

Button& Button::setText(std::string_view text)
{
    if (!element_)
        return *this;
    // Keep the tint and icon, replace the rest
    for (int i = element_->GetNumChildren() - 1; i >= 0; --i) {
        Rml::Element* child = element_->GetChild(i);
        if (!child->IsClassSet("tm-tint") && !child->IsClassSet("tm-icon"))
            element_->RemoveChild(child);
    }
    Rml::ElementPtr label = element_->GetOwnerDocument()->CreateElement("span");
    label->SetClass("tm-button-label", true);
    label->AppendChild(element_->GetOwnerDocument()->CreateTextNode(Rml::String(text)));
    element_->AppendChild(std::move(label));
    return *this;
}

Button& Button::setDisabled(bool disabled)
{
    if (!element_)
        return *this;
    if (disabled)
        element_->SetAttribute("disabled", Rml::String());
    else
        element_->RemoveAttribute("disabled");
    return *this;
}

Button& Button::setVariant(Variant variant)
{
    if (element_)
        element_->SetAttribute("variant", Rml::String(toString(variant)));
    return *this;
}

Button& Button::setIcon(std::string_view icon)
{
    if (!element_)
        return *this;
    if (icon.empty())
        element_->RemoveAttribute("icon");
    else
        element_->SetAttribute("icon", Rml::String(icon));
    return *this;
}

} // namespace tmui
