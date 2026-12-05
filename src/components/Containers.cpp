#include "tmui/components/Containers.hpp"

#include "KitElement.hpp"
#include "tmui/Kit.hpp"

#include <RmlUi/Core.h>

namespace tmui {

namespace detail {

namespace {

/** Sets an element's text, hiding it when there's none */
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

/** Copies an attribute from one element to another, or removes it there */
void copyAttribute(const Rml::Element* from, Rml::Element* to, const char* name)
{
    if (const Rml::Variant* value = from->GetAttribute(name))
        to->SetAttribute(name, value->Get<Rml::String>());
    else
        to->RemoveAttribute(name);
}

/**
 * <tm-pane-header title subtitle icon sticky>: icon, a title over a subtitle, then its own children (buttons) on the
 * right
 */
class ElementPaneHeader final : public KitElement {
public:
    using KitElement::KitElement;

protected:
    Names watched() const override
    {
        static constexpr const char* names[] = {"icon"};
        return names;
    }

    void build() override
    {
        if (const std::string icon = attribute(this, "icon"); !icon.empty())
            addIcon(this, icon, "tm-gen tm-icon tm-pane-icon", firstOwnChild());
        Rml::Element* text = generated("div", "tm-pane-text");
        title_ = addElement(text, "p", "tm-pane-title");
        subtitle_ = addElement(text, "p", "tm-pane-subtitle");
    }

    void sync() override
    {
        setText(title_, attribute(this, "title"));
        setText(subtitle_, attribute(this, "subtitle"));
        SetClass("tm-glass", flag(this, "sticky"));
    }

private:
    Rml::Element* title_ = nullptr;
    Rml::Element* subtitle_ = nullptr;
};

/** <tm-panel title subtitle icon>: a card; with a title, a tm-pane-header first that takes the slot="actions" children */
class ElementPanel final : public KitElement {
public:
    using KitElement::KitElement;

protected:
    // The header row is only there with a title: built again when the title comes or goes, not when it changes
    Names watched() const override { return {}; }

    void OnAttributeChange(const Rml::ElementAttributes& changed) override
    {
        KitElement::OnAttributeChange(changed);
        if (changed.count("title") && attribute(this, "title").empty() == (header_ != nullptr))
            requestRebuild();
    }

    void build() override
    {
        header_ = nullptr;
        if (attribute(this, "title").empty())
            return;
        header_ = generated("tm-pane-header", "");
        fillSlot(header_, "actions");
    }

    void sync() override
    {
        if (!header_)
            return;
        for (const char* name : {"title", "subtitle", "icon"})
            copyAttribute(this, header_, name);
    }

private:
    Rml::Element* header_ = nullptr;
};

/** <tm-page-header title subtitle back>: a back button, a big title over a subtitle, then its own children */
class ElementPageHeader final : public KitElement {
public:
    using KitElement::KitElement;

protected:
    Names watched() const override
    {
        static constexpr const char* names[] = {"back"};
        return names;
    }

    void build() override
    {
        const std::string back = attribute(this, "back");
        if (!back.empty() && back != "false") {
            Rml::Element* button = generated("tm-icon-button", "tm-page-back");
            button->SetAttribute("icon", Rml::String("arrow-left"));
            button->SetAttribute("label", Rml::String("Back"));
            if (back != "true" && back != "back")
                button->SetAttribute("action", back);
        }
        Rml::Element* text = generated("div", "tm-page-text");
        Rml::Element* title = addElement(text, "div", "tm-page-title");
        title_ = hasSlotted("title") ? nullptr : addElement(title, "p", "tm-display");
        fillSlot(title, "title");
        subtitle_ = addElement(text, "p", "tm-body tm-muted tm-page-subtitle");
    }

