#include "tmui/components/Navigation.hpp"

#include "ChoiceElement.hpp"
#include "KitElement.hpp"
#include "tmui/Kit.hpp"

#include <RmlUi/Core.h>

#include <algorithm>
#include <cstdlib>
#include <optional>

namespace tmui {

namespace detail {

namespace {

void setText(Rml::Element* element, std::string_view text)
{
    if (!element)
        return;
    element->SetInnerRML(escapeRml(text));
    if (text.empty())
        element->SetProperty("display", "none");
    else
        element->RemoveProperty("display");
}

/** A place: tint, icon and label, picking [owner]'s value when clicked */
Rml::Element* addPlace(Rml::Element* parent, const char* classes, const Option& option, Rml::Element* owner, bool pill)
{
    Rml::Element* place = addElement(parent, "div", classes);
    addElement(place, "div", "tm-tint");
    Rml::Element* iconHolder = pill ? addElement(place, "div", "tm-nav-pill") : place;
    if (!option.icon.empty())
        addIcon(iconHolder, option.icon, "tm-icon tm-nav-icon");
    addText(addElement(place, "span", "tm-nav-label"), option.label);
    place->SetAttribute("title", option.label);
    listen(place, Rml::EventId::Click, [owner, value = option.value](Rml::Event&) {
        if (attribute(owner, "value") != value)
            pick(owner, value);
    });
    return place;
}

/** Marks the place whose value is the owner's value */
void markPlaces(const std::vector<std::pair<Rml::Element*, std::string>>& places, const std::string& current)
{
    for (const auto& [place, value] : places)
        place->SetClass("tm-selected", value == current);
}

/**
 * <tm-nav-rail value expanded toggle>: glass; the expand button (with toggle="true") and slot="header" children, the
 * places, a gap, slot="footer" children
 */
class ElementNavRail final : public ChoiceElement {
public:
    using ChoiceElement::ChoiceElement;

protected:
    Names watched() const override
    {
        static constexpr const char* names[] = {"toggle"};
        return names;
    }

    void build() override
    {
        generated("div", "tm-noise");
        Rml::Element* header = generated("div", "tm-rail-header");
        toggle_ = nullptr;
        if (flag(this, "toggle")) {
            toggle_ = addElement(header, "tm-icon-button", "tm-rail-toggle");
            toggle_->SetAttribute("icon", Rml::String("sidebar"));
            listen(toggle_, Rml::EventId::Click, [this](Rml::Event&) {
                SetAttribute("expanded", Rml::String(flag(this, "expanded") ? "false" : "true"));
            });
        }
        fillSlot(header, "header");
        places_.clear();
        Rml::Element* list = generated("div", "tm-rail-places");
        for (const Option& option : readOptions(this))
            places_.push_back({addPlace(list, "tm-rail-item tm-clickable", option, this, false), option.value});
        fillSlot(generated("div", "tm-rail-footer"), "footer");
    }

    void sync() override
    {
        markPlaces(places_, attribute(this, "value"));
        const bool expanded = flag(this, "expanded");
        SetClass("tm-expanded", expanded);
        if (toggle_)
            toggle_->SetAttribute("label", Rml::String(expanded ? "Collapse the sidebar" : "Expand the sidebar"));
    }

private:
    std::vector<std::pair<Rml::Element*, std::string>> places_;
    Rml::Element* toggle_ = nullptr;
};

/** <tm-bottom-nav value>: glass; the places side by side, each an icon in a pill over its label */
class ElementBottomNav final : public ChoiceElement {
public:
    using ChoiceElement::ChoiceElement;

protected:
    Names watched() const override { return {}; }

    void build() override
    {
        generated("div", "tm-noise");
        places_.clear();
        for (const Option& option : readOptions(this))
            places_.push_back({addPlace(generated("div", "tm-bottom-slot"), "tm-bottom-item tm-clickable", option, this, true),
                option.value});
    }

    void sync() override { markPlaces(places_, attribute(this, "value")); }

private:
    std::vector<std::pair<Rml::Element*, std::string>> places_;
};

/** <tm-top-bar title subtitle>: glass; slot="navigation" children, the title over the subtitle, its own children */
class ElementTopBar final : public KitElement {
public:
    using KitElement::KitElement;

protected:
    Names watched() const override { return {}; }

    void build() override
    {
        generated("div", "tm-noise");
        Rml::Element* navigation = generated("div", "tm-top-navigation");
        fillSlot(navigation, "navigation");
        Rml::Element* text = generated("div", "tm-top-text");
        title_ = addElement(text, "p", "tm-top-title");
        subtitle_ = addElement(text, "p", "tm-top-subtitle");
    }

    void sync() override
    {
        setText(title_, attribute(this, "title"));
        setText(subtitle_, attribute(this, "subtitle"));
    }

private:
    Rml::Element* title_ = nullptr;
    Rml::Element* subtitle_ = nullptr;
};

/** <tm-app-shell value expanded>: a nav rail (with an expand button) and a bottom nav of its options, around its screen */
class ElementAppShell final : public ChoiceElement {
public:
    using ChoiceElement::ChoiceElement;

protected:
    Names watched() const override { return {}; }

