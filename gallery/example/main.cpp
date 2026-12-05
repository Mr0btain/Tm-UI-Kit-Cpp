// An app's gallery: the kit's sections, then the app's own component (a ticket card built from kit parts) in each of
// its states, with a palette of the app's own in the picker. Copy this into an app to start its gallery.
#include <tmui/Gallery.hpp>
#include <tmui/tmui.hpp>

#include <RmlUi/Core.h>
#include <SDL3/SDL_main.h>

TMUI_DECLARE_RESOURCES(example)

namespace {

/** Bench with a green accent: an app's palette starts from one of the kit's and changes what it needs */
tmui::Palette forest()
{
    tmui::Palette palette = tmui::Palettes::byId("bench");
    palette.id = "forest";
    palette.name = "Forest";
    palette.description = "Bench with a green accent";
    palette.dark.accent = {.color = {110, 207, 151}, .on = {10, 30, 18}, .soft = {110, 207, 151, 41}};
    palette.light.accent = {.color = {30, 122, 70}, .on = {255, 255, 255}, .soft = {30, 122, 70, 31}};
    return palette;
}

/** The app's component: a ticket as a card of kit parts, styled by example.rcss with the kit's variables only */
Rml::Element* addTicketCard(Rml::Element* parent, const std::string& number, const std::string& title,
    const std::string& state, tmui::ToneName tone)
{
    Rml::Element* card = parent->AppendChild(parent->GetOwnerDocument()->CreateElement("div"));
    card->SetClassNames("tm-surface ticket-card");
    card->SetInnerRML("<div class=\"ticket-head\"><p class=\"tm-caption tm-muted ticket-number\">" + tmui::escapeRml(number) +
                      "</p></div><p class=\"tm-subtitle\">" + tmui::escapeRml(title) + "</p>");
    tmui::Badge(card->GetFirstChild(), state, {.tone = tone});
    tmui::addKeyValue(card, "Customer", "Dana Whitfield");
    tmui::Button(card, "Open", {.variant = tmui::Variant::Secondary, .size = tmui::Size::Small});
    return card;
}

} // namespace

int main(int argc, char** argv)
{
    tmui::Resources::mount("example", TMUI_RESOURCES(example));
    tmui::Palettes::add(forest());

    tmui::GalleryOptions options;
    options.windowTitle = "Example app gallery";
    options.appName = "Tm-UI-Kit example gallery";
    options.stylesheets = {"example://example.rcss"};
    options.extraSections.push_back({
        .id = "tickets",
        .title = "Ticket cards",
        .description = "This app's own component, built from kit parts",
        .build =
            [](Rml::Element* section, tmui::App&) {
                Rml::Element* states = tmui::addSpecimen(section, "Open, waiting and done");
                addTicketCard(states, "#1042", "Replace the screen", "Open", tmui::ToneName::Accent);
                addTicketCard(states, "#1043", "Battery swells", "Waiting", tmui::ToneName::Warning);
                addTicketCard(states, "#1044", "Won't charge", "Done", tmui::ToneName::Success);
                Rml::Element* long_ = tmui::addSpecimen(section, "A long title wraps");
                addTicketCard(long_, "#1045", "Screen flickers after the last update, only when it's cold", "Open",
                    tmui::ToneName::Accent);
            },
    });
    return tmui::runGallery(argc, argv, options);
}
