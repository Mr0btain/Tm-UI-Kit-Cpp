#pragma once

#include "tmui/components/Button.hpp"
#include "tmui/components/Component.hpp"
#include "tmui/components/Selection.hpp"

#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace Rml {
class Element;
}

namespace tmui {

/**
 * A place in the app for the nav rail and bottom nav (TmNavItem): value tells them apart (like a route), label and
 * icon show. In markup: <tm-option value="files" icon="file-text">Files</tm-option>
 */
using NavItem = Option;

/**
 * TmNavRail: a glass side rail of places for wide windows; expanded shows the labels next to the icons. Elements with
 * slot="header" go above the places, slot="footer" ones at the bottom (like the signed-in user). Picking one sends a
 * change event with a value parameter.
 *
 *     <tm-nav-rail value="main" expanded="true">
 *         <tm-option value="main" icon="home">Main</tm-option>
 *         <tm-option value="files" icon="file-text">Files</tm-option>
 *         <tm-list-row slot="footer" title="Dana W." subtitle="Admin" icon="user"/>
 *     </tm-nav-rail>
 */
class NavRail : public Choice {
public:
    NavRail() = default;
    NavRail(Rml::Element* parent, const std::vector<NavItem>& items, std::string_view value, bool expanded = false);
    explicit NavRail(Rml::Element* element) : Choice(element) {}

    NavRail& setExpanded(bool expanded);
};

/** TmBottomNav: a glass bar of places along the bottom, for narrow windows. <tm-bottom-nav value="main">...options</tm-bottom-nav> */
class BottomNav : public Choice {
public:
    BottomNav() = default;
    BottomNav(Rml::Element* parent, const std::vector<NavItem>& items, std::string_view value);
    explicit BottomNav(Rml::Element* element) : Choice(element) {}
};

struct TopBarOptions {
    std::string title;
    std::string subtitle;
};

/**
 * TmTopBar: a glass bar across the top of a screen. Elements with slot="navigation" go before the title (a back or
 * menu button); its other children are the buttons on the right.
 *
 *     <tm-top-bar title="Main" subtitle="This device">
 *         <tm-icon-button slot="navigation" icon="sidebar" label="Show or hide the sidebar"/>
 *         <tm-icon-button icon="bell" label="Notifications"/>
 *     </tm-top-bar>
 */
class TopBar : public Component {
public:
    TopBar() = default;
    TopBar(Rml::Element* parent, const TopBarOptions& options);
    explicit TopBar(Rml::Element* element) : Component(element) {}

    TopBar& setTitle(std::string_view title);
    TopBar& setSubtitle(std::string_view subtitle);
    /** An icon button before the title */
    IconButton setNavigation(std::string_view icon, std::string_view label, std::function<void()> onClick);
    /** An icon button on the right */
    IconButton addAction(std::string_view icon, std::string_view label, std::function<void()> onClick);
};

/**
 * TmAppShell: the app's frame. On wide windows a nav rail on the left, which a button at its top expands to show the
 * labels, with the screen beside it; on narrow ones the screen with a bottom bar of places floating over it. It
 * follows the size class (tmui::App's tm-wide and tm-compact). It doesn't know about any navigation library: give it
 * the places and which one is open, and listen for picks.
 *
 *     <body>
 *         <tm-app-shell value="main">
 *             <tm-option value="main" icon="home">Main</tm-option>
 *             <tm-option value="settings" icon="settings">Settings</tm-option>
 *             <tm-list-row slot="footer" title="Dana W." icon="user"/>
 *             <div id="screen">...</div>
 *         </tm-app-shell>
 *     </body>
 *
 * The screen is its other children; slot="footer" ones go under the rail's places
 */
class AppShell : public Choice {
public:
    AppShell() = default;
    AppShell(Rml::Element* parent, const std::vector<NavItem>& items, std::string_view value);
    explicit AppShell(Rml::Element* element) : Choice(element) {}

    /** Adds an element for a screen, filling the space beside the rail (or above the bottom bar) */
    Rml::Element* addScreen();
    AppShell& setExpanded(bool expanded);
    bool expanded() const;
};

/**
 * TmStepper: the numbered steps of a form that's filled in order, like checking in a device. current is the step
 * being worked on (from 0); steps up to reachable (current if not set) can be opened. Picking one sends a change
 * event with the step's index as value.
 *
 *     <tm-stepper current="1" reachable="2"><tm-option>Open</tm-option><tm-option>Check</tm-option>...</tm-stepper>
 */
class Stepper : public Component {
public:
    Stepper() = default;
    Stepper(Rml::Element* parent, const std::vector<std::string>& steps, int current, int reachable = -1);
    explicit Stepper(Rml::Element* element) : Component(element) {}

    int current() const;
    Stepper& setCurrent(int index);
    /** The last step that can be opened; -1 for the current one */
    Stepper& setReachable(int index);
    /** Called with the step the user picked */
    Stepper& onSelect(std::function<void(int index)> handler);
};

} // namespace tmui
