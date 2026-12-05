#pragma once

#include <functional>
#include <string>
#include <string_view>

namespace Rml {
class Context;
class Element;
} // namespace Rml

namespace tmui {

/** How long a snackbar stays (Compose's SnackbarDuration) */
enum class SnackbarDuration {
    /** Short without an action, long with one, so there's time to reach the button */
    Auto,
    /** 4 seconds */
    Short,
    /** 10 seconds */
    Long,
    /** Until dismissSnackbar() or its action is pressed */
    Indefinite,
};

struct SnackbarOptions {
    /** A button on the right, like "Undo" */
    std::string actionLabel;
    /** When the action is pressed; the snackbar closes first */
    std::function<void()> onAction;
    SnackbarDuration duration = SnackbarDuration::Auto;
    /** When it closed without its action being pressed: timed out or dismissed */
    std::function<void()> onDismiss;
};

/**
 * TmSnackbarHost: shows a short message in glass at the bottom of the window, over the app's documents. Messages
 * wait in a queue and show one at a time. Say what happened ("Ticket saved"), don't apologize.
 *
 *     tmui::showSnackbar(context, "Ticket deleted", {.actionLabel = "Undo", .onAction = [&] { restore(); }});
 *
 * The host is a document of its own, made the first time; it doesn't take the focus or block clicks around the message
 */
void showSnackbar(Rml::Context* context, std::string_view message, SnackbarOptions options = {});

/** Closes the snackbar on screen, if any (the next in the queue shows) */
void dismissSnackbar(Rml::Context* context);

/** Closes the snackbar on screen and drops the queue */
void clearSnackbars(Rml::Context* context);

/**
 * TmSnackbarContent: what a snackbar looks like, put in place, for previews and the gallery. In markup:
 * <div class="tm-snackbar tm-glass"><div class="tm-noise"/><p class="tm-snackbar-text">Saved</p><tm-button variant="ghost" size="small">Undo</tm-button></div>
 */
Rml::Element* addSnackbar(Rml::Element* parent, std::string_view message, std::string_view actionLabel = {},
    std::function<void()> onAction = {});

} // namespace tmui
