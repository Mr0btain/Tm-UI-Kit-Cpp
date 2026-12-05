#pragma once

#include "tmui/components/Button.hpp"
#include "tmui/components/Component.hpp"
#include "tmui/components/Selection.hpp"

#include <functional>
#include <string>
#include <string_view>

namespace Rml {
class Element;
}

namespace tmui {

struct PanelOptions {
    std::string title;
    std::string subtitle;
    /** A kit icon name or SVG path before the title */
    std::string icon;
};

/**
 * TmPanel: a card that groups things on a screen, with an optional title row. Put the content in it; buttons for the
 * right of the title row go in with addAction (slot="actions" in markup).
 *
 *     <tm-panel title="Customer" subtitle="Since 2021" icon="user">
 *         <tm-icon-button slot="actions" icon="edit-2" label="Edit"/>
 *         <p class="tm-body">Dana Whitfield</p>
 *     </tm-panel>
 */
class Panel : public Component {
public:
    Panel() = default;
    Panel(Rml::Element* parent, const PanelOptions& options);
    explicit Panel(Rml::Element* element) : Component(element) {}

    Panel& setTitle(std::string_view title);
    Panel& setSubtitle(std::string_view subtitle);
    /** Adds a button to the right of the title row */
    Button addAction(std::string_view text, const ButtonOptions& options, std::function<void()> onClick);
    /** Adds an icon button to the right of the title row */
    IconButton addIconAction(std::string_view icon, std::string_view label, std::function<void()> onClick);
};

/**
 * TmPaneHeader: the title row of a pane: icon, title and subtitle, and its own children (buttons) on the right.
 * sticky="true" puts it on glass, for pinning over a list that scrolls beneath it (TmStickyHeader).
 *
 *     <tm-pane-header title="Tickets" subtitle="12 open" icon="inbox"><tm-icon-button icon="plus" label="New"/></tm-pane-header>
 */
class PaneHeader : public Component {
public:
    PaneHeader() = default;
    PaneHeader(Rml::Element* parent, const PanelOptions& options, bool sticky = false);
    explicit PaneHeader(Rml::Element* element) : Component(element) {}

    PaneHeader& setTitle(std::string_view title);
    PaneHeader& setSubtitle(std::string_view subtitle);
};

struct PageHeaderOptions {
    std::string title;
    std::string subtitle;
    /** Shows a back button; onBack (or an action name with back="name" in markup) says what it does */
    bool back = false;
};

/**
 * TmPageHeader: the top of a page: an optional back button, a big title, and its own children (buttons) on the
 * right. back="true" shows the back button, back="name" also runs that action. Elements with slot="title" take the
 * title's place, for titles with a badge or a number.
 *
 *     <tm-page-header title="Records" subtitle="All of them" back="nav:back"><tm-button variant="secondary">Refresh</tm-button></tm-page-header>
 */
class PageHeader : public Component {
public:
    PageHeader() = default;
    PageHeader(Rml::Element* parent, const PageHeaderOptions& options);
    explicit PageHeader(Rml::Element* element) : Component(element) {}

    PageHeader& setTitle(std::string_view title);
    PageHeader& setSubtitle(std::string_view subtitle);
    /** Shows the back button and calls [handler] when it's pressed */
    PageHeader& onBack(std::function<void()> handler);
    /** Adds a button on the right */
    Button addAction(std::string_view text, const ButtonOptions& options, std::function<void()> onClick);
};

/** TmSectionLabel: a heading over a group of fields in a form or dialog. <p class="tm-section-label">Billing</p> */
Rml::Element* addSectionLabel(Rml::Element* parent, std::string_view text);

/**
 * TmScrollColumn: a column that scrolls when its content doesn't fit, with the kit's thin scrollbar. Give it a height
 * (or a flex size) or it never scrolls. <div class="tm-scroll-column" style="height: 96dp">
 */
Rml::Element* addScrollColumn(Rml::Element* parent);

struct ListRowOptions {
    std::string title;
    std::string subtitle;
    std::string icon;
    /** The accent bar and tint, for the open item of a list */
    bool selected = false;
    bool disabled = false;
};

/**
 * TmListRow: a row in a list or settings group: a leading icon (or elements with slot="leading"), title and subtitle,
 * and its own children on the right. It's clickable once it has an onClick, an action, or clickable="true".
 *
 *     <tm-list-row title="Dana Whitfield" subtitle="2 items" icon="user" selected="true" action="open-customer">
 *         <span class="tm-caption tm-muted">1 open</span>
 *     </tm-list-row>
 *
 * Put text on the right in an element: RmlUi doesn't draw bare text in a flex row
 */
class ListRow : public Component {
public:
    ListRow() = default;
    ListRow(Rml::Element* parent, const ListRowOptions& options);
    explicit ListRow(Rml::Element* element) : Component(element) {}

    ListRow& setTitle(std::string_view title);
    ListRow& setSubtitle(std::string_view subtitle);
    ListRow& setSelected(bool selected);
    ListRow& setDisabled(bool disabled);
    /** Makes the row clickable */
    ListRow& onClick(std::function<void()> handler);
    /** Where things on the right go (the row itself) */
    Rml::Element* trailing() const { return element_; }
};

/**
 * TmSwitchRow: a list row with a switch on the right; clicking anywhere on the row flips it, and it sends a change
 * event with a checked parameter like tm-switch. <tm-switch-row title="Remember login" icon="lock" checked="true"/>
 */
class SwitchRow : public Toggle {
public:
    SwitchRow() = default;
    SwitchRow(Rml::Element* parent, const ListRowOptions& options, bool checked);
    explicit SwitchRow(Rml::Element* element) : Toggle(element) {}
};

/**
 * TmTabs: tabs with an accent line under the open one, and an optional count after a tab's name (badge). They
 * scroll sideways when they don't fit.
 *
 *     <tm-tabs value="people">
 *         <tm-option value="people">People</tm-option>
 *         <tm-option value="items" badge="12">Items</tm-option>
 *     </tm-tabs>
 */
class Tabs : public Choice {
public:
    Tabs() = default;
    Tabs(Rml::Element* parent, const std::vector<Option>& tabs, std::string_view value);
    explicit Tabs(Rml::Element* element) : Choice(element) {}

    /** Sets or clears (empty) the count after a tab's name */
    Tabs& setBadge(std::string_view value, std::string_view badge);
};

} // namespace tmui
