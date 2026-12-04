#include "KitState.hpp"

#include "tmui/Resources.hpp"
#include "tmui/Theme.hpp"

#include "../components/Elements.hpp"
#include "../components/KitElement.hpp"

#include <RmlUi/Core.h>

#include <map>
#include <memory>

namespace tmui {

namespace detail {

namespace {

std::map<Rml::Context*, std::unique_ptr<ContextState>>& states()
{
    static std::map<Rml::Context*, std::unique_ptr<ContextState>> instance;
    return instance;
}

void setSizeClassOn(Rml::ElementDocument* document, SizeClass sizeClass)
{
    document->SetClass("tm-wide", sizeClass == SizeClass::Wide);
    document->SetClass("tm-compact", sizeClass == SizeClass::Compact);
}

/**
 * Listens to every document the kit sees:
 * - keydown and mousedown (capture; a touch arrives as mousedown) remember how the user is driving the UI, for
 *   tmui::focus. RmlUi sets :focus-visible itself for Tab and arrow navigation; a press on the focused element
 *   clears it, like Interaction.kt's ring (clicking focuses on desktop, but doesn't show the ring);
 * - click (bubble) runs action="name" handlers
 */
class DocumentListener final : public Rml::EventListener {
public:
    void ProcessEvent(Rml::Event& event) override
    {
        Rml::Element* target = event.GetTargetElement();
        Rml::Context* context = target ? target->GetContext() : nullptr;
        if (!context)
            return;
        ContextState& state = stateOf(context);

        switch (event.GetId()) {
        case Rml::EventId::Keydown:
            state.keyboardInput = true;
            break;
        case Rml::EventId::Mousedown: // touch arrives as mousedown too
            state.keyboardInput = false;
            // RmlUi focuses before it sends mousedown, so the element just focused may still have the ring
            if (Rml::Element* focused = context->GetFocusElement()) {
                focused->SetPseudoClass("focus-visible", false);
                focusControl(focused);
            }
            break;
        case Rml::EventId::Click:
            runAction(state, target);
            break;
        default:
            break;
        }
    }

    // One listener for every document; never deleted (documents remove it as they go)
    void OnDetach(Rml::Element*) override {}

private:
    /**
     * RmlUi focuses the exact element pressed, like a switch's thumb or a label's text. Move focus to the control
     * around it (the nearest element Tab can reach), so Enter and Space work on it next
     */
    static void focusControl(Rml::Element* focused)
    {
        const Rml::String& tag = focused->GetTagName();
        if (tag == "input" || tag == "textarea" || tag == "select" ||
            focused->GetComputedValues().tab_index() == Rml::Style::TabIndex::Auto)
            return;
        for (Rml::Element* e = focused->GetParentNode(); e && e != focused->GetOwnerDocument(); e = e->GetParentNode()) {
            if (e->GetComputedValues().tab_index() == Rml::Style::TabIndex::Auto) {
                e->Focus(false);
                e->SetPseudoClass("focus-visible", false);
                return;
            }
        }
    }

    static void runAction(ContextState& state, Rml::Element* target)
    {
        for (Rml::Element* element = target; element; element = element->GetParentNode()) {
            const Rml::Variant* action = element->GetAttribute("action");
            // Elements like tm-empty-state hand their action to a button inside; only that button runs it
            if (!action || element->IsClassSet("tm-action-forwarded"))
                continue;
            if (isDisabled(element))
                return;
            const auto handler = state.actions.find(action->Get<Rml::String>());
            if (handler != state.actions.end()) {
                // Copied, so a handler can replace itself
                const auto run = handler->second;
                run(*element);
            }
            return;
        }
    }
};

DocumentListener documentListener;

bool pluginRegistered = false;

class Plugin final : public Rml::Plugin {
public:
    int GetEventClasses() override { return EVT_BASIC | EVT_DOCUMENT; }

    void OnContextDestroy(Rml::Context* context) override { states().erase(context); }

    void OnDocumentLoad(Rml::ElementDocument* document) override
    {
        for (Rml::EventId id : {Rml::EventId::Keydown, Rml::EventId::Mousedown, Rml::EventId::Focus, Rml::EventId::Blur})
            document->AddEventListener(id, &documentListener, true);
        document->AddEventListener(Rml::EventId::Click, &documentListener);
        prepareDocument(document);
    }

