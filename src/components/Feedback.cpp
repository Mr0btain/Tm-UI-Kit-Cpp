#include "tmui/components/Feedback.hpp"

#include "KitElement.hpp"
#include "tmui/Kit.hpp"
#include "tmui/components/Button.hpp"

#include <RmlUi/Core.h>

#include <algorithm>
#include <cstdio>

namespace tmui {

namespace detail {

namespace {

/** <tm-badge tone="..." solid="true" dot="false">text</tm-badge>: a dot before the text */
class ElementBadge final : public KitElement {
public:
    using KitElement::KitElement;

protected:
    Names watched() const override
    {
        static constexpr const char* names[] = {"dot"};
        return names;
    }
    void build() override
    {
        if (attribute(this, "dot") != "false")
            generated("span", "tm-dot");
    }
};

/** <tm-notice kind="..." title="...">text</tm-notice>: the kind's icon and an optional title over the text */
class ElementNotice final : public KitElement {
public:
    using KitElement::KitElement;

protected:
    Names watched() const override
    {
        static constexpr const char* names[] = {"kind", "title"};
        return names;
    }
    void build() override
    {
        const std::string kind = attribute(this, "kind", "info");
        const char* icon = kind == "success" ? "check-circle"
                           : kind == "warning" ? "alert-triangle"
                           : kind == "error"   ? "alert-circle"
                                               : "info";
        addIcon(this, icon, "tm-gen tm-icon tm-notice-icon", firstOwnChild());
        const std::string title = attribute(this, "title");
        if (!title.empty())
            addText(generated("p", "tm-notice-title"), title);
        SetClass("tm-has-title", !title.empty());
    }
};

/** <tm-empty-state icon title message action-text action/>: all of it from attributes */
class ElementEmptyState final : public KitElement {
public:
    explicit ElementEmptyState(const Rml::String& tag) : KitElement(tag) { SetClass("tm-action-forwarded", true); }

protected:
    Names watched() const override
    {
        static constexpr const char* names[] = {"icon", "title", "message", "action-text", "action"};
        return names;
    }
    void build() override
    {
        if (const std::string icon = attribute(this, "icon"); !icon.empty())
            addIcon(this, icon, "tm-gen tm-icon tm-empty-icon", firstOwnChild());
        addText(generated("p", "tm-empty-title"), attribute(this, "title"));
        if (const std::string message = attribute(this, "message"); !message.empty())
            addText(generated("p", "tm-empty-message"), message);
        if (const std::string actionText = attribute(this, "action-text"); !actionText.empty()) {
            Rml::Element* holder = generated("div", "tm-empty-action");
            Rml::Element* button = addElement(holder, "tm-button");
            button->SetAttribute("variant", Rml::String("secondary"));
            // On the button, so clicking the title or message doesn't run it
            if (const std::string action = attribute(this, "action"); !action.empty())
                button->SetAttribute("action", action);
            addText(button, actionText);
        }
    }
};

/** <tm-loading text="..."/>: a track, a spinning arc, and the text */
class ElementLoading final : public KitElement {
public:
    using KitElement::KitElement;

protected:
    Names watched() const override
    {
        static constexpr const char* names[] = {"text"};
        return names;
    }
    void build() override
    {
        Rml::Element* spinner = generated("div", "tm-loading-spinner");
        addIcon(spinner, "tm://icons/spinner-track.svg", "tm-loading-track");
        addIcon(spinner, "spinner", "tm-spinner");
        if (const std::string text = attribute(this, "text"); !text.empty())
            addText(generated("p", "tm-loading-text"), text);
    }
};

/** <tm-progress value="0..1"/>: the fill, or a running segment without a value */
class ElementProgress final : public KitElement {
public:
    using KitElement::KitElement;

protected:
    Names watched() const override
    {
        static constexpr const char* names[] = {"value"};
        return names;
    }
    void build() override
    {
        Rml::Element* fill = generated("div", "tm-progress-fill");
        const std::string value = attribute(this, "value");
        SetClass("tm-indeterminate", value.empty());
        if (!value.empty()) {
            const float progress = std::clamp(std::strtof(value.c_str(), nullptr), 0.f, 1.f);
            char width[32];
            std::snprintf(width, sizeof(width), "%.3f%%", double(progress) * 100.0);
            fill->SetProperty("width", width);
        }
    }
};

} // namespace

void registerFeedback()
{
    static Rml::ElementInstancerGeneric<ElementBadge> badge;
    static Rml::ElementInstancerGeneric<ElementNotice> notice;
    static Rml::ElementInstancerGeneric<ElementEmptyState> emptyState;
    static Rml::ElementInstancerGeneric<ElementLoading> loading;
    static Rml::ElementInstancerGeneric<ElementProgress> progress;
    Rml::Factory::RegisterElementInstancer("tm-badge", &badge);
    Rml::Factory::RegisterElementInstancer("tm-notice", &notice);
    Rml::Factory::RegisterElementInstancer("tm-empty-state", &emptyState);
    Rml::Factory::RegisterElementInstancer("tm-loading", &loading);
    Rml::Factory::RegisterElementInstancer("tm-progress", &progress);
}

} // namespace detail

Badge::Badge(Rml::Element* parent, std::string_view text, const BadgeOptions& options) : Component(create(parent, "tm-badge"))
{
    if (!element_)
        return;
    setAttribute("tone", toString(options.tone));
    if (options.solid)
        setAttribute("solid", "true");
    setAttribute("dot", options.dot ? "true" : "false");
    setText(text);
}

Badge& Badge::setText(std::string_view text)
{
    replaceText(text);
    return *this;
}

Badge& Badge::setTone(ToneName tone)
{
    setAttribute("tone", toString(tone));
    return *this;
}

Rml::Element* addDot(Rml::Element* parent, ToneName tone)
{
    if (!parent)
        return nullptr;
    Rml::Element* dot = detail::addElement(parent, "tm-dot");
    dot->SetAttribute("tone", Rml::String(toString(tone)));
    return dot;
}

const char* toString(NoticeKind kind)
{
    switch (kind) {
    case NoticeKind::Success: return "success";
    case NoticeKind::Warning: return "warning";
    case NoticeKind::Error: return "error";
    default: return "info";
    }
}

Notice::Notice(Rml::Element* parent, std::string_view text, NoticeKind kind, std::string_view title)
    : Component(create(parent, "tm-notice"))
{
    if (!element_)
        return;
    setAttribute("kind", toString(kind));
    if (!title.empty())
        setAttribute("title", title);
    setText(text);
}

Notice& Notice::setText(std::string_view text)
{
    replaceText(text);
    return *this;
}

Notice& Notice::setKind(NoticeKind kind)
{
    setAttribute("kind", toString(kind));
    return *this;
}

Notice& Notice::setTitle(std::string_view title)
{
    if (title.empty())
        removeAttribute("title");
    else
        setAttribute("title", title);
    return *this;
}

EmptyState::EmptyState(Rml::Element* parent, const EmptyStateOptions& options, std::function<void()> onActionHandler)
    : Component(create(parent, "tm-empty-state"))
{
    if (!element_)
        return;
    if (!options.icon.empty())
        setAttribute("icon", options.icon);
    if (!options.message.empty())
        setAttribute("message", options.message);
    if (!options.actionText.empty())
        setAttribute("action-text", options.actionText);
    if (!options.action.empty())
        setAttribute("action", options.action);
    setAttribute("title", options.title);
    onAction(std::move(onActionHandler));
}

EmptyState& EmptyState::onAction(std::function<void()> handler)
{
    if (!element_ || !handler)
        return *this;
    // On the element itself, so it keeps working when the attributes change and the button is built again
    listen(element_, Rml::EventId::Click, [handler = std::move(handler)](Rml::Event& event) {
        for (Rml::Element* e = event.GetTargetElement(); e && e != event.GetCurrentElement(); e = e->GetParentNode())
            if (e->GetTagName() == "tm-button") {
                handler();
                return;
            }
    });
    return *this;
}

Rml::Element* addLoading(Rml::Element* parent, std::string_view text)
{
    if (!parent)
        return nullptr;
    Rml::Element* loading = detail::addElement(parent, "tm-loading");
    if (!text.empty())
        loading->SetAttribute("text", Rml::String(text));
    return loading;
}

ProgressBar::ProgressBar(Rml::Element* parent, std::optional<float> progress) : Component(create(parent, "tm-progress"))
{
    setProgress(progress);
}

ProgressBar& ProgressBar::setProgress(std::optional<float> progress)
{
    if (!element_)
        return *this;
    if (progress) {
        char value[32];
        std::snprintf(value, sizeof(value), "%.4f", double(std::clamp(*progress, 0.f, 1.f)));
        setAttribute("value", value);
    } else {
        removeAttribute("value");
    }
    return *this;
}

} // namespace tmui
