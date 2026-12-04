#include "tmui/components/Menu.hpp"

#include "Elements.hpp"
#include "tmui/Kit.hpp"

#include <RmlUi/Core.h>

#include <algorithm>
#include <memory>

namespace tmui {

namespace {

std::string itemRml(const MenuItem& item, size_t index)
{
    std::string classes = "tm-menu-item tm-clickable";
    if (item.selected)
        classes += " tm-selected";
    if (item.destructive)
        classes += " tm-destructive";
    if (!item.enabled)
        classes += " tm-disabled";

    std::string rml = "<div class=\"" + classes + "\" id=\"tm-menu-item-" + std::to_string(index) + "\"><div class=\"tm-tint\"/>";
    if (item.dot)
        rml += std::string("<tm-dot tone=\"") + toString(*item.dot) + "\"/>";
    else if (!item.icon.empty())
        rml += "<svg class=\"tm-icon\" src=\"" + escapeRml(detail::iconSource(item.icon)) + "\"/>";
    rml += "<span class=\"tm-menu-text\">" + escapeRml(item.text) + "</span>";
    if (!item.trailingText.empty())
        rml += "<span class=\"tm-menu-trailing\">" + escapeRml(item.trailingText) + "</span>";
    if (item.selected)
        rml += "<svg class=\"tm-icon tm-menu-check\" src=\"tm://icons/check.svg\"/>";
    return rml + "</div>";
}

/** Below the anchor, or above when it doesn't fit below and there's more room above; kept inside the window */
void place(Rml::Element* panel, Rml::Element* anchor, const MenuOptions& options)
{
    Rml::Context* context = panel->GetContext();
    const float dp = context->GetDensityIndependentPixelRatio();
    const Rml::Vector2f window(context->GetDimensions());
    const float margin = 8.f * dp;

    const Rml::Vector2f anchorAt = anchor->GetAbsoluteOffset(Rml::BoxArea::Border);
    const Rml::Vector2f anchorSize = anchor->GetBox().GetSize(Rml::BoxArea::Border);
    const Rml::Vector2f size = panel->GetBox().GetSize(Rml::BoxArea::Border);
    const float offsetY = options.offsetY * dp;

    const float below = window.y - (anchorAt.y + anchorSize.y + offsetY) - margin;
    const float above = anchorAt.y - offsetY - margin;
    const bool up = size.y > below && above > below;
    const float room = std::max(up ? above : below, 48.f * dp);

    float x = anchorAt.x + options.offsetX * dp;
    x = std::max(margin, std::min(x, window.x - size.x - margin));
    const float height = std::min(size.y, room);
    const float y = up ? anchorAt.y - offsetY - height : anchorAt.y + anchorSize.y + offsetY;

    panel->SetProperty("left", std::to_string(x) + "px");
    panel->SetProperty("top", std::to_string(y) + "px");
    panel->SetProperty("max-height", std::to_string(room) + "px");
}

std::vector<Rml::Element*> enabledItems(Rml::Element* panel)
{
    Rml::ElementList items;
    panel->QuerySelectorAll(items, ".tm-menu-item");
    items.erase(std::remove_if(items.begin(), items.end(), [](Rml::Element* e) { return e->IsClassSet("tm-disabled"); }),
        items.end());
    return items;
}

} // namespace

Overlay openMenu(Rml::Element* anchor, std::vector<MenuItem> items, MenuOptions options)
{
    if (!anchor || !anchor->GetContext())
        return {};
    Rml::Context* context = anchor->GetContext();

    std::string rml = "<div class=\"tm-overlay-panel tm-menu tm-glass\" style=\"min-width: " +
                      std::to_string(options.minWidth) + "dp\"><div class=\"tm-noise\"/>";
    for (size_t i = 0; i < items.size(); ++i)
        rml += itemRml(items[i], i);
    rml += "</div>";

    OverlayOptions overlayOptions;
    overlayOptions.bodyClass = "tm-menu-layer";
    overlayOptions.outside = OutsideDismiss::Press;
    overlayOptions.closeOnResize = true;
    overlayOptions.onDismiss = std::move(options.onDismiss);
    overlayOptions.onClose = std::move(options.onClose);
    Overlay overlay = Overlay::open(context, rml, std::move(overlayOptions));
    Rml::Element* panel = overlay.panel();
    if (!panel)
        return overlay;

    overlay.document()->UpdateDocument();
    place(panel, anchor, options);

    auto shared = std::make_shared<std::vector<MenuItem>>(std::move(items));
    listen(panel, Rml::EventId::Click, [overlay, shared](Rml::Event& event) mutable {
        for (Rml::Element* e = event.GetTargetElement(); e; e = e->GetParentNode()) {
            if (!e->IsClassSet("tm-menu-item"))
                continue;
            if (e->IsClassSet("tm-disabled"))
                return;
            const size_t index = size_t(std::stoul(e->GetId().substr(std::string("tm-menu-item-").size())));
            const auto onClick = index < shared->size() ? (*shared)[index].onClick : nullptr;
            overlay.close();
            if (onClick)
                onClick();
            return;
        }
    });

    listen(panel, Rml::EventId::Keydown, [panel](Rml::Event& event) {
        const auto key = Rml::Input::KeyIdentifier(event.GetParameter<int>("key_identifier", 0));
        if (key != Rml::Input::KI_UP && key != Rml::Input::KI_DOWN && key != Rml::Input::KI_HOME &&
            key != Rml::Input::KI_END)
            return;
        const std::vector<Rml::Element*> items = enabledItems(panel);
        if (items.empty())
            return;
        const auto current = std::find(items.begin(), items.end(), panel->GetContext()->GetFocusElement());
        const int count = int(items.size());
        int next = 0;
        if (key == Rml::Input::KI_HOME)
            next = 0;
        else if (key == Rml::Input::KI_END)
            next = count - 1;
        else if (current == items.end())
            next = key == Rml::Input::KI_DOWN ? 0 : count - 1;
        else
            next = (int(current - items.begin()) + (key == Rml::Input::KI_DOWN ? 1 : count - 1)) % count;
        items[size_t(next)]->Focus(true);
        items[size_t(next)]->ScrollIntoView(Rml::ScrollAlignment::Nearest);
        event.StopPropagation();
    });

    // Focus the current choice, or the first item, so the keys work straight away
    const std::vector<Rml::Element*> enabled = enabledItems(panel);
    Rml::Element* first = nullptr;
    for (Rml::Element* item : enabled)
        if (item->IsClassSet("tm-selected") && !first)
            first = item;
    if (!first && !enabled.empty())
        first = enabled.front();
    if (first)
        focus(first);

    return overlay;
}

} // namespace tmui
