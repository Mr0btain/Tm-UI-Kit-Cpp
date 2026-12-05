#include "tmui/components/Selection.hpp"
#include "tmui/components/Containers.hpp"

#include "KitElement.hpp"
#include "tmui/Kit.hpp"
#include "tmui/components/Menu.hpp"

#include <RmlUi/Core.h>

namespace tmui {

namespace detail {

namespace {

std::optional<ToneName> toneFromString(const std::string& tone)
{
    if (tone == "accent")
        return ToneName::Accent;
    if (tone == "success")
        return ToneName::Success;
    if (tone == "warning")
        return ToneName::Warning;
    if (tone == "danger")
        return ToneName::Danger;
    if (tone == "neutral")
        return ToneName::Neutral;
    return std::nullopt;
}

/** The <tm-option> children of [element], in order */
std::vector<Option> readOptions(const Rml::Element* element)
{
    std::vector<Option> options;
    for (int i = 0; i < element->GetNumChildren(); ++i) {
        const Rml::Element* child = element->GetChild(i);
        if (child->GetTagName() != "tm-option")
            continue;
        Option option;
        option.label = Rml::StringUtilities::DecodeRml(child->GetInnerRML());
        option.value = attribute(child, "value", option.label);
        option.dot = toneFromString(attribute(child, "tone"));
        option.badge = attribute(child, "badge");
        options.push_back(std::move(option));
    }
    return options;
}

void addOption(Rml::Element* parent, const Option& option)
{
    Rml::Element* element = addElement(parent, "tm-option");
    element->SetAttribute("value", option.value);
    if (option.dot)
        element->SetAttribute("tone", Rml::String(toString(*option.dot)));
    if (!option.badge.empty())
        element->SetAttribute("badge", option.badge);
    addText(element, option.label);
}

void setText(Rml::Element* element, std::string_view text)
{
    element->SetInnerRML(escapeRml(text));
    if (text.empty())
        element->SetProperty("display", "none");
    else
        element->RemoveProperty("display");
}

void pick(Rml::Element* element, const std::string& value)
{
    element->SetAttribute("value", value);
    element->DispatchEvent(Rml::EventId::Change, {{"value", Rml::Variant(value)}});
}

/** A control whose options are its <tm-option> children: builds again when they change */
class ChoiceElement : public KitElement {
public:
    using KitElement::KitElement;

protected:
    void OnChildAdd(Rml::Element* child) override
    {
        KitElement::OnChildAdd(child);
        if (child->GetParentNode() == this && child->GetTagName() == "tm-option" && !isBuilding())
            requestRebuild();
    }
    void OnChildRemove(Rml::Element* child) override
    {
        KitElement::OnChildRemove(child);
        if (child->GetParentNode() == this && child->GetTagName() == "tm-option" && !isBuilding())
            requestRebuild();
    }
};

/** <tm-dropdown>: a field-like well showing the picked option, opening a menu of all of them */
class ElementDropdown final : public ChoiceElement {
public:
    RMLUI_RTTI_DeclareWithParent(ElementDropdown, KitElement)
    using ChoiceElement::ChoiceElement;

    void open()
    {
        if (!well_ || flag(this, "disabled") || IsClassSet("tm-open"))
            return;
        const std::string current = attribute(this, "value");
        std::vector<MenuItem> items;
        for (const Option& option : readOptions(this)) {
            MenuItem item;
            item.text = option.label;
            item.dot = option.dot;
            item.selected = option.value == current;
            item.onClick = [this, value = option.value] { pick(this, value); };
            items.push_back(std::move(item));
        }
        if (items.empty())
            return;
        const float dp = GetContext() ? GetContext()->GetDensityIndependentPixelRatio() : 1.f;
        MenuOptions menu;
        menu.minWidth = well_->GetBox().GetSize(Rml::BoxArea::Border).x / dp;
        menu.onClose = [this] { SetClass("tm-open", false); };
        SetClass("tm-open", true);
        openMenu(well_, std::move(items), std::move(menu));
    }

protected:
    Names watched() const override
    {
        static constexpr const char* names[] = {"icon"};
        return names;
    }

    void build() override
    {
        label_ = generated("p", "tm-field-label");
        well_ = generated("div", "tm-field-well tm-clickable");
        addElement(well_, "div", "tm-tint");
        if (const std::string icon = attribute(this, "icon"); !icon.empty())
            addIcon(well_, icon, "tm-icon tm-field-icon");
        dot_ = addElement(well_, "tm-dot");
        text_ = addElement(well_, "span", "tm-dropdown-text");
        addIcon(well_, "chevron-down", "tm-icon tm-dropdown-chevron");
        message_ = generated("p", "tm-field-message");

        listen(well_, Rml::EventId::Click, [this](Rml::Event&) { open(); });
        listen(well_, Rml::EventId::Keydown, [this](Rml::Event& event) {
            const int key = event.GetParameter<int>("key_identifier", 0);
            if (key == Rml::Input::KI_DOWN || key == Rml::Input::KI_UP) {
                open();
                event.StopPropagation();
            }
        });
    }

