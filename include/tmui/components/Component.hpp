#pragma once

#include <string>
#include <string_view>

namespace Rml {
class Element;
}

namespace tmui {

/**
 * Base of the C++ wrappers: a handle to one kit element. Copies share the element; the document owns it, so a
 * wrapper never needs to outlive anything. Build one with new content (Badge(parent, "Ready")) or around an element
 * from markup (Badge(document->GetElementById("state")))
 */
class Component {
public:
    Component() = default;
    explicit Component(Rml::Element* element) : element_(element) {}

    Rml::Element* element() const { return element_; }
    explicit operator bool() const { return element_ != nullptr; }

    /** Sets an attribute, the same as in markup */
    void setAttribute(const char* name, std::string_view value);
    void removeAttribute(const char* name);

protected:
    /** Creates <tag> at the end of [parent], or nothing if there's no parent */
    static Rml::Element* create(Rml::Element* parent, const char* tag);
    /** Replaces everything but the generated children with [text] */
    void replaceText(std::string_view text);

    Rml::Element* element_ = nullptr;
};

/** Which of the palette's tones (TmTone): the color family of a badge, dot, notice or count */
enum class ToneName { Accent, Success, Warning, Danger, Neutral };
const char* toString(ToneName tone);

} // namespace tmui