    void OnShutdown() override
    {
        states().clear();
        pluginRegistered = false;
    }
};

Plugin plugin;

// Registered once per RmlUi session, so state for destroyed contexts is always dropped
void ensurePlugin()
{
    if (!pluginRegistered) {
        pluginRegistered = true;
        Rml::RegisterPlugin(&plugin);
    }
}

} // namespace

ContextState& stateOf(Rml::Context* context)
{
    ensurePlugin();
    auto& slot = states()[context];
    if (!slot)
        slot = std::make_unique<ContextState>();
    return *slot;
}

void prepareDocument(Rml::ElementDocument* document)
{
    Rml::Context* context = document->GetContext();
    if (!context)
        return;
    ContextState& state = stateOf(context);
    if (state.theme)
        state.theme->apply(document);
    setSizeClassOn(document, state.sizeClass);
}

} // namespace detail

bool initialise()
{
    if (!Rml::GetSystemInterface() || !Rml::GetRenderInterface()) {
        Rml::Log::Message(Rml::Log::LT_ERROR, "tmui::initialise: set RmlUi's system and render interfaces first");
        return false;
    }
    Rml::SetFileInterface(Resources::fileInterface());
    if (!Rml::Initialise())
        return false;
    detail::ensurePlugin();
    detail::registerElements();
    if (!Fonts::load("tm://fonts")) {
        Rml::Log::Message(Rml::Log::LT_ERROR, "tmui::initialise: couldn't load the kit's fonts");
        return false;
    }
    return true;
}

void shutdown() { Rml::Shutdown(); }

void onAction(Rml::Context* context, std::string_view name, std::function<void(Rml::Element&)> handler)
{
    auto& actions = detail::stateOf(context).actions;
    if (handler)
        actions[std::string(name)] = std::move(handler);
    else
        actions.erase(std::string(name));
}

namespace {

class FunctionListener final : public Rml::EventListener {
public:
    FunctionListener(Rml::EventId id, std::function<void(Rml::Event&)> handler) : id_(id), handler_(std::move(handler))
    {}

    void ProcessEvent(Rml::Event& event) override
    {
        if (id_ == Rml::EventId::Click && isDisabled(event.GetCurrentElement()))
            return;
        handler_(event);
    }

    void OnDetach(Rml::Element*) override { delete this; }

private:
    Rml::EventId id_;
    std::function<void(Rml::Event&)> handler_;
};

} // namespace

void listen(Rml::Element* element, Rml::EventId event, std::function<void(Rml::Event&)> handler)
{
    if (element && handler)
        element->AddEventListener(event, new FunctionListener(event, std::move(handler)));
}

void onClick(Rml::Element* element, std::function<void()> handler)
{
    if (handler)
        listen(element, Rml::EventId::Click, [handler = std::move(handler)](Rml::Event&) { handler(); });
}

bool focus(Rml::Element* element)
{
    if (!element || !element->GetContext())
        return false;
    const bool keyboard = detail::stateOf(element->GetContext()).keyboardInput;
    // Already focused (like after a dialog closes and RmlUi hands focus back): no focus event comes, so set the ring
    if (element->GetContext()->GetFocusElement() == element) {
        element->SetPseudoClass("focus-visible", keyboard);
        return true;
    }
    return element->Focus(keyboard);
}

bool isDisabled(const Rml::Element* element)
{
    for (const Rml::Element* e = element; e; e = e->GetParentNode())
        if (e->IsClassSet("tm-disabled") || e->HasAttribute("disabled") || detail::flag(e, "loading"))
            return true;
    return false;
}

std::string escapeRml(std::string_view text)
{
    std::string out;
    out.reserve(text.size());
    for (char c : text) {
        switch (c) {
        case '&': out += "&amp;"; break;
        case '<': out += "&lt;"; break;
        case '>': out += "&gt;"; break;
        case '"': out += "&quot;"; break;
        default: out += c; break;
        }
    }
    return out;
}

void setSizeClass(Rml::Context* context, SizeClass sizeClass)
{
    detail::stateOf(context).sizeClass = sizeClass;
    for (int i = 0; i < context->GetNumDocuments(); ++i)
        detail::setSizeClassOn(context->GetDocument(i), sizeClass);
}

SizeClass sizeClass(Rml::Context* context) { return detail::stateOf(context).sizeClass; }

} // namespace tmui