    void sync() override
    {
        setText(label_, attribute(this, "label"));
        const std::string error = attribute(this, "error");
        SetClass("tm-error", !error.empty());
        setText(message_, error.empty() ? attribute(this, "supporting") : error);

        const std::string current = attribute(this, "value");
        const Option* picked = nullptr;
        const std::vector<Option> options = readOptions(this);
        for (const Option& option : options)
            if (option.value == current)
                picked = &option;
        text_->SetInnerRML(escapeRml(picked ? picked->label : attribute(this, "placeholder", "Choose one")));
        text_->SetClass("tm-placeholder", !picked);
        if (picked && picked->dot) {
            dot_->SetAttribute("tone", Rml::String(toString(*picked->dot)));
            dot_->RemoveProperty("display");
        } else {
            dot_->SetProperty("display", "none");
        }
    }

private:
    Rml::Element* label_ = nullptr;
    Rml::Element* well_ = nullptr;
    Rml::Element* dot_ = nullptr;
    Rml::Element* text_ = nullptr;
    Rml::Element* message_ = nullptr;
};

RMLUI_RTTI_Define(ElementDropdown)

/**
 * <tm-segmented>: a sunken track of segments. When the segments are wider than the element, it shows a dropdown of
 * the same options instead (tm-collapsed); the track stays laid out, hidden, so it can be measured
 */
class ElementSegmented final : public ChoiceElement {
public:
    using ChoiceElement::ChoiceElement;

protected:
    Names watched() const override { return {}; }

    void build() override
    {
        label_ = generated("p", "tm-segmented-label");
        track_ = generated("div", "tm-segmented-track");
        segments_.clear();
        dropdown_ = generated("tm-dropdown", "tm-segmented-dropdown");
        for (const Option& option : readOptions(this)) {
            Rml::Element* segment = addElement(track_, "div", "tm-segment tm-clickable");
            addElement(segment, "div", "tm-tint");
            addText(addElement(segment, "span", "tm-segment-label"), option.label);
            listen(segment, Rml::EventId::Click, [this, value = option.value](Rml::Event&) { pick(this, value); });
            segments_.push_back({segment, option.value});
            addOption(dropdown_, option);
        }
        // The inner dropdown's pick is this control's pick
        listen(dropdown_, Rml::EventId::Change, [this](Rml::Event& event) {
            if (event.GetTargetElement() != dropdown_)
                return;
            event.StopPropagation();
            pick(this, event.GetParameter<Rml::String>("value", ""));
        });
    }

    void sync() override
    {
        setText(label_, attribute(this, "label"));
        const std::string current = attribute(this, "value");
        for (const auto& [segment, value] : segments_)
            segment->SetClass("tm-selected", value == current);
        dropdown_->SetAttribute("value", current);
        dropdown_->SetAttribute("size", attribute(this, "size", "medium"));
        setFlag(dropdown_, "disabled", flag(this, "disabled"));
    }

    void OnLayout() override
    {
        ChoiceElement::OnLayout();
        if (!track_ || segments_.empty())
            return;
        // The track's natural width: from its left edge to the end of the last segment, plus padding and border
        Rml::Element* last = segments_.back().first;
        const float natural = last->GetAbsoluteOffset(Rml::BoxArea::Border).x + last->GetBox().GetSize(Rml::BoxArea::Border).x -
                              track_->GetAbsoluteOffset(Rml::BoxArea::Border).x +
                              track_->GetBox().GetEdge(Rml::BoxArea::Padding, Rml::BoxEdge::Right) +
                              track_->GetBox().GetEdge(Rml::BoxArea::Border, Rml::BoxEdge::Right);
        const bool collapse = natural > GetBox().GetSize(Rml::BoxArea::Content).x + 0.5f;
        if (collapse != IsClassSet("tm-collapsed")) {
            SetClass("tm-collapsed", collapse);
            if (Rml::Context* context = GetContext())
                context->RequestNextUpdate(0);
        }
    }

private:
    Rml::Element* label_ = nullptr;
    Rml::Element* track_ = nullptr;
    Rml::Element* dropdown_ = nullptr;
    std::vector<std::pair<Rml::Element*, std::string>> segments_;
};

/** <tm-tabs value>: a row of tabs that scrolls sideways, each with an optional count, over a divider */
class ElementTabs final : public ChoiceElement {
public:
    using ChoiceElement::ChoiceElement;

protected:
    Names watched() const override { return {}; }

