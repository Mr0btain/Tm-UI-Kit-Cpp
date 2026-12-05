#pragma once

#include "tmui/Overlay.hpp"
#include "tmui/components/Button.hpp"

#include <functional>
#include <string>
#include <string_view>

namespace Rml {
class Context;
class Element;
class Event;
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

    void setTitle(std::string_view title);
    /** Sets the text under the title; empty hides it */
    void setDescription(std::string_view description);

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
    /** After it closed without confirming: Cancel, Escape or a click outside */
    std::function<void()> onCancel;
};

/** TmConfirmDialog: asks before doing something. [onConfirm] runs after it closes; cancelling just closes it */
Dialog confirm(Rml::Context* context, const ConfirmOptions& options, std::function<void()> onConfirm);

struct ConfirmDeleteOptions {
    /** What's being deleted, like "Ticket" */
    std::string itemName;
    /** Asks a second time, for things that take a lot with them, like a customer's tickets */
    bool twoStep = false;
    /** Said on the last step, like what's kept rather than deleted */
    std::string note;
    /** After it closed without deleting */
    std::function<void()> onCancel;
};

/** The words of one step of TmConfirmDeleteDialog: the first (0) or the second (1) */
struct ConfirmDeleteText {
    std::string title;
    std::string message;
    std::string confirmText;
};
ConfirmDeleteText confirmDeleteText(const ConfirmDeleteOptions& options, int step);

/**
 * TmConfirmDeleteDialog: asks before deleting something ("Delete this ticket?"), and with twoStep asks again before
 * [onConfirm] runs
 */
Dialog confirmDelete(Rml::Context* context, ConfirmDeleteOptions options, std::function<void()> onConfirm);

struct TextEditOptions {
    /** The dialog's title, naming the value, like "Name" */
    std::string label;
    std::string value;
    /** Shown under the field, and in place of the general message when a value is turned down */
    std::string hint;
    std::string placeholder;
    /** After it closed without saving */
    std::function<void()> onCancel;
};

/**
 * TmTextEditDialog: changes one text value, like a setting. [onConfirm] gets the new value (from Save or Enter) and
 * returns false to keep the dialog open and mark the value as wrong
 */
Dialog editText(Rml::Context* context, TextEditOptions options, std::function<bool(const std::string&)> onConfirm);

struct FullScreenDialogOptions {
    /** After it closed from the X, Escape or a click around it */
    std::function<void()> onDismiss;
    /** Gets key presses first (Escape is handled after); return true when it used one */
    std::function<bool(Rml::Event&)> onKey;
};

/**
 * TmFullScreenDialog: a glass sheet filling most of the window, for looking at photos. Closes from the X in its
 * corner, Escape, or a click around it
 */
class FullScreenDialog {
public:
    FullScreenDialog() = default;
    static FullScreenDialog open(Rml::Context* context, FullScreenDialogOptions options = {});

    /** Where the content goes; it fills the sheet */
    Rml::Element* content() const;
    bool isOpen() const { return overlay_.isOpen(); }
    void close() { overlay_.close(); }
    const Overlay& overlay() const { return overlay_; }

private:
    explicit FullScreenDialog(Overlay overlay) : overlay_(std::move(overlay)) {}
    Overlay overlay_;
};

} // namespace tmui
