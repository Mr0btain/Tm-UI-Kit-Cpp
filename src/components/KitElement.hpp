#pragma once

// Base for the kit's custom elements, and helpers for building element trees from C++. Internal

#include <RmlUi/Core/Element.h>
#include <RmlUi/Core/Traits.h>

#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace tmui::detail {

/** Creates <tag class="classes"> inside [parent], before [before] (or at the end). Works before the parent is in a document */
Rml::Element* addElement(Rml::Element* parent, const char* tag, std::string_view classes = {}, Rml::Element* before = nullptr);

/** Adds a text node */
Rml::Element* addText(Rml::Element* parent, std::string_view text, Rml::Element* before = nullptr);

/** Adds an <svg> icon: a kit icon name ("check") or any SVG path */
Rml::Element* addIcon(Rml::Element* parent, std::string_view icon, std::string_view classes = "tm-icon", Rml::Element* before = nullptr);

/** An attribute as text, or [fallback] if it isn't set */
std::string attribute(const Rml::Element* element, const char* name, std::string_view fallback = {});

/** A yes/no attribute: set and not "false" */
bool flag(const Rml::Element* element, const char* name);

/** Sets or removes a yes/no attribute */
void setFlag(Rml::Element* element, const char* name, bool on);

/**
 * A kit element whose look comes from its attributes. It builds extra children (marked tm-gen) in build(), and builds
 * them again on the next update after one of the attributes it watches changes. Children from markup or code are left alone; the
 * generated ones go before them unless build() puts them elsewhere
 */
class KitElement : public Rml::Element {
public:
    RMLUI_RTTI_DeclareWithParent(KitElement, Rml::Element)

    explicit KitElement(const Rml::String& tag);

protected:
    using Names = std::span<const char* const>;
    /** The attributes that change what build() makes. Return a static array: the span must outlive the call */
    virtual Names watched() const = 0;
    /** Adds the generated children, with generated() */
    virtual void build() = 0;
    /**
     * Brings what build() made up to date with the other attributes, without building it again (so an input inside
     * keeps its text and focus). Runs after each build and when any attribute but class, style or id changes
     */
    virtual void sync() {}
    bool isBuilt() const { return built_; }
    bool isBuilding() const { return building_; }
    /** Builds again on the next update, like a watched attribute changing (for changes in the element's own children) */
    void requestRebuild() { dirty_ = true; }

    /** Creates a generated child; [atEnd] puts it after the element's own children (marked tm-gen-end) */
    Rml::Element* generated(const char* tag, std::string_view classes, bool atEnd = false);
    /** The first child that isn't generated, where generated children go before */
    Rml::Element* firstOwnChild() const;
    /**
     * Makes [container] (a generated element) the slot called [name]: the element's own children with slot="name" move
     * into it, now and on each update after. They move back out before the next build, so they're never lost
     */
    void fillSlot(Rml::Element* container, const char* name);
    /** Whether any own child has slot="name" (call in build(), before fillSlot) */
    bool hasSlotted(const char* name) const;

    void rebuild();
    void OnAttributeChange(const Rml::ElementAttributes& changed) override;
    /** Builds when a watched attribute changed, and once at the start */
    void OnUpdate() override;

private:
    void moveSlotted();
    void unslot();
    std::vector<std::pair<Rml::Element*, std::string>> slots_;

    bool building_ = false;
    bool syncing_ = false;
    bool dirty_ = true;
    bool built_ = false;
};

} // namespace tmui::detail
