#include "tmui/Overlay.hpp"
#include "tmui/Kit.hpp"

#include <RmlUi/Core.h>
#include <RmlUi/Core/StyleSheetContainer.h>

#include <unordered_map>
#include <vector>

namespace tmui {

namespace {

const char* const overlayUrl = "tm://overlay.rml";

class OverlayState;
// Each open overlay's document and its state
std::unordered_map<const Rml::Element*, OverlayState*>& overlayStates()
{
    static std::unordered_map<const Rml::Element*, OverlayState*> states;
    return states;
}

/** Lives as long as the overlay's document: handles outside clicks, Escape, resize, and closing */
class OverlayState final : public Rml::EventListener {
public:
    OverlayState(Rml::ElementDocument* document, OverlayOptions options, Rml::Element* previousFocus)
        : document_(document->GetObserverPtr()), options_(std::move(options))
    {
        if (previousFocus)
            previousFocus_ = previousFocus->GetObserverPtr();
    }

    void ProcessEvent(Rml::Event& event) override
    {
        Rml::Element* target = event.GetTargetElement();
        switch (event.GetId()) {
        case Rml::EventId::Mousedown:
            if (options_.outside == OutsideDismiss::Press && isOutside(target)) {
                event.StopPropagation();
                close(true);
            }
            pressedOutside_ = isOutside(target);
            break;
        case Rml::EventId::Click:
            if (options_.outside == OutsideDismiss::Click && pressedOutside_ && isOutside(target))
                close(true);
            break;
        case Rml::EventId::Keydown:
            if (options_.closeOnEscape &&
                event.GetParameter<int>("key_identifier", 0) == Rml::Input::KI_ESCAPE) {
                event.StopPropagation();
                close(true);
            }
            break;
        case Rml::EventId::Resize:
            if (options_.closeOnResize && target == document_.get())
                close(true);
            break;
        default:
            break;
        }
    }

    void close(bool dismissed = false)
    {
        if (closed_)
            return;
        closed_ = true;
        auto* document = static_cast<Rml::ElementDocument*>(document_.get());
        if (document) {
            // Hidden first, so it gives up being modal and focus can go back underneath
            document->Hide();
            document->Close();
        }
        if (Rml::Element* previous = previousFocus_.get())
            focus(previous);
        // Moved out first: the callbacks may open another overlay, or this one may be deleted meanwhile
        const auto onDismiss = std::move(options_.onDismiss);
        const auto onClose = std::move(options_.onClose);
        if (dismissed && onDismiss)
            onDismiss();
        if (onClose)
            onClose();
    }

    bool closed() const { return closed_; }

    void OnAttach(Rml::Element*) override { ++attached_; }
    void OnDetach(Rml::Element* element) override
    {
        if (--attached_ == 0) {
            overlayStates().erase(element);
            delete this;
        }
    }

private:
    bool isOutside(Rml::Element* target) const
    {
        for (Rml::Element* e = target; e; e = e->GetParentNode())
            if (e->IsClassSet("tm-overlay-panel"))
                return false;
        return true;
    }

    Rml::ObserverPtr<Rml::Element> document_;
    Rml::ObserverPtr<Rml::Element> previousFocus_;
    OverlayOptions options_;
    bool pressedOutside_ = false;
    bool closed_ = false;
    int attached_ = 0;
};

constexpr Rml::EventId overlayEvents[] = {
    Rml::EventId::Mousedown, Rml::EventId::Click, Rml::EventId::Keydown, Rml::EventId::Resize};

OverlayState* stateOf(const Rml::ElementDocument* document)
{
    if (!document)
        return nullptr;
    const auto found = overlayStates().find(document);
    return found == overlayStates().end() ? nullptr : found->second;
}

} // namespace

Overlay::Overlay(Rml::ElementDocument* document)
{
    if (document)
        document_ = document->GetObserverPtr();
}

Overlay Overlay::open(Rml::Context* context, std::string_view bodyRml, OverlayOptions options)
{
    if (!context)
        return {};
    std::string bodyClass = "tm-overlay";
    if (options.scrim)
        bodyClass += " tm-scrim";
    if (!options.bodyClass.empty())
        bodyClass += " " + options.bodyClass;

    const std::string rml = "<rml><head>"
                            "<link type=\"text/rcss\" href=\"tm://rcss/tm-tokens.rcss\"/>"
                            "<link type=\"text/rcss\" href=\"tm://rcss/tm-base.rcss\"/>"
                            "<link type=\"text/rcss\" href=\"tm://rcss/tm-components.rcss\"/>"
                            "</head><body class=\"" +
                            bodyClass + "\">" + std::string(bodyRml) + "</body></rml>";

    Rml::Element* previousFocus = context->GetFocusElement();
    Rml::ElementDocument* document = context->LoadDocumentFromMemory(rml, overlayUrl);
    if (!document)
        return {};

    // The app's own styles work inside too: the kit's sheets, then those of the document it was opened from
    Rml::ElementDocument* owner = previousFocus ? previousFocus->GetOwnerDocument() : nullptr;
    if (!owner || owner == document) {
        for (int i = 0; i < context->GetNumDocuments() && !owner; ++i) {
            Rml::ElementDocument* candidate = context->GetDocument(i);
            if (candidate != document && candidate->IsVisible() && !candidate->IsClassSet("tm-overlay"))
                owner = candidate;
        }
    }
    const Rml::StyleSheetContainer* kitSheets = document->GetStyleSheetContainer();
    const Rml::StyleSheetContainer* ownerSheets = owner ? owner->GetStyleSheetContainer() : nullptr;
    if (kitSheets && ownerSheets && ownerSheets != kitSheets)
        document->SetStyleSheetContainer(kitSheets->CombineStyleSheetContainer(*ownerSheets));

    auto* state = new OverlayState(document, std::move(options), previousFocus);
    for (Rml::EventId id : overlayEvents)
        document->AddEventListener(id, state, id != Rml::EventId::Click && id != Rml::EventId::Resize);
    overlayStates()[document] = state;

    document->Show(Rml::ModalFlag::Modal, Rml::FocusFlag::Auto);
    return Overlay(document);
}

bool Overlay::isOpen() const
{
    auto* document = this->document();
    const OverlayState* state = stateOf(document);
    return document && state && !state->closed();
}

void Overlay::close()
{
    if (OverlayState* state = stateOf(document()))
        state->close();
}

Rml::ElementDocument* Overlay::document() const { return static_cast<Rml::ElementDocument*>(document_.get()); }

Rml::Element* Overlay::panel() const
{
    Rml::ElementDocument* document = this->document();
    if (!document)
        return nullptr;
    Rml::ElementList panels;
    document->GetElementsByClassName(panels, "tm-overlay-panel");
    return panels.empty() ? nullptr : panels.front();
}

void closeOverlays(Rml::Context* context)
{
    std::vector<OverlayState*> open;
    for (int i = 0; i < context->GetNumDocuments(); ++i)
        if (OverlayState* state = stateOf(context->GetDocument(i)); state && !state->closed())
            open.push_back(state);
    for (auto it = open.rbegin(); it != open.rend(); ++it)
        (*it)->close();
}

} // namespace tmui