    void sync() override
    {
        if (title_)
            setText(title_, attribute(this, "title"));
        setText(subtitle_, attribute(this, "subtitle"));
    }

private:
    Rml::Element* title_ = nullptr;
    Rml::Element* subtitle_ = nullptr;
};

/**
 * <tm-list-row title subtitle icon selected disabled clickable action> and <tm-switch-row ... checked>: the selection
 * bar, a leading icon or slot="leading" children, the text, then its own children. The switch row ends with a switch
 * that only shows the state; the row is what's clicked
 */
class ElementListRow final : public KitElement {
public:
    explicit ElementListRow(const Rml::String& tag) : KitElement(tag)
    {
        if (tag == "tm-switch-row")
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
        generated("div", "tm-list-bar");
        Rml::Element* leading = generated("div", "tm-list-leading");
        if (hasSlotted("leading"))
            fillSlot(leading, "leading");
        else if (const std::string icon = attribute(this, "icon"); !icon.empty())
            addIcon(leading, icon, "tm-icon tm-list-icon");
        else
            leading->SetProperty("display", "none");
        Rml::Element* text = generated("div", "tm-list-text");
        title_ = addElement(text, "p", "tm-list-title");
        subtitle_ = addElement(text, "p", "tm-list-subtitle");
        switch_ = nullptr;
        if (GetTagName() == "tm-switch-row")
            switch_ = generated("tm-switch", "tm-list-switch", true);
    }

    void sync() override
    {
        setText(title_, attribute(this, "title"));
        setText(subtitle_, attribute(this, "subtitle"));
        SetClass("tm-selected", flag(this, "selected"));
        const bool disabled = flag(this, "disabled");
        SetClass("tm-disabled", disabled);
        SetClass("tm-clickable", switch_ || flag(this, "clickable") || GetAttribute("action"));
        if (switch_) {
            switch_->SetAttribute("checked", Rml::String(flag(this, "checked") ? "true" : "false"));
            SetClass("tm-checked", flag(this, "checked"));
        }
    }

private:
    void flip()
    {
        if (isDisabled(this))
            return;
        const bool checked = !flag(this, "checked");
        SetAttribute("checked", Rml::String(checked ? "true" : "false"));
        DispatchEvent(Rml::EventId::Change, {{"checked", Rml::Variant(checked)}});
    }

