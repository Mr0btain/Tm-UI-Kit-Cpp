#include "tmui/components/Component.hpp"

#include "KitElement.hpp"

#include <RmlUi/Core.h>

namespace tmui {

void Component::setAttribute(const char* name, std::string_view value)
{
    if (element_)
        element_->SetAttribute(name, Rml::String(value));
}

void Component::removeAttribute(const char* name)
{
    if (element_)
        element_->RemoveAttribute(name);
}

Rml::Element* Component::create(Rml::Element* parent, const char* tag)
{
    return parent ? detail::addElement(parent, tag) : nullptr;
}

void Component::replaceText(std::string_view text)
{
    if (!element_)
        return;
    for (int i = element_->GetNumChildren() - 1; i >= 0; --i) {
        Rml::Element* child = element_->GetChild(i);
        if (!child->IsClassSet("tm-gen"))
            element_->RemoveChild(child);
    }
    // Before anything generated to go after the text, like a trailing icon
    Rml::Element* before = nullptr;
    for (int i = 0; i < element_->GetNumChildren() && !before; ++i)
        if (element_->GetChild(i)->IsClassSet("tm-gen-end"))
            before = element_->GetChild(i);
    detail::addText(element_, text, before);
}

const char* toString(ToneName tone)
{
    switch (tone) {
    case ToneName::Success: return "success";
    case ToneName::Warning: return "warning";
    case ToneName::Danger: return "danger";
    case ToneName::Neutral: return "neutral";
    default: return "accent";
    }
}

} // namespace tmui
