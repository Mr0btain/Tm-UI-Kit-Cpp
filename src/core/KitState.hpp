#pragma once

// What the kit keeps for each RmlUi context. Internal

#include "tmui/Kit.hpp"
#include "tmui/Theme.hpp"

#include <functional>
#include <optional>
#include <string>
#include <unordered_map>

namespace Rml {
class Context;
class ElementDocument;
} // namespace Rml

namespace tmui::detail {

struct ContextState {
    // The theme last applied to the whole context; documents loaded later get it too
    std::optional<Theme> theme;
    SizeClass sizeClass = SizeClass::Wide;
    // The last input was a key (true) or a mouse button or touch (false); decides :focus-visible
    bool keyboardInput = false;
    std::unordered_map<std::string, std::function<void(Rml::Element&)>> actions;
};

/** The state for a context, created on first use and dropped with the context */
ContextState& stateOf(Rml::Context* context);

/** Applies the context's theme and size class to a document, for documents loaded after the theme was applied */
void prepareDocument(Rml::ElementDocument* document);

} // namespace tmui::detail