    void build() override
    {
        const std::vector<Option> options = readOptions(this);
        rail_ = generated("tm-nav-rail", "tm-shell-rail");
        rail_->SetAttribute("toggle", Rml::String("true"));
        pushedExpanded_.reset();
        fillSlot(rail_, "footer");
        bottom_ = generated("tm-bottom-nav", "tm-shell-bottom", true);
        for (const Option& option : options) {
            addOption(rail_, option);
            addOption(bottom_, option);
        }
        // Their picks are the shell's
        for (Rml::Element* nav : {rail_, bottom_}) {
            listen(nav, Rml::EventId::Change, [this, nav](Rml::Event& event) {
                if (event.GetTargetElement() != nav)
                    return;
                event.StopPropagation();
                pick(this, event.GetParameter<Rml::String>("value", ""));
            });
        }
    }

    void sync() override
    {
        const std::string value = attribute(this, "value");
        rail_->SetAttribute("value", value);
        bottom_->SetAttribute("value", value);
        // The rail's button expands it; expanded= on the shell is for setting it from outside
        const bool expanded = flag(this, "expanded");
        if (pushedExpanded_ != expanded) {
            pushedExpanded_ = expanded;
            rail_->SetAttribute("expanded", Rml::String(expanded ? "true" : "false"));
        }
    }

private:
    Rml::Element* rail_ = nullptr;
    Rml::Element* bottom_ = nullptr;
    std::optional<bool> pushedExpanded_;
};

int intAttribute(const Rml::Element* element, const char* name, int fallback)
{
    const std::string text = attribute(element, name);
    return text.empty() ? fallback : std::atoi(text.c_str());
}

/** <tm-stepper current reachable>: numbered steps joined by lines; done ones get a check */
class ElementStepper final : public ChoiceElement {
public:
    using ChoiceElement::ChoiceElement;

protected:
    Names watched() const override { return {}; }

    void build() override
    {
        row_ = generated("div", "tm-stepper-row");
        steps_.clear();
        int index = 0;
        for (const Option& option : readOptions(this)) {
            if (index > 0)
                addElement(row_, "div", "tm-step-line");
            Rml::Element* step = addElement(row_, "div", "tm-step tm-clickable");
            addElement(step, "div", "tm-tint");
            addElement(step, "div", "tm-step-circle");
            addText(addElement(step, "span", "tm-step-label"), option.label);
            listen(step, Rml::EventId::Click, [this, index](Rml::Event&) {
                if (steps_[size_t(index)]->IsClassSet("tm-disabled") || index == intAttribute(this, "current", 0))
                    return;
                SetAttribute("current", std::to_string(index));
                DispatchEvent(Rml::EventId::Change, {{"value", Rml::Variant(std::to_string(index))}});
            });
            steps_.push_back(step);
            ++index;
        }
    }

    void sync() override
    {
        const int current = intAttribute(this, "current", 0);
        const int reachable = std::max(current, intAttribute(this, "reachable", current));
        for (int i = 0; i < int(steps_.size()); ++i) {
            Rml::Element* step = steps_[size_t(i)];
            const bool done = i < current;
            step->SetClass("tm-done", done);
            step->SetClass("tm-current", i == current);
            step->SetClass("tm-disabled", i > reachable);
            Rml::Element* circle = step->GetChild(1);
            const std::string content = done ? "check" : std::to_string(i + 1);
            if (attribute(circle, "data-shows") != content) {
                circle->SetAttribute("data-shows", content);
                if (done)
                    circle->SetInnerRML("<svg class=\"tm-icon tm-step-check\" src=\"tm://icons/check.svg\"/>");
                else
                    circle->SetInnerRML("<span>" + std::to_string(i + 1) + "</span>");
            }
            if (i > 0)
                row_->GetChild(2 * i - 1)->SetClass("tm-reached", i <= current); // steps and lines alternate
        }
        if (current != shownCurrent_) {
            shownCurrent_ = current;
            scrollPending_ = true;
        }
    }

