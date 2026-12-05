#include "tmui/components/Snackbar.hpp"

#include "KitElement.hpp"
#include "tmui/Kit.hpp"
#include "tmui/components/Button.hpp"

#include <RmlUi/Core.h>

#include <algorithm>
#include <deque>

namespace tmui {

namespace detail {

namespace {

const char* const layerId = "tm-snackbar-layer";

double now()
{
    Rml::SystemInterface* system = Rml::GetSystemInterface();
    return system ? system->GetElapsedTime() : 0.0;
}

double seconds(const SnackbarOptions& options)
{
    switch (options.duration) {
    case SnackbarDuration::Short: return 4.0;
    case SnackbarDuration::Long: return 10.0;
    case SnackbarDuration::Indefinite: return -1.0;
    default: return options.actionLabel.empty() ? 4.0 : 10.0;
    }
}

} // namespace

/** <tm-snackbar-host>: shows queued snackbars one at a time, and takes each away when its time is up */
class ElementSnackbarHost final : public Rml::Element {
public:
    RMLUI_RTTI_DeclareWithParent(ElementSnackbarHost, Rml::Element)
    using Rml::Element::Element;

    void push(std::string message, SnackbarOptions options)
    {
        queue_.push_back({std::move(message), std::move(options)});
        if (!current_)
            showNext();
    }

    /** Takes the one on screen away; [action] when its button did it */
    void dismiss(bool action)
    {
        Rml::Element* current = current_.get();
        // Already going on the next update, after its button's click (which may be what called this)
        if (!current || actionPressed_)
            return;
        SnackbarOptions options = std::move(shown_);
        RemoveChild(current);
        current_.reset();
        showNext();
        if (action && options.onAction)
            options.onAction();
        else if (!action && options.onDismiss)
            options.onDismiss();
    }

    void clear()
    {
        queue_.clear();
        dismiss(false);
    }

protected:
    void OnUpdate() override
    {
        Rml::Element::OnUpdate();
        if (actionPressed_) {
            // Its button was pressed: the action already ran, so it only goes now, after that click was handled
            actionPressed_ = false;
            if (Rml::Element* current = current_.get())
                RemoveChild(current);
            current_.reset();
            showNext();
            return;
        }
        if (!current_ || deadline_ < 0)
            return;
        const double left = deadline_ - now();
        if (left <= 0)
            dismiss(false);
        else if (Rml::Context* context = GetContext())
            context->RequestNextUpdate(left);
    }

private:
    struct Entry {
        std::string message;
        SnackbarOptions options;
    };

    void showNext()
    {
        if (queue_.empty())
            return;
        Entry entry = std::move(queue_.front());
        queue_.pop_front();
        clearBottomBar();
        Rml::Element* snackbar = addSnackbar(this, entry.message, entry.options.actionLabel, [this] { pressAction(); });
        current_ = snackbar->GetObserverPtr();
        const double duration = seconds(entry.options);
        deadline_ = duration < 0 ? -1.0 : now() + duration;
        shown_ = std::move(entry.options);
        if (Rml::Context* context = GetContext())
            context->RequestNextUpdate(duration < 0 ? 0 : duration);
        if (auto* document = GetOwnerDocument())
            document->PullToFront();
    }

    /**
     * The action button was pressed: runs the action now, and takes the snackbar away on the next update. Removing it
     * here would delete the button while its click is still being handled
     */
    void pressAction()
    {
        if (actionPressed_ || !current_)
            return;
        actionPressed_ = true;
        deadline_ = -1.0;
        SnackbarOptions options = std::move(shown_);
        shown_ = {};
        if (Rml::Context* context = GetContext())
            context->RequestNextUpdate(0);
        if (options.onAction)
            options.onAction();
    }

