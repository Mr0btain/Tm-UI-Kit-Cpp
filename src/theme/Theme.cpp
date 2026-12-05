#include "tmui/Theme.hpp"
#include "tmui/theme/Tokens.hpp"

#include "../core/KitState.hpp"

#include <RmlUi/Core/Context.h>
#include <RmlUi/Core/ElementDocument.h>

#include <algorithm>
#include <cstdio>

namespace tmui {

std::string Color::rcss() const
{
    char text[10];
    std::snprintf(text, sizeof(text), "#%02x%02x%02x%02x", r, g, b, a);
    return text;
}

// --- Palettes ---

namespace {

std::vector<Palette>& paletteList()
{
    static std::vector<Palette> list = [] {
        std::vector<Palette> palettes;
        for (const tokens::PaletteData& data : tokens::palettes)
            palettes.push_back({data.id, data.name, data.description, data.dark, data.light});
        return palettes;
    }();
    return list;
}

} // namespace

const std::vector<Palette>& Palettes::all() { return paletteList(); }

void Palettes::add(Palette palette)
{
    auto& list = paletteList();
    auto existing = std::find_if(list.begin(), list.end(), [&](const Palette& p) { return p.id == palette.id; });
    if (existing != list.end())
        *existing = std::move(palette);
    else
        list.push_back(std::move(palette));
}

const Palette& Palettes::byId(std::string_view id)
{
    const auto& list = paletteList();
    auto found = std::find_if(list.begin(), list.end(), [&](const Palette& p) { return p.id == id; });
    return found != list.end() ? *found : defaultPalette();
}

const Palette& Palettes::defaultPalette() { return paletteList().front(); }

// --- Theme ---

Theme::Theme(ThemeSettings settings) : settings_(std::move(settings)) {}

std::vector<std::pair<std::string, std::string>> Theme::variables() const
{
    const Colors& c = colors();
    std::vector<std::pair<std::string, std::string>> vars;
    // Names match tools/gen_tokens.py, which writes the defaults into tm-tokens.rcss
    auto color = [&](const char* name, const Color& value) { vars.emplace_back(name, value.rcss()); };
    auto tone = [&](const char* name, const Tone& value) {
        const std::string base = name;
        vars.emplace_back("--tm-" + base, value.color.rcss());
        vars.emplace_back("--tm-on-" + base, value.on.rcss());
        vars.emplace_back("--tm-" + base + "-soft", value.soft.rcss());
        // TmNotice's border: the tone at 30%
        vars.emplace_back("--tm-" + base + "-line", Color{value.color.r, value.color.g, value.color.b, 77}.rcss());
    };
    color("--tm-background", c.background);
    color("--tm-glow", c.glow);
    color("--tm-glass", c.glass);
    color("--tm-surface", c.surface);
    color("--tm-surface-raised", c.surfaceRaised);
    color("--tm-surface-sunken", c.surfaceSunken);
    color("--tm-hairline", c.hairline);
    color("--tm-outline", c.outline);
    color("--tm-text", c.text);
    color("--tm-text-muted", c.textMuted);
    color("--tm-text-faint", c.textFaint);
    tone("accent", c.accent);
    tone("success", c.success);
    tone("warning", c.warning);
    tone("danger", c.danger);
    tone("neutral", c.neutral);
    color("--tm-scrim", c.scrim);
    // TmScrollbar: textFaint at half alpha while idle
    color("--tm-scrollbar", {c.textFaint.r, c.textFaint.g, c.textFaint.b, 128});
    vars.emplace_back("--tm-font-text", font().family);
    // TmTheme.terminal: the palette's dark colors whatever the mode (tools/gen_tokens.py writes the same defaults)
    const Colors& t = terminalColors();
    color("--tm-terminal-background", t.background);
    color("--tm-terminal-surface-sunken", t.surfaceSunken);
    color("--tm-terminal-hairline", t.hairline);
    color("--tm-terminal-text", t.text);
    color("--tm-terminal-text-muted", t.textMuted);
    color("--tm-terminal-text-faint", t.textFaint);
    for (const auto& [name, value] : {std::pair<const char*, const Tone*>{"accent", &t.accent}, {"success", &t.success},
             {"warning", &t.warning}, {"danger", &t.danger}}) {
        vars.emplace_back(std::string("--tm-terminal-") + name, value->color.rcss());
        vars.emplace_back(std::string("--tm-terminal-") + name + "-soft", value->soft.rcss());
    }
    color("--tm-terminal-on-warning", t.warning.on);
    return vars;
}

void Theme::apply(Rml::ElementDocument* document) const
{
    if (!document)
        return;
    for (const auto& [name, value] : variables())
        document->SetProperty(name, value);

    document->SetClass("tm-dark", settings_.dark);
    document->SetClass("tm-light", !settings_.dark);
    document->SetClass("tm-solid", settings_.reduceTransparency);

    // One tm-palette-<id> class, for app styles that differ by palette
    const std::string current = "tm-palette-" + palette().id;
    for (const Palette& p : Palettes::all()) {
        const std::string name = "tm-palette-" + p.id;
        document->SetClass(name, name == current);
    }
}

void Theme::apply(Rml::Context* context) const
{
    if (!context)
        return;
    // Remembered, so documents opened later (dialogs, menus) get the same theme
    detail::stateOf(context).theme = *this;
    for (int i = 0; i < context->GetNumDocuments(); ++i)
        apply(context->GetDocument(i));
}

} // namespace tmui
