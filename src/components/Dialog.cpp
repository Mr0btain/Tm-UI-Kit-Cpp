#include "tmui/components/Dialog.hpp"

#include "tmui/Kit.hpp"

#include <RmlUi/Core.h>

namespace tmui {

Dialog Dialog::open(Rml::Context* context, DialogOptions options)
{
    std::string rml = "<div class=\"tm-overlay-panel tm-dialog tm-glass\" style=\"max-width: " +
                      std::to_string(options.maxWidth) + "dp\"><div class=\"tm-noise\"/>"
                      "<div class=\"tm-dialog-scroll\"><div class=\"tm-dialog-header\">"
                      "<p class=\"tm-title\">" + escapeRml(options.title) + "</p>";
    if (!options.description.empty())
        rml += "<p class=\"tm-body tm-muted\">" + escapeRml(options.description) + "</p>";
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

Dialog confirm(Rml::Context* context, const ConfirmOptions& options, std::function<void()> onConfirm)
{
    Dialog dialog = Dialog::open(context, {.title = options.title, .description = options.message});
    dialog.addAction(options.cancelText, {.variant = Variant::Secondary}, [dialog]() mutable { dialog.close(); });
    dialog.addAction(options.confirmText, {.variant = options.destructive ? Variant::Danger : Variant::Primary},
        [dialog, onConfirm = std::move(onConfirm)]() mutable {
            dialog.close();
            if (onConfirm)
                onConfirm();
        });
    return dialog;
}

} // namespace tmui