    void build() override
    {
        Rml::Element* row = generated("div", "tm-tabs-row");
        tabs_.clear();
        for (const Option& option : readOptions(this)) {
            Rml::Element* tab = addElement(row, "div", "tm-tab tm-clickable");
            addElement(tab, "div", "tm-tint");
            Rml::Element* head = addElement(tab, "div", "tm-tab-head");
            addText(addElement(head, "span", "tm-tab-label"), option.label);
            if (!option.badge.empty())
                addText(addElement(head, "span", "tm-tab-badge"), option.badge);
            addElement(tab, "div", "tm-tab-line");
            listen(tab, Rml::EventId::Click, [this, value = option.value](Rml::Event&) {
                if (attribute(this, "value") != value)
                    pick(this, value);
            });
            tabs_.push_back({tab, option.value});
        }
        generated("div", "tm-divider");
    }

    void sync() override
    {
        const std::string current = attribute(this, "value");
        for (const auto& [tab, value] : tabs_)
            tab->SetClass("tm-selected", value == current);
    }

private:
    std::vector<std::pair<Rml::Element*, std::string>> tabs_;
};

/** <tm-switch>, <tm-checkbox>, <tm-radio> and <tm-chip>: flip checked= on click and send a change event */
class ElementToggle final : public KitElement {
public:
    explicit ElementToggle(const Rml::String& tag) : KitElement(tag)
    {
        SetClass("tm-clickable", true);
        listen(this, Rml::EventId::Click, [this](Rml::Event&) { flip(); });
    }

protected:
    Names watched() const override
    {
        static constexpr const char* names[] = {"icon"};
        return names;
    }

    void build() override
    {
        generated("div", "tm-tint");
        const Rml::String& tag = GetTagName();
        if (tag == "tm-switch") {
            addElement(generated("div", "tm-switch-track"), "div", "tm-switch-thumb");
        } else if (tag == "tm-checkbox") {
            addIcon(generated("div", "tm-checkbox-box"), "check", "tm-icon tm-checkbox-check");
        } else if (tag == "tm-radio") {
            generated("div", "tm-radio-ring");
        } else if (const std::string icon = attribute(this, "icon"); !icon.empty()) {
            addIcon(this, icon, "tm-gen tm-icon tm-chip-icon", firstOwnChild());
        }
    }

