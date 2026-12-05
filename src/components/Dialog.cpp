#include "tmui/components/Dialog.hpp"

#include "KitElement.hpp"
#include "tmui/Kit.hpp"
#include "tmui/components/Inputs.hpp"

#include <RmlUi/Core.h>

#include <cctype>
#include <memory>

namespace tmui {

Dialog Dialog::open(Rml::Context* context, DialogOptions options)
{
    std::string rml = "<div class=\"tm-overlay-panel tm-dialog tm-glass\" style=\"max-width: " +
                      std::to_string(options.maxWidth) + "dp\"><div class=\"tm-noise\"/>"
                      "<div class=\"tm-dialog-scroll\"><div class=\"tm-dialog-header\">"
                      "<p class=\"tm-title\" id=\"tm-dialog-title\">" + escapeRml(options.title) + "</p>"
                      "<p class=\"tm-body tm-muted\" id=\"tm-dialog-description\"" +
                      (options.description.empty() ? " style=\"display: none\"" : "") + ">" +
                      escapeRml(options.description) + "</p>";
    rml += "</div><div class=\"tm-dialog-content\" id=\"tm-dialog-content\"/>"
           "<div class=\"tm-dialog-actions\" id=\"tm-dialog-actions\"/></div></div>";

    OverlayOptions overlayOptions;
    overlayOptions.bodyClass = "tm-dialog-layer";
    overlayOptions.scrim = true;
    overlayOptions.outside = options.dismissOnOutsideClick ? OutsideDismiss::Click : OutsideDismiss::None;
    overlayOptions.onDismiss = std::move(options.onDismiss);
    return Dialog(Overlay::open(context, rml, std::move(overlayOptions)));
}

Rml::Element* Dialog::find(const char* id) const
{
    Rml::ElementDocument* document = overlay_.document();
    return document ? document->GetElementById(id) : nullptr;
}

Rml::Element* Dialog::content() const { return find("tm-dialog-content"); }

Rml::Element* Dialog::actions() const { return find("tm-dialog-actions"); }

Button Dialog::addAction(std::string_view text, const ButtonOptions& options, std::function<void()> onClick)
{
    Button button(actions(), text, options);
    button.onClick(std::move(onClick));
    return button;
}

void Dialog::setTitle(std::string_view title)
{
    if (Rml::Element* element = find("tm-dialog-title"))
        element->SetInnerRML(escapeRml(title));
}

void Dialog::setDescription(std::string_view description)
{
    Rml::Element* element = find("tm-dialog-description");
    if (!element)
        return;
    element->SetInnerRML(escapeRml(description));
    if (description.empty())
        element->SetProperty("display", "none");
    else
        element->RemoveProperty("display");
}

Dialog confirm(Rml::Context* context, const ConfirmOptions& options, std::function<void()> onConfirm)
{
    Dialog dialog = Dialog::open(context, {.title = options.title, .description = options.message, .onDismiss = options.onCancel});
    dialog.addAction(options.cancelText, {.variant = Variant::Ghost}, [dialog, onCancel = options.onCancel]() mutable {
        dialog.close();
        if (onCancel)
            onCancel();
    });
    dialog.addAction(options.confirmText, {.variant = options.destructive ? Variant::Danger : Variant::Primary},
        [dialog, onConfirm = std::move(onConfirm)]() mutable {
            dialog.close();
            if (onConfirm)
                onConfirm();
        });
    return dialog;
}

ConfirmDeleteText confirmDeleteText(const ConfirmDeleteOptions& options, int step)
{
    std::string name = options.itemName;
    for (char& c : name)
        c = char(std::tolower(static_cast<unsigned char>(c)));
    const bool lastStep = !options.twoStep || step > 0;
    ConfirmDeleteText text;
    text.title = step == 0 ? "Delete this " + name + "?" : "Delete it for good?";
    text.message = step == 0 ? "This can't be undone."
                             : "Everything attached to this " + name + " goes with it, and it can't be brought back.";
    if (lastStep && !options.note.empty())
        text.message += " " + options.note;
    text.confirmText = options.twoStep && step == 0 ? "Continue" : "Delete " + name;
    return text;
}

Dialog confirmDelete(Rml::Context* context, ConfirmDeleteOptions options, std::function<void()> onConfirm)
{
    const ConfirmDeleteText first = confirmDeleteText(options, 0);
    Dialog dialog = Dialog::open(context, {.title = first.title, .description = first.message, .onDismiss = options.onCancel});
    dialog.addAction("Cancel", {.variant = Variant::Ghost}, [dialog, onCancel = options.onCancel]() mutable {
        dialog.close();
        if (onCancel)
            onCancel();
    });
    auto confirmButton = std::make_shared<Button>();
    auto step = std::make_shared<int>(0);
    *confirmButton = dialog.addAction(first.confirmText, {.variant = Variant::Danger},
        [dialog, confirmButton, step, options, onConfirm = std::move(onConfirm)]() mutable {
            if (options.twoStep && *step == 0) {
                *step = 1;
                const ConfirmDeleteText second = confirmDeleteText(options, 1);
                dialog.setTitle(second.title);
                dialog.setDescription(second.message);
                confirmButton->setText(second.confirmText);
                return;
            }
            dialog.close();
            if (onConfirm)
                onConfirm();
        });
    return dialog;
}

Dialog editText(Rml::Context* context, TextEditOptions options, std::function<bool(const std::string&)> onConfirm)
{
    Dialog dialog = Dialog::open(context, {.title = options.label, .onDismiss = options.onCancel});
    TextField field(dialog.content(), {.placeholder = options.placeholder, .supportingText = options.hint, .value = options.value});
    auto save = [dialog, field, hint = options.hint, onConfirm = std::move(onConfirm)]() mutable {
        if (!onConfirm || onConfirm(field.value())) {
            dialog.close();
            return;
        }
        field.setError(hint.empty() ? "That value can't be used" : hint);
    };
    field.onSubmit([save](const std::string&) mutable { save(); });
    dialog.addAction("Cancel", {.variant = Variant::Ghost}, [dialog, onCancel = options.onCancel]() mutable {
        dialog.close();
        if (onCancel)
            onCancel();
    });
    dialog.addAction("Save", {}, save);
    field.focus();
    return dialog;
}

FullScreenDialog FullScreenDialog::open(Rml::Context* context, FullScreenDialogOptions options)
{
    const std::string rml = "<div class=\"tm-overlay-panel tm-fullscreen tm-glass\"><div class=\"tm-noise\"/>"
                            "<div class=\"tm-fullscreen-content\" id=\"tm-fullscreen-content\"/>"
                            "<tm-icon-button class=\"tm-fullscreen-close\" icon=\"x\" label=\"Close (Esc)\" "
                            "variant=\"secondary\"/></div>";
    auto onDismiss = std::make_shared<std::function<void()>>(std::move(options.onDismiss));
    OverlayOptions overlayOptions;
    overlayOptions.bodyClass = "tm-fullscreen-layer";
    overlayOptions.scrim = true;
    overlayOptions.outside = OutsideDismiss::Click;
    // Handled below, after onKey has had the key
    overlayOptions.closeOnEscape = false;
    overlayOptions.onDismiss = [onDismiss] {
        if (*onDismiss)
            (*onDismiss)();
    };
    FullScreenDialog dialog(Overlay::open(context, rml, std::move(overlayOptions)));
    Rml::ElementDocument* document = dialog.overlay_.document();
    if (!document)
        return dialog;

    auto dismiss = [dialog, onDismiss]() mutable {
        if (!dialog.isOpen())
            return;
        dialog.close();
        if (*onDismiss)
            (*onDismiss)();
    };
    listen(document, Rml::EventId::Keydown, [dismiss, onKey = std::move(options.onKey)](Rml::Event& event) mutable {
        if (onKey && onKey(event)) {
            event.StopPropagation();
            return;
        }
        if (event.GetParameter<int>("key_identifier", 0) == Rml::Input::KI_ESCAPE) {
            event.StopPropagation();
            dismiss();
        }
    });
    Rml::ElementList buttons;
    document->GetElementsByClassName(buttons, "tm-fullscreen-close");
    if (!buttons.empty())
        onClick(buttons.front(), dismiss);
    return dialog;
}

Rml::Element* FullScreenDialog::content() const
{
    Rml::ElementDocument* document = overlay_.document();
    return document ? document->GetElementById("tm-fullscreen-content") : nullptr;
}

} // namespace tmui
