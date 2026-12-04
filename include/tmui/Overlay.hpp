#pragma once

#include <RmlUi/Core/ObserverPtr.h>

#include <functional>
#include <string>
#include <string_view>

namespace Rml {
class Context;
class Element;
class ElementDocument;
} // namespace Rml

namespace tmui {

/** What closes an overlay besides close() */
enum class OutsideDismiss {
    None,
    /** Pressing outside the panel, like a menu (the press doesn't reach what's underneath) */
    Press,
    /** A whole click outside the panel, like a dialog, so a text selection dragged outside doesn't close it */
    Click,
};

struct OverlayOptions {
    /** Classes for the overlay's body, like "tm-dialog-layer" */
    std::string bodyClass;
    /** Dims everything behind with the theme's scrim */
    bool scrim = false;
    OutsideDismiss outside = OutsideDismiss::Press;
    bool closeOnEscape = true;
    /** Close when the window changes size, for popups anchored to something that may move */
    bool closeOnResize = false;
    /** After the user closed it: outside, Escape or resize. Not after close() */
    std::function<void()> onDismiss;
    /** After it closed, however that happened (runs after onDismiss) */
    std::function<void()> onClose;
};

/**
 * Something drawn over the whole window: a menu, a dropdown, a dialog. Each is its own RmlUi document on top of the
 * others, modal, so focus and Tab stay inside it and nothing underneath gets input until it closes. Its panel is the
 * element with the class tm-overlay-panel; clicks outside it and Escape close it as the options say, and focus goes
 * back to what had it before. The theme follows the context's (Theme::apply on the context), and the stylesheets of
 * the document it was opened from apply inside too, so an app's own styles work in its dialogs.
 *
 * Copies are handles to the same overlay; letting them go doesn't close it
 */
class Overlay {
public:
    Overlay() = default;

    /**
     * Opens an overlay whose body holds [bodyRml]. Put class="tm-overlay-panel" on the part that counts as inside.
     * Returns an empty handle if the RML doesn't parse
     */
    static Overlay open(Rml::Context* context, std::string_view bodyRml, OverlayOptions options = {});

    bool isOpen() const;
    void close();

    Rml::ElementDocument* document() const;
    /** The element with class tm-overlay-panel, or null */
    Rml::Element* panel() const;

private:
    explicit Overlay(Rml::ElementDocument* document);
    Rml::ObserverPtr<Rml::Element> document_;
};

/** Closes every open overlay in the context, top one first */
void closeOverlays(Rml::Context* context);

} // namespace tmui