    void sync() override { SetClass("tm-checked", flag(this, "checked")); }

private:
    void flip()
    {
        if (isDisabled(this))
            return;
        const bool radio = GetTagName() == "tm-radio";
        const bool checked = !flag(this, "checked");
        if (radio && !checked)
            return; // picking the picked radio does nothing
        if (radio) {
            const std::string group = attribute(this, "name");
            Rml::ElementList radios;
            if (Rml::ElementDocument* document = GetOwnerDocument(); document && !group.empty())
                document->GetElementsByTagName(radios, "tm-radio");
            for (Rml::Element* other : radios)
                if (other != this && attribute(other, "name") == group)
                    other->RemoveAttribute("checked");
        }
        SetAttribute("checked", Rml::String(checked ? "true" : "false"));
        DispatchEvent(Rml::EventId::Change, {{"checked", Rml::Variant(checked)}, {"value", Rml::Variant(attribute(this, "value"))}});
    }
};

} // namespace

void registerSelection()
{
    static Rml::ElementInstancerGeneric<ElementDropdown> dropdown;
    static Rml::ElementInstancerGeneric<ElementSegmented> segmented;
    static Rml::ElementInstancerGeneric<ElementToggle> toggle;
    static Rml::ElementInstancerGeneric<ElementTabs> tabs;
    Rml::Factory::RegisterElementInstancer("tm-tabs", &tabs);
    Rml::Factory::RegisterElementInstancer("tm-dropdown", &dropdown);
    Rml::Factory::RegisterElementInstancer("tm-segmented", &segmented);
    for (const char* tag : {"tm-switch", "tm-checkbox", "tm-radio", "tm-chip"})
        Rml::Factory::RegisterElementInstancer(tag, &toggle);
}

void openDropdown(Rml::Element* element)
{
    if (auto* dropdown = rmlui_dynamic_cast<ElementDropdown*>(element))
        dropdown->open();
}

} // namespace detail

// --- Choice ---

std::string Choice::value() const
{
    return element_ ? detail::attribute(element_, "value") : std::string();
}

Choice& Choice::setValue(std::string_view value)
{
    setAttribute("value", value);
    return *this;
}

Choice& Choice::setOptions(const std::vector<Option>& options)
{
    if (!element_)
        return *this;
    for (int i = element_->GetNumChildren() - 1; i >= 0; --i)
        if (element_->GetChild(i)->GetTagName() == "tm-option")
            element_->RemoveChild(element_->GetChild(i));
    for (const Option& option : options)
        detail::addOption(element_, option);
    return *this;
}

Choice& Choice::setDisabled(bool disabled)
{
    if (element_)
        detail::setFlag(element_, "disabled", disabled);
    return *this;
}

Choice& Choice::onSelect(std::function<void(const std::string& value)> handler)
{
    if (element_ && handler)
        listen(element_, Rml::EventId::Change, [element = element_, handler = std::move(handler)](Rml::Event& event) {
            if (event.GetTargetElement() == element)
                handler(event.GetParameter<Rml::String>("value", ""));
        });
    return *this;
}

Dropdown::Dropdown(Rml::Element* parent, const std::vector<Option>& options, std::string_view value,
    const DropdownOptions& settings)
    : Choice(create(parent, "tm-dropdown"))
{
    if (!element_)
        return;
    auto set = [this](const char* name, const std::string& text) {
        if (!text.empty())
            setAttribute(name, text);
    };
    set("label", settings.label);
    set("placeholder", settings.placeholder);
    set("supporting", settings.supportingText);
    set("error", settings.error);
    set("icon", settings.leadingIcon);
    setAttribute("size", toString(settings.size));
    setDisabled(settings.disabled);
    setOptions(options);
    setValue(value);
}

void Dropdown::open()
{
    detail::openDropdown(element_);
}

Segmented::Segmented(Rml::Element* parent, const std::vector<Option>& options, std::string_view value,
    const SegmentedOptions& settings)
    : Choice(create(parent, "tm-segmented"))
{
    if (!element_)
        return;
    if (!settings.label.empty())
        setAttribute("label", settings.label);
    setAttribute("size", toString(settings.size));
    setDisabled(settings.disabled);
    setOptions(options);
    setValue(value);
}

Tabs::Tabs(Rml::Element* parent, const std::vector<Option>& tabs, std::string_view value)
    : Choice(create(parent, "tm-tabs"))
{
    if (!element_)
        return;
    setOptions(tabs);
    setValue(value);
}

Tabs& Tabs::setBadge(std::string_view value, std::string_view badge)
{
    if (!element_)
        return *this;
    // Set as new options, so the tabs are built again
    std::vector<Option> options = detail::readOptions(element_);
    for (Option& option : options)
        if (option.value == value)
            option.badge = std::string(badge);
    setOptions(options);
    return *this;
}

// --- Toggle ---

bool Toggle::checked() const
{
    return element_ && detail::flag(element_, "checked");
}

Toggle& Toggle::setChecked(bool checked)
{
    setAttribute("checked", checked ? "true" : "false");
    return *this;
}

Toggle& Toggle::setDisabled(bool disabled)
{
    if (element_)
        detail::setFlag(element_, "disabled", disabled);
    return *this;
}

Toggle& Toggle::onChange(std::function<void(bool checked)> handler)
{
    if (element_ && handler)
        listen(element_, Rml::EventId::Change, [element = element_, handler = std::move(handler)](Rml::Event& event) {
            if (event.GetTargetElement() == element)
                handler(event.GetParameter<bool>("checked", false));
        });
    return *this;
}

Switch::Switch(Rml::Element* parent, bool checked, std::string_view label) : Toggle(create(parent, "tm-switch"))
{
    setChecked(checked);
    if (!label.empty())
        setAttribute("label", label);
}

Checkbox::Checkbox(Rml::Element* parent, std::string_view label, bool checked) : Toggle(create(parent, "tm-checkbox"))
{
    if (!element_)
        return;
    setChecked(checked);
    detail::addText(element_, label);
}

Radio::Radio(Rml::Element* parent, std::string_view group, std::string_view value, std::string_view label, bool checked)
    : Toggle(create(parent, "tm-radio"))
{
    if (!element_)
        return;
    setAttribute("name", group);
    setAttribute("value", value);
    setChecked(checked);
    detail::addText(element_, label);
}

FilterChip::FilterChip(Rml::Element* parent, std::string_view text, bool checked, std::string_view icon)
    : Toggle(create(parent, "tm-chip"))
{
    if (!element_)
        return;
    if (!icon.empty())
        setAttribute("icon", icon);
    setChecked(checked);
    detail::addText(element_, text);
}

} // namespace tmui
