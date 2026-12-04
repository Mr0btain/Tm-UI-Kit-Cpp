#pragma once

#include <functional>

namespace Rml {
class Element;
}

namespace tmui {

/** TmSurfaceLevel: how far a solid surface sits from the background */
enum class SurfaceLevel {
    /** Cards and panels on the background */
    Base,
    /** Things on a card, like menus or a row being hovered */
    Raised,
    /** Wells inside a card, like input fills */
    Sunken,
};

struct SurfaceOptions {
    SurfaceLevel level = SurfaceLevel::Base;
    bool border = true;
    /** Makes the whole surface clickable, with the kit's hover tint and focus ring */
    std::function<void()> onClick;
};

/**
 * TmSurface: an opaque surface for cards, panels and list rows, so text stays sharp. Returns the new <div>; put the
 * content in it. In markup: <div class="tm-surface tm-raised">, plus tm-clickable and a first child
 * <div class="tm-tint"/> to make it clickable
 */
Rml::Element* addSurface(Rml::Element* parent, const SurfaceOptions& options = {});

/**
 * TmGlassSurface: smoked glass for things that float over content. It blurs what's drawn under it; with reduce
 * transparency it's a raised solid surface. In markup: <div class="tm-glass"><div class="tm-noise"/>...</div>
 */
Rml::Element* addGlass(Rml::Element* parent, bool border = true);

/** TmDivider: one line between things, sideways unless [vertical]. <div class="tm-divider"/> */
Rml::Element* addDivider(Rml::Element* parent, bool vertical = false);

} // namespace tmui