    /** Above a bottom nav on screen, as TmPhoneShell puts its snackbar host above the bar */
    void clearBottomBar()
    {
        Rml::Context* context = GetContext();
        Rml::ElementDocument* layer = GetOwnerDocument();
        if (!context || !layer)
            return;
        float covered = 0.f;
        for (int i = 0; i < context->GetNumDocuments(); ++i) {
            Rml::ElementDocument* document = context->GetDocument(i);
            if (document == layer || !document->IsVisible())
                continue;
            Rml::ElementList bars;
            document->GetElementsByTagName(bars, "tm-bottom-nav");
            for (Rml::Element* bar : bars)
                if (bar->IsVisible(true) && bar->GetBox().GetSize().y > 0)
                    covered = std::max(covered, float(context->GetDimensions().y) - bar->GetAbsoluteOffset(Rml::BoxArea::Border).y);
        }
        const float ratio = context->GetDensityIndependentPixelRatio();
        if (covered > 0.f)
            layer->SetProperty("padding-bottom", std::to_string(covered / ratio + 8.f) + "dp");
        else
            layer->RemoveProperty("padding-bottom");
    }

    std::deque<Entry> queue_;
    Rml::ObserverPtr<Rml::Element> current_;
    SnackbarOptions shown_;
    double deadline_ = -1.0;
    bool actionPressed_ = false;
};

RMLUI_RTTI_Define(ElementSnackbarHost)

namespace {

/** The context's host, made (in a document of its own) if [create] */
ElementSnackbarHost* hostOf(Rml::Context* context, bool create)
{
    if (!context)
        return nullptr;
    Rml::ElementDocument* layer = nullptr;
    for (int i = 0; i < context->GetNumDocuments() && !layer; ++i)
        if (context->GetDocument(i)->GetId() == layerId)
            layer = context->GetDocument(i);
    if (!layer && create) {
        const std::string rml = "<rml><head>"
                                "<link type=\"text/rcss\" href=\"tm://rcss/tm-tokens.rcss\"/>"
                                "<link type=\"text/rcss\" href=\"tm://rcss/tm-base.rcss\"/>"
                                "<link type=\"text/rcss\" href=\"tm://rcss/tm-components.rcss\"/>"
                                "</head><body id=\"" + std::string(layerId) +
                                "\" class=\"tm-overlay tm-snackbar-layer\"><tm-snackbar-host/></body></rml>";
        layer = context->LoadDocumentFromMemory(rml, "tm://snackbar.rml");
        if (layer)
            layer->Show(Rml::ModalFlag::None, Rml::FocusFlag::None);
    }
    if (!layer)
        return nullptr;
    Rml::ElementList hosts;
    layer->GetElementsByTagName(hosts, "tm-snackbar-host");
    return hosts.empty() ? nullptr : rmlui_dynamic_cast<ElementSnackbarHost*>(hosts.front());
}

} // namespace

void registerSnackbars()
{
    static Rml::ElementInstancerGeneric<ElementSnackbarHost> host;
    Rml::Factory::RegisterElementInstancer("tm-snackbar-host", &host);
}

} // namespace detail

void showSnackbar(Rml::Context* context, std::string_view message, SnackbarOptions options)
{
    if (detail::ElementSnackbarHost* host = detail::hostOf(context, true))
        host->push(std::string(message), std::move(options));
}

void dismissSnackbar(Rml::Context* context)
{
    if (detail::ElementSnackbarHost* host = detail::hostOf(context, false))
        host->dismiss(false);
}

void clearSnackbars(Rml::Context* context)
{
    if (detail::ElementSnackbarHost* host = detail::hostOf(context, false))
        host->clear();
}

Rml::Element* addSnackbar(Rml::Element* parent, std::string_view message, std::string_view actionLabel,
    std::function<void()> onAction)
{
    if (!parent)
        return nullptr;
    Rml::Element* snackbar = detail::addElement(parent, "div", "tm-snackbar tm-glass");
    detail::addElement(snackbar, "div", "tm-noise");
    detail::addText(detail::addElement(snackbar, "p", "tm-snackbar-text"), message);
    if (!actionLabel.empty()) {
        Button button(snackbar, actionLabel, {.variant = Variant::Ghost, .size = Size::Small});
        if (onAction)
            button.onClick(std::move(onAction));
    }
    return snackbar;
}

} // namespace tmui
