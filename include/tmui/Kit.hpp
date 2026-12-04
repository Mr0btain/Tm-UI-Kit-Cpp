#pragma once

#include <functional>
#include <string>
#include <string_view>

#include <RmlUi/Core/ID.h>

namespace Rml {
class Context;
class Element;
class ElementDocument;
class Event;
} // namespace Rml

namespace tmui {

/**
 * Starts RmlUi with the kit: the tm:// file interface, RmlUi itself, the kit's elements (tm-button, ...), the kit's
 * plugin and its fonts. Set RmlUi's system and render interfaces first (tmui::App does all of this for you).
 * Returns false and logs why if something's missing
 */
bool initialise();

/** Shuts RmlUi down. Close every context's documents first */
void shutdown();

/**
 * Calls [handler] when something with action="name" is clicked (or activated with Enter or Space) in any document of
 * the context, so markup can name what a button does: <tm-button action="save">Save</tm-button>.
 * Disabled elements don't fire. Replaces an earlier handler with the same name
 */
void onAction(Rml::Context* context, std::string_view name, std::function<void(Rml::Element&)> handler);

/**
 * Calls [handler] for an RmlUi event on [element] for as long as the element lives. The listener removes itself when
 * the element goes. Returns nothing to keep; for click, disabled elements (tm-disabled) don't fire
 */
void listen(Rml::Element* element, Rml::EventId event, std::function<void(Rml::Event&)> handler);

/** Shorthand for listen(element, Click, ...) */
void onClick(Rml::Element* element, std::function<void()> handler);

/**
 * Focuses [element] from code, showing the focus ring only if the user was last on the keyboard, the way browsers
 * treat script focus. Returns false if it can't take focus
 */
bool focus(Rml::Element* element);

/**
 * Whether the element or one of its parents is disabled (the tm-disabled class or a disabled attribute) or busy
 * (loading="true"), so clicks on it shouldn't do anything
 */
bool isDisabled(const Rml::Element* element);

/** Escapes text for use inside RML, so names like "Tom & Jerry <3" show as written */
std::string escapeRml(std::string_view text);

/**
 * Size class of a window: wide shows a nav rail beside the screen, compact a bottom bar (TmAppShell). The kit puts
 * tm-wide or tm-compact on every document's body
 */
enum class SizeClass { Compact, Wide };

/** Sets the size class classes on every document in the context, and on documents loaded later */
void setSizeClass(Rml::Context* context, SizeClass sizeClass);
SizeClass sizeClass(Rml::Context* context);

} // namespace tmui