    Rml::Element* title_ = nullptr;
    Rml::Element* subtitle_ = nullptr;
    Rml::Element* switch_ = nullptr;
};

} // namespace

void registerContainers()
{
    static Rml::ElementInstancerGeneric<ElementPaneHeader> paneHeader;
    static Rml::ElementInstancerGeneric<ElementPanel> panel;
    static Rml::ElementInstancerGeneric<ElementPageHeader> pageHeader;
    static Rml::ElementInstancerGeneric<ElementListRow> listRow;
    Rml::Factory::RegisterElementInstancer("tm-pane-header", &paneHeader);
    Rml::Factory::RegisterElementInstancer("tm-panel", &panel);
    Rml::Factory::RegisterElementInstancer("tm-page-header", &pageHeader);
    Rml::Factory::RegisterElementInstancer("tm-list-row", &listRow);
    Rml::Factory::RegisterElementInstancer("tm-switch-row", &listRow);
}

} // namespace detail

namespace {

void setOptional(Component& component, const char* name, const std::string& value)
{
    if (value.empty())
        component.removeAttribute(name);
    else
        component.setAttribute(name, value);
}

} // namespace

// --- Panel ---

Panel::Panel(Rml::Element* parent, const PanelOptions& options) : Component(create(parent, "tm-panel"))
{
    setOptional(*this, "title", options.title);
    setOptional(*this, "subtitle", options.subtitle);
    setOptional(*this, "icon", options.icon);
}

Panel& Panel::setTitle(std::string_view title)
{
    setOptional(*this, "title", std::string(title));
    return *this;
}

Panel& Panel::setSubtitle(std::string_view subtitle)
{
    setOptional(*this, "subtitle", std::string(subtitle));
    return *this;
}

Button Panel::addAction(std::string_view text, const ButtonOptions& options, std::function<void()> onClick)
{
    Button button(element_, text, options);
    button.setAttribute("slot", "actions");
    button.onClick(std::move(onClick));
    return button;
}

IconButton Panel::addIconAction(std::string_view icon, std::string_view label, std::function<void()> onClick)
{
    IconButton button(element_, icon, label);
    button.setAttribute("slot", "actions");
    button.onClick(std::move(onClick));
    return button;
}

// --- PaneHeader ---

PaneHeader::PaneHeader(Rml::Element* parent, const PanelOptions& options, bool sticky)
    : Component(create(parent, "tm-pane-header"))
{
    setOptional(*this, "title", options.title);
    setOptional(*this, "subtitle", options.subtitle);
    setOptional(*this, "icon", options.icon);
    if (sticky)
        setAttribute("sticky", "true");
}

PaneHeader& PaneHeader::setTitle(std::string_view title)
{
    setAttribute("title", title);
    return *this;
}

PaneHeader& PaneHeader::setSubtitle(std::string_view subtitle)
{
    setOptional(*this, "subtitle", std::string(subtitle));
    return *this;
}

// --- PageHeader ---

PageHeader::PageHeader(Rml::Element* parent, const PageHeaderOptions& options)
    : Component(create(parent, "tm-page-header"))
{
    setAttribute("title", options.title);
    setOptional(*this, "subtitle", options.subtitle);
    if (options.back)
        setAttribute("back", "true");
}

PageHeader& PageHeader::setTitle(std::string_view title)
{
    setAttribute("title", title);
    return *this;
}

PageHeader& PageHeader::setSubtitle(std::string_view subtitle)
{
    setOptional(*this, "subtitle", std::string(subtitle));
    return *this;
}

PageHeader& PageHeader::onBack(std::function<void()> handler)
{
    if (!element_ || !handler)
        return *this;
    if (!detail::flag(element_, "back"))
        setAttribute("back", "true");
    // On the header, since the button is made again when back= changes
    listen(element_, Rml::EventId::Click, [handler = std::move(handler)](Rml::Event& event) {
        for (Rml::Element* e = event.GetTargetElement(); e; e = e->GetParentNode()) {
            if (e->IsClassSet("tm-page-back")) {
                if (!isDisabled(e))
                    handler();
                return;
            }
        }
    });
    return *this;
}

Button PageHeader::addAction(std::string_view text, const ButtonOptions& options, std::function<void()> onClick)
{
    Button button(element_, text, options);
    button.onClick(std::move(onClick));
    return button;
}

Rml::Element* addSectionLabel(Rml::Element* parent, std::string_view text)
{
    if (!parent)
        return nullptr;
    Rml::Element* label = detail::addElement(parent, "p", "tm-section-label");
    detail::addText(label, text);
    return label;
}

Rml::Element* addScrollColumn(Rml::Element* parent)
{
    return parent ? detail::addElement(parent, "div", "tm-scroll-column") : nullptr;
}

// --- ListRow ---

namespace {

void applyRow(Component& row, const ListRowOptions& options)
{
    row.setAttribute("title", options.title);
    setOptional(row, "subtitle", options.subtitle);
    setOptional(row, "icon", options.icon);
    if (options.selected)
        row.setAttribute("selected", "true");
    if (options.disabled)
        row.setAttribute("disabled", "disabled");
}

} // namespace

ListRow::ListRow(Rml::Element* parent, const ListRowOptions& options) : Component(create(parent, "tm-list-row"))
{
    if (element_)
        applyRow(*this, options);
}

ListRow& ListRow::setTitle(std::string_view title)
{
    setAttribute("title", title);
    return *this;
}

ListRow& ListRow::setSubtitle(std::string_view subtitle)
{
    setOptional(*this, "subtitle", std::string(subtitle));
    return *this;
}

ListRow& ListRow::setSelected(bool selected)
{
    setAttribute("selected", selected ? "true" : "false");
    return *this;
}

ListRow& ListRow::setDisabled(bool disabled)
{
    if (element_)
        detail::setFlag(element_, "disabled", disabled);
    return *this;
}

ListRow& ListRow::onClick(std::function<void()> handler)
{
    if (!element_ || !handler)
        return *this;
    setAttribute("clickable", "true");
    tmui::onClick(element_, std::move(handler));
    return *this;
}

SwitchRow::SwitchRow(Rml::Element* parent, const ListRowOptions& options, bool checked)
    : Toggle(create(parent, "tm-switch-row"))
{
    if (!element_)
        return;
    applyRow(*this, options);
    setChecked(checked);
}

} // namespace tmui