    void OnLayout() override
    {
        ChoiceElement::OnLayout();
        // On a narrow screen the row scrolls, so keep the step being worked on in sight (this row only, not the page)
        if (!scrollPending_ || !row_)
            return;
        scrollPending_ = false;
        const int current = intAttribute(this, "current", 0);
        if (current < 0 || current >= int(steps_.size()))
            return;
        Rml::Element* step = steps_[size_t(current)];
        const float left = step->GetAbsoluteOffset(Rml::BoxArea::Border).x - row_->GetAbsoluteOffset(Rml::BoxArea::Padding).x +
                           row_->GetScrollLeft();
        const float right = left + step->GetBox().GetSize(Rml::BoxArea::Border).x;
        if (left < row_->GetScrollLeft())
            row_->SetScrollLeft(left);
        else if (right > row_->GetScrollLeft() + row_->GetClientWidth())
            row_->SetScrollLeft(right - row_->GetClientWidth());
    }

private:
    Rml::Element* row_ = nullptr;
    std::vector<Rml::Element*> steps_;
    int shownCurrent_ = -1;
    bool scrollPending_ = false;
};

} // namespace

void registerNavigation()
{
    static Rml::ElementInstancerGeneric<ElementNavRail> rail;
    static Rml::ElementInstancerGeneric<ElementBottomNav> bottom;
    static Rml::ElementInstancerGeneric<ElementTopBar> topBar;
    static Rml::ElementInstancerGeneric<ElementAppShell> shell;
    static Rml::ElementInstancerGeneric<ElementStepper> stepper;
    Rml::Factory::RegisterElementInstancer("tm-nav-rail", &rail);
    Rml::Factory::RegisterElementInstancer("tm-bottom-nav", &bottom);
    Rml::Factory::RegisterElementInstancer("tm-top-bar", &topBar);
    Rml::Factory::RegisterElementInstancer("tm-app-shell", &shell);
    Rml::Factory::RegisterElementInstancer("tm-stepper", &stepper);
}

} // namespace detail

NavRail::NavRail(Rml::Element* parent, const std::vector<NavItem>& items, std::string_view value, bool expanded)
    : Choice(create(parent, "tm-nav-rail"))
{
    setOptions(items);
    setValue(value);
    setExpanded(expanded);
}

NavRail& NavRail::setExpanded(bool expanded)
{
    setAttribute("expanded", expanded ? "true" : "false");
    return *this;
}

BottomNav::BottomNav(Rml::Element* parent, const std::vector<NavItem>& items, std::string_view value)
    : Choice(create(parent, "tm-bottom-nav"))
{
    setOptions(items);
    setValue(value);
}

TopBar::TopBar(Rml::Element* parent, const TopBarOptions& options) : Component(create(parent, "tm-top-bar"))
{
    setAttribute("title", options.title);
    if (!options.subtitle.empty())
        setAttribute("subtitle", options.subtitle);
}

TopBar& TopBar::setTitle(std::string_view title)
{
    setAttribute("title", title);
    return *this;
}

TopBar& TopBar::setSubtitle(std::string_view subtitle)
{
    setAttribute("subtitle", subtitle);
    return *this;
}

IconButton TopBar::setNavigation(std::string_view icon, std::string_view label, std::function<void()> onClick)
{
    if (element_)
        for (int i = element_->GetNumChildren() - 1; i >= 0; --i)
            if (detail::attribute(element_->GetChild(i), "slot") == "navigation")
                element_->RemoveChild(element_->GetChild(i));
    IconButton button(element_, icon, label);
    button.setAttribute("slot", "navigation");
    button.onClick(std::move(onClick));
    return button;
}

IconButton TopBar::addAction(std::string_view icon, std::string_view label, std::function<void()> onClick)
{
    IconButton button(element_, icon, label);
    button.onClick(std::move(onClick));
    return button;
}

AppShell::AppShell(Rml::Element* parent, const std::vector<NavItem>& items, std::string_view value)
    : Choice(create(parent, "tm-app-shell"))
{
    setOptions(items);
    setValue(value);
}

Rml::Element* AppShell::addScreen()
{
    return element_ ? detail::addElement(element_, "div", "tm-shell-screen") : nullptr;
}

AppShell& AppShell::setExpanded(bool expanded)
{
    setAttribute("expanded", expanded ? "true" : "false");
    // And on the rail, in case its own button changed it since
    if (element_) {
        Rml::ElementList rails;
        element_->GetElementsByClassName(rails, "tm-shell-rail");
        if (!rails.empty())
            rails.front()->SetAttribute("expanded", Rml::String(expanded ? "true" : "false"));
    }
    return *this;
}

bool AppShell::expanded() const
{
    if (!element_)
        return false;
    Rml::ElementList rails;
    element_->GetElementsByClassName(rails, "tm-shell-rail");
    return detail::flag(rails.empty() ? element_ : rails.front(), "expanded");
}

Stepper::Stepper(Rml::Element* parent, const std::vector<std::string>& steps, int current, int reachable)
    : Component(create(parent, "tm-stepper"))
{
    if (!element_)
        return;
    for (const std::string& step : steps)
        detail::addOption(element_, {.value = step, .label = step});
    setCurrent(current);
    setReachable(reachable);
}

int Stepper::current() const
{
    return element_ ? detail::intAttribute(element_, "current", 0) : 0;
}

Stepper& Stepper::setCurrent(int index)
{
    setAttribute("current", std::to_string(index));
    return *this;
}

Stepper& Stepper::setReachable(int index)
{
    if (index < 0)
        removeAttribute("reachable");
    else
        setAttribute("reachable", std::to_string(index));
    return *this;
}

Stepper& Stepper::onSelect(std::function<void(int index)> handler)
{
    if (element_ && handler)
        listen(element_, Rml::EventId::Change, [element = element_, handler = std::move(handler)](Rml::Event& event) {
            if (event.GetTargetElement() == element)
                handler(std::atoi(event.GetParameter<Rml::String>("value", "0").c_str()));
        });
    return *this;
}

} // namespace tmui
