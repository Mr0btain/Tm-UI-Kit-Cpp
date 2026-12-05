#include <tmui/Theme.hpp>
#include <tmui/theme/Tokens.hpp>

#include <RmlUi/Core.h>

#include <doctest/doctest.h>

#include <algorithm>

namespace {

std::string variable(const tmui::Theme& theme, const std::string& name)
{
    for (const auto& [key, value] : theme.variables()) {
        if (key == name)
            return value;
    }
    return {};
}

// Enough of a renderer for RmlUi to lay out and style documents without a window
class NullRenderer : public Rml::RenderInterface {
public:
    Rml::CompiledGeometryHandle CompileGeometry(Rml::Span<const Rml::Vertex>, Rml::Span<const int>) override { return 1; }
    void RenderGeometry(Rml::CompiledGeometryHandle, Rml::Vector2f, Rml::TextureHandle) override {}
    void ReleaseGeometry(Rml::CompiledGeometryHandle) override {}
    Rml::TextureHandle LoadTexture(Rml::Vector2i& dimensions, const Rml::String&) override
    {
        dimensions = {1, 1};
        return 1;
    }
    Rml::TextureHandle GenerateTexture(Rml::Span<const Rml::byte>, Rml::Vector2i) override { return 1; }
    void ReleaseTexture(Rml::TextureHandle) override {}
    void EnableScissorRegion(bool) override {}
    void SetScissorRegion(Rml::Rectanglei) override {}
};

} // namespace

TEST_CASE("the kit's palettes come from the tokens, in picker order")
{
    const auto& all = tmui::Palettes::all();
    REQUIRE(all.size() >= 3);
    CHECK(all[0].id == "bench");
    CHECK(all[1].id == "copper");
    CHECK(all[2].id == "mono");
    CHECK(tmui::Palettes::defaultPalette().id == "bench");
    CHECK(all[0].dark.isDark);
    CHECK_FALSE(all[0].light.isDark);
}

TEST_CASE("an unknown palette id falls back to the default")
{
    CHECK(tmui::Palettes::byId("copper").name == "Copper");
    CHECK(tmui::Palettes::byId("no-such-palette").id == "bench");
}

TEST_CASE("apps can add and replace palettes")
{
    tmui::Palette mine = tmui::Palettes::byId("mono");
    mine.id = "test-mine";
    mine.name = "Mine";
    mine.dark.accent.color = {255, 0, 0, 255};
    tmui::Palettes::add(mine);
    CHECK(tmui::Palettes::byId("test-mine").name == "Mine");

    mine.name = "Mine again";
    tmui::Palettes::add(mine);
    const auto& all = tmui::Palettes::all();
    CHECK(std::count_if(all.begin(), all.end(), [](const tmui::Palette& p) { return p.id == "test-mine"; }) == 1);
    CHECK(tmui::Palettes::byId("test-mine").name == "Mine again");
}

TEST_CASE("token alphas match Compose: TmTone.of soft alpha, and halves round up")
{
    const auto& bench = tmui::Palettes::byId("bench");
    // 0.16 * 255 = 40.8
    CHECK(bench.dark.accent.soft == tmui::Color{0x7c, 0xc4, 0xff, 41});
    // 0.70 * 255 = 178.5, rounds up like Skia
    CHECK(bench.light.glass == tmui::Color{255, 255, 255, 179});
    // Scrim is black at 0.6 dark and 0.32 light
    CHECK(bench.dark.scrim == tmui::Color{0, 0, 0, 153});
    CHECK(bench.light.scrim == tmui::Color{0, 0, 0, 82});
}

TEST_CASE("colors format as RCSS")
{
    CHECK(tmui::Color{0x7c, 0xc4, 0xff, 0x29}.rcss() == "#7cc4ff29");
    CHECK(tmui::Color{0, 0, 0, 255}.rcss() == "#000000ff");
}

TEST_CASE("fonts: Barlow is the default, System has no files, mono is JetBrains Mono")
{
    CHECK(tmui::Fonts::defaultFont().id == "barlow");
    CHECK(tmui::Fonts::byId("atkinson").family == "Atkinson Hyperlegible");
    CHECK(tmui::Fonts::byId("system").faces.empty());
    CHECK(tmui::Fonts::byId("nope").id == "barlow");
    CHECK(tmui::Fonts::mono().family == "JetBrains Mono");
    CHECK(tmui::Fonts::mono().faces.size() == 4);
}

TEST_CASE("theme variables follow the palette, mode and font")
{
    tmui::Theme theme;
    CHECK(variable(theme, "--tm-background") == "#14171bff");
    CHECK(variable(theme, "--tm-on-accent") == "#0b2236ff");
    CHECK(variable(theme, "--tm-font-text") == "Barlow");

    theme.setPalette("copper");
    theme.setDark(false);
    theme.setFont("atkinson");
    CHECK(variable(theme, "--tm-background") == "#f4efeaff");
    CHECK(variable(theme, "--tm-accent-soft") == "#9a55301f");
    CHECK(variable(theme, "--tm-font-text") == "Atkinson Hyperlegible");

    // Every color in Colors, and the font
    CHECK(theme.variables().size() == 11 + 5 * 4 + 1 + 1 + 1 + 15); // colors, tones, scrim, scrollbar, font, terminal
    CHECK(theme.terminalColors().isDark);
}

TEST_CASE("apply styles a document through the variables, and switches at runtime")
{
    NullRenderer renderer;
    Rml::SetRenderInterface(&renderer);
    REQUIRE(Rml::Initialise());
    Rml::Context* context = Rml::CreateContext("theme-test", {400, 300});
    REQUIRE(context);

    Rml::ElementDocument* document = context->LoadDocumentFromMemory(R"(
        <rml><head><style>
            body { --tm-background: #000000ff; background-color: var(--tm-background); }
            #card { background-color: var(--tm-surface-raised, #ff00ffff); }
        </style></head>
        <body><div id="card"/></body></rml>)");
    REQUIRE(document);

    tmui::Theme theme;
    theme.apply(context);
    context->Update();
    CHECK(document->GetProperty<Rml::Colourb>("background-color") == Rml::Colourb(0x14, 0x17, 0x1b, 255));
    CHECK(document->GetElementById("card")->GetProperty<Rml::Colourb>("background-color") ==
          Rml::Colourb(0x25, 0x2b, 0x33, 255));
    CHECK(document->IsClassSet("tm-dark"));
    CHECK(document->IsClassSet("tm-palette-bench"));
    CHECK_FALSE(document->IsClassSet("tm-solid"));

    theme.setPalette("mono");
    theme.setDark(false);
    theme.setReduceTransparency(true);
    theme.apply(context);
    context->Update();
    CHECK(document->GetProperty<Rml::Colourb>("background-color") == Rml::Colourb(0xf2, 0xf2, 0xf3, 255));
    CHECK(document->IsClassSet("tm-light"));
    CHECK_FALSE(document->IsClassSet("tm-dark"));
    CHECK(document->IsClassSet("tm-solid"));
    CHECK(document->IsClassSet("tm-palette-mono"));
    CHECK_FALSE(document->IsClassSet("tm-palette-bench"));

    Rml::Shutdown();
}
