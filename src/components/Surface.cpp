#include "tmui/components/Surface.hpp"

#include "KitElement.hpp"
#include "tmui/Kit.hpp"

namespace tmui {

Rml::Element* addSurface(Rml::Element* parent, const SurfaceOptions& options)
{
    if (!parent)
        return nullptr;
    std::string classes = "tm-surface";
    if (options.level == SurfaceLevel::Raised)
        classes += " tm-raised";
    else if (options.level == SurfaceLevel::Sunken)
        classes += " tm-sunken";
    if (!options.border)
        classes += " tm-borderless";
    if (options.onClick)
        classes += " tm-clickable";
    Rml::Element* surface = detail::addElement(parent, "div", classes);
    if (options.onClick) {
        detail::addElement(surface, "div", "tm-tint");
        onClick(surface, options.onClick);
    }
    return surface;
}

Rml::Element* addGlass(Rml::Element* parent, bool border)
{
    if (!parent)
        return nullptr;
    Rml::Element* glass = detail::addElement(parent, "div", border ? "tm-glass" : "tm-glass tm-borderless");
    detail::addElement(glass, "div", "tm-noise");
    return glass;
}

Rml::Element* addDivider(Rml::Element* parent, bool vertical)
{
    return parent ? detail::addElement(parent, "div", vertical ? "tm-divider tm-vertical" : "tm-divider") : nullptr;
}

} // namespace tmui
