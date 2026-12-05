#include "KitElement.hpp"

#include "Elements.hpp"

#include <RmlUi/Core.h>

#include <functional>

namespace tmui::detail {

Rml::Element* addElement(Rml::Element* parent, const char* tag, std::string_view classes, Rml::Element* before)
{
    Rml::ElementPtr element = Rml::Factory::InstanceElement(parent, tag, tag, Rml::XMLAttributes());
    if (!element)
        return nullptr;
    if (!classes.empty())
        element->SetClassNames(Rml::String(classes));
    return before ? parent->InsertBefore(std::move(element), before) : parent->AppendChild(std::move(element));
}

Rml::Element* addText(Rml::Element* parent, std::string_view text, Rml::Element* before)
{
    Rml::ElementPtr element = Rml::Factory::InstanceElement(parent, "#text", "#text", Rml::XMLAttributes());
    auto* textElement = rmlui_dynamic_cast<Rml::ElementText*>(element.get());
    if (!textElement)
        return nullptr;
    textElement->SetText(Rml::String(text));
    return before ? parent->InsertBefore(std::move(element), before) : parent->AppendChild(std::move(element));
}

Rml::Element* addIcon(Rml::Element* parent, std::string_view icon, std::string_view classes, Rml::Element* before)
{
    Rml::Element* svg = addElement(parent, "svg", classes, before);
    if (svg)
        svg->SetAttribute("src", iconSource(icon));
    return svg;
}

std::string attribute(const Rml::Element* element, const char* name, std::string_view fallback)
{
    const Rml::Variant* value = element->GetAttribute(name);
    return value ? value->Get<Rml::String>() : std::string(fallback);
}

bool flag(const Rml::Element* element, const char* name)
{
    const Rml::Variant* value = element->GetAttribute(name);
    return value && value->Get<Rml::String>() != "false";
}

void setFlag(Rml::Element* element, const char* name, bool on)
{
    if (on)
        element->SetAttribute(name, Rml::String(name));
    else
        element->RemoveAttribute(name);
}

RMLUI_RTTI_Define(KitElement)

KitElement::KitElement(const Rml::String& tag) : Rml::Element(tag) {}

Rml::Element* KitElement::firstOwnChild() const
{
    for (int i = 0; i < GetNumChildren(); ++i)
        if (!GetChild(i)->IsClassSet("tm-gen"))
            return GetChild(i);
    return nullptr;
}

Rml::Element* KitElement::generated(const char* tag, std::string_view classes, bool atEnd)
{
    std::string all = atEnd ? "tm-gen tm-gen-end" : "tm-gen";
    if (!classes.empty())
        all += " " + std::string(classes);
    return addElement(this, tag, all, atEnd ? nullptr : firstOwnChild());
}

bool KitElement::hasSlotted(const char* name) const
{
    for (int i = 0; i < GetNumChildren(); ++i)
        if (attribute(GetChild(i), "slot") == name)
            return true;
    return false;
}

void KitElement::fillSlot(Rml::Element* container, const char* name)
{
    if (!container)
        return;
    slots_.emplace_back(container, name);
}

void KitElement::moveSlotted()
{
    if (slots_.empty())
        return;
    const bool wasBuilding = building_;
    building_ = true;
    for (int i = 0; i < GetNumChildren();) {
        Rml::Element* child = GetChild(i);
        Rml::Element* target = nullptr;
        if (!child->IsClassSet("tm-gen"))
            if (const Rml::Variant* slot = child->GetAttribute("slot"))
                for (const auto& [container, name] : slots_)
                    if (name == slot->Get<Rml::String>())
                        target = container;
        if (target)
            target->AppendChild(RemoveChild(child));
        else
            ++i;
    }
    building_ = wasBuilding;
}

void KitElement::unslot()
{
    // Back to the element, in order, so the next build finds them as its own children again. They may have moved on
    // into a slot of a kit element inside the container, so look below it too; generated ones stay where they are
    std::vector<Rml::Element*> found;
    std::function<void(Rml::Element*)> collect = [&](Rml::Element* parent) {
        for (int i = 0; i < parent->GetNumChildren(); ++i) {
            Rml::Element* child = parent->GetChild(i);
            if (child->GetAttribute("slot") && !child->IsClassSet("tm-gen"))
                found.push_back(child);
            else
                collect(child);
        }
    };
    for (const auto& [container, name] : slots_)
        collect(container);
    for (Rml::Element* child : found)
        AppendChild(child->GetParentNode()->RemoveChild(child));
    slots_.clear();
}

void KitElement::rebuild()
{
    building_ = true;
    unslot();
    for (int i = GetNumChildren() - 1; i >= 0; --i)
        if (GetChild(i)->IsClassSet("tm-gen"))
            RemoveChild(GetChild(i));
    build();
    moveSlotted();
    building_ = false;
    dirty_ = false;
    built_ = true;
    syncing_ = true;
    sync();
    syncing_ = false;
}

void KitElement::OnUpdate()
{
    Rml::Element::OnUpdate();
    if (dirty_)
        rebuild();
    else if (!slots_.empty())
        moveSlotted(); // children added since, with a slot= of their own
}

void KitElement::OnAttributeChange(const Rml::ElementAttributes& changed)
{
    Rml::Element::OnAttributeChange(changed);
    if (building_)
        return;
    // Built on the next update, once the element's own children are in (markup adds them after the attributes)
    for (const char* name : watched()) {
        if (changed.count(name)) {
            dirty_ = true;
            return;
        }
    }
    if (!built_ || dirty_ || syncing_)
        return;
    bool relevant = false;
    for (const auto& [name, value] : changed)
        if (name != "class" && name != "style" && name != "id")
            relevant = true;
    if (relevant) {
        syncing_ = true;
        sync();
        syncing_ = false;
    }
}

} // namespace tmui::detail
