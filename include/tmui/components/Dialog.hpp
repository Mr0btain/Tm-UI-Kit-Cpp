#pragma once

#include "tmui/Overlay.hpp"
#include "tmui/components/Button.hpp"

#include <functional>
#include <string>

namespace Rml {
class Context;
class Element;
} // namespace Rml

namespace tmui {

struct DialogOptions {
    std::string title;
    std::string description;
    float maxWidth = 480.f;
    /** Turn off for forms that would lose typed text */
    bool dismissOnOutsideClick = true;
    /** After it closed by Escape or an outside click; not after close() */
    std::function<void()> onDismiss;
};

/**
 * TmDialog: a glass dialog over a scrim with a title, optional description, content and an action row. It's modal:
 * Tab stays inside, Escape and (unless turned off) a click on the scrim close it, and focus goes back to where it was.
 *
 *     auto dialog = tmui::Dialog::open(context, {.title = "Rename ticket"});
 *     dialog.content()->SetInnerRML("<input type='text' class='tm-field'/>");
 *     dialog.addAction("Cancel", {.variant = tmui::Variant::Secondary}, [dialog]() mutable { dialog.close(); });
 */
class Dialog {
public:
    Dialog() = default;
    static Dialog open(Rml::Context* context, DialogOptions options);

    /** Where the dialog's own content goes, between the description and the actions */
    Rml::Element* content() const;
    /** The action row, right aligned. addAction fills it */
    Rml::Element* actions() const;
    /** Adds a button to the action row; cancel first, then the main action, like TmButtonRow */
    Button addAction(std::string_view text, const ButtonOptions& options, std::function<void()> onClick);

    bool isOpen() const { return overlay_.isOpen(); }
    void close() { overlay_.close(); }
    const Overlay& overlay() const { return overlay_; }

private:
    explicit Dialog(Overlay overlay) : overlay_(std::move(overlay)) {}
    Rml::Element* find(const char* id) const;
    Overlay overlay_;
};

struct ConfirmOptions {
    std::string title;
    std::string message;
    std::string confirmText = "OK";
    std::string cancelText = "Cancel";
    /** Danger color for the confirm button, for deleting */
    bool destructive = false;
};

/** TmConfirmDialog: asks before doing something. [onConfirm] runs after it closes; cancelling just closes it */
Dialog confirm(Rml::Context* context, const ConfirmOptions& options, std::function<void()> onConfirm);

} // namespace tmui
