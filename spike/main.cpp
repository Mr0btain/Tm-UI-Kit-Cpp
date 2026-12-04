// The spike: glass blur, type, buttons, text fields with IME, touch, and (Phase 1) the theme switching at runtime.
//
//   tm-spike                          open the window
//   tm-spike --palette copper --font atkinson --light --solid
//                                     start with that palette, font, light mode, reduce transparency on
//   tm-spike --simulate-touch         mouse sends touch events, to try drag scrolling without a touch screen
//   tm-spike --screenshot out.png     draw a few frames, save the last one, exit
//   tm-spike --scroll 900             start with the list scrolled down by that many dp (for screenshots)
//   tm-spike --bench                  scroll the list under the glass without vsync, report frame times, exit
//   tm-spike --selftest [dir]         drive the UI with SDL events, check the results, save screenshots to dir

#include "SelfTest.hpp"

#include <tmui/Assets.hpp>
#include <tmui/Theme.hpp>
#include <tmui/Window.hpp>

#include <RmlUi/Core.h>
#include <RmlUi/Debugger.h>

#include <SDL3/SDL.h>
// SDL3 entry point handling (needed on some platforms, harmless elsewhere)
#include <SDL3/SDL_main.h>

#include <algorithm>
#include <chrono>
#include <memory>
#include <cstdio>
#include <string>
#include <vector>

namespace {

struct Options {
    std::string screenshot;
    bool bench = false;
    bool simulateTouch = false;
    bool selftest = false;
    std::string selftestDir;
    float scroll = 0;
    tmui::ThemeSettings theme;
};

Options parseArgs(int argc, char** argv)
{
    Options options;
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        const bool hasValue = i + 1 < argc;
        if (arg == "--screenshot" && hasValue)
            options.screenshot = argv[++i];
        else if (arg == "--bench")
            options.bench = true;
        else if (arg == "--light")
            options.theme.dark = false;
        else if (arg == "--solid")
            options.theme.reduceTransparency = true;
        else if (arg == "--palette" && hasValue)
            options.theme.palette = argv[++i];
        else if (arg == "--font" && hasValue)
            options.theme.font = argv[++i];
        else if (arg == "--scroll" && hasValue)
            options.scroll = std::stof(argv[++i]);
        else if (arg == "--selftest") {
            options.selftest = true;
            if (hasValue && argv[i + 1][0] != '-')
                options.selftestDir = argv[++i];
        }
        else if (arg == "--simulate-touch")
            options.simulateTouch = true;
    }
    return options;
}

const std::string uiDir = TMUI_SPIKE_UI_DIR;

// Rows for the list that scrolls under the glass header
void addTickets(Rml::ElementDocument* document)
{
    Rml::Element* list = document->GetElementById("tickets");
    const char* names[] = {"Brake pads", "Oil change", "Alignment", "Tire rotation", "Diagnostics", "Battery swap"};
    const char* badges[] = {"accent\">Open", "success\">Ready", "danger\">Overdue"};
    std::string rml;
    for (int i = 0; i < 40; ++i) {
        char row[512];
        std::snprintf(row, sizeof(row),
            "<div class=\"tm-surface ticket\">"
            "<span class=\"tm-numeric-large\">#%04d</span>"
            "<div class=\"grow\"><p class=\"tm-label\">%s</p><p class=\"tm-caption tm-muted\">Bay %d, booked %d:%02d</p></div>"
            "<span class=\"badge %s</span>"
            "<span class=\"tm-numeric\">$%d.%02d</span>"
            "</div>",
            1042 + i, names[i % 6], 1 + i % 4, 8 + i % 9, (i * 15) % 60, badges[i % 3], 40 + (i * 37) % 400, (i * 13) % 100);
        rml += row;
    }
    list->SetInnerRML(rml);
}

// One segmented button per palette and per font, from the registries, so app-added ones show up too
void addPickers(Rml::ElementDocument* document)
{
    std::string palettes;
    for (const tmui::Palette& palette : tmui::Palettes::all())
        palettes += "<button class=\"tm-clickable\" data-action=\"palette:" + palette.id + "\"><div class=\"tm-tint\"/><span>" +
                    palette.name + "</span></button>";
    document->GetElementById("palette-picker")->SetInnerRML(palettes);

    std::string fonts;
    for (const tmui::Font& font : tmui::Fonts::all())
        fonts += "<button class=\"tm-clickable\" data-action=\"font:" + font.id + "\"><div class=\"tm-tint\"/><span>" +
                 font.name + "</span></button>";
    document->GetElementById("font-picker")->SetInnerRML(fonts);
}

// Handles the pickers: data-action="palette:<id>", "font:<id>", "mode:dark|light", "glass:on|off"
class ThemeControls : public Rml::EventListener {
public:
    ThemeControls(Rml::Context* context, Rml::ElementDocument* document, tmui::Theme& theme)
        : context_(context), document_(document), theme_(theme)
    {}

    void ProcessEvent(Rml::Event& event) override
    {
        for (Rml::Element* element = event.GetTargetElement(); element; element = element->GetParentNode()) {
            const Rml::String action = element->GetAttribute<Rml::String>("data-action", "");
            if (action.empty())
                continue;
            const auto colon = action.find(':');
            const std::string kind = action.substr(0, colon);
            const std::string value = colon == std::string::npos ? "" : action.substr(colon + 1);
            if (kind == "palette")
                theme_.setPalette(value);
            else if (kind == "font")
                theme_.setFont(value);
            else if (kind == "mode")
                theme_.setDark(value == "dark");
            else if (kind == "glass")
                theme_.setReduceTransparency(value == "off");
            refresh();
            return;
        }
    }

    // Applies the theme and marks the picked buttons
    void refresh()
    {
        theme_.apply(context_);
        const tmui::ThemeSettings& s = theme_.settings();
        const std::string picked[] = {
            "palette:" + theme_.palette().id,
            "font:" + theme_.font().id,
            s.dark ? "mode:dark" : "mode:light",
            s.reduceTransparency ? "glass:off" : "glass:on",
        };
        Rml::ElementList buttons;
        document_->QuerySelectorAll(buttons, ".segmented button");
        for (Rml::Element* button : buttons) {
            const Rml::String action = button->GetAttribute<Rml::String>("data-action", "");
            button->SetClass("selected", std::find(std::begin(picked), std::end(picked), action) != std::end(picked));
        }
    }

private:
    Rml::Context* context_;
    Rml::ElementDocument* document_;
    tmui::Theme& theme_;
};

void printBench(std::vector<double>& frameMs)
{
    std::sort(frameMs.begin(), frameMs.end());
    double total = 0;
    for (double ms : frameMs)
        total += ms;
    const auto at = [&](double p) { return frameMs[std::min(frameMs.size() - 1, size_t(p * double(frameMs.size())))]; };
    std::printf("bench: %zu frames, mean %.2f ms, p50 %.2f ms, p95 %.2f ms, p99 %.2f ms, max %.2f ms\n", frameMs.size(),
        total / double(frameMs.size()), at(0.50), at(0.95), at(0.99), frameMs.back());
}

} // namespace

int main(int argc, char** argv)
{
    const Options options = parseArgs(argc, argv);

    if (options.simulateTouch)
        SDL_SetHint(SDL_HINT_MOUSE_TOUCH_EVENTS, "1");

    tmui::WindowOptions windowOptions;
    windowOptions.title = "Tm-UI-Kit-Cpp spike";
    windowOptions.vsync = !options.bench;
    auto window = tmui::Window::create(windowOptions);
    if (!window)
        return 1;

    Rml::SetSystemInterface(window->systemInterface());
    Rml::SetRenderInterface(window->renderInterface());
    Rml::Initialise();

    if (!tmui::Fonts::load(tmui::assetsDir() + "/fonts")) {
        std::fprintf(stderr, "Couldn't load the fonts from %s/fonts\n", tmui::assetsDir().c_str());
        return 1;
    }

    Rml::Context* context = Rml::CreateContext("main", {window->pixelWidth(), window->pixelHeight()});
    context->SetDensityIndependentPixelRatio(window->dpRatio());
    Rml::Debugger::Initialise(context);

    Rml::ElementDocument* document = context->LoadDocument(uiDir + "/spike.rml");
    if (!document) {
        std::fprintf(stderr, "Couldn't load %s/spike.rml\n", uiDir.c_str());
        return 1;
    }
    addTickets(document);
    addPickers(document);

    char info[160];
    std::snprintf(info, sizeof(info), "%s renderer, %s video, %.2fx scale", window->rendererName(), SDL_GetCurrentVideoDriver(),
        double(window->dpRatio()));
    document->GetElementById("renderer-info")->SetInnerRML(info);

    tmui::Theme theme(options.theme);
    ThemeControls controls(context, document, theme);
    document->AddEventListener(Rml::EventId::Click, &controls);
    controls.refresh();
    document->Show();

    // F8 opens RmlUi's debugger
    struct DebuggerKey : Rml::EventListener {
        void ProcessEvent(Rml::Event& event) override
        {
            if (event.GetParameter<int>("key_identifier", 0) == Rml::Input::KI_F8)
                Rml::Debugger::SetVisible(!Rml::Debugger::IsVisible());
        }
    } debuggerKey;
    document->AddEventListener(Rml::EventId::Keydown, &debuggerKey);

    std::unique_ptr<SelfTest> selftest;
    if (options.selftest)
        selftest = std::make_unique<SelfTest>(window->sdlWindow(), context, document, theme, options.selftestDir);

    Rml::Element* scroller = document->GetElementById("scroller");
    const bool automated = !options.screenshot.empty() || options.bench || options.selftest;
    constexpr int screenshotFrame = 30;
    constexpr int benchWarmup = 30;
    constexpr int benchFrames = 600;
    std::vector<double> frameMs;
    int exitCode = 0;

    for (int frame = 0;; ++frame) {
        std::string selftestShot;
        if (selftest) {
            if (selftest->done()) {
                exitCode = selftest->report() == 0 ? 0 : 1;
                break;
            }
            selftestShot = selftest->beforeFrame();
        }

        if (!window->processEvents(context, !automated))
            break;

        if (frame == 1 && options.scroll > 0)
            scroller->SetScrollTop(options.scroll * context->GetDensityIndependentPixelRatio());

        if (options.bench) {
            // Scroll down and back so the blur has new content under it every frame
            const float range = scroller->GetScrollHeight() - scroller->GetClientHeight();
            const float t = float(frame % 240) / 240.f;
            scroller->SetScrollTop(range * (t < 0.5f ? t * 2.f : 2.f - t * 2.f));
        }

        const auto start = std::chrono::steady_clock::now();
        context->Update();
        window->beginFrame();
        context->Render();

        const bool takeScreenshot = !options.screenshot.empty() && frame == screenshotFrame;
        const bool saved = window->endFrame(takeScreenshot ? options.screenshot : selftestShot);
        const auto end = std::chrono::steady_clock::now();

        if (takeScreenshot) {
            if (saved) {
                std::printf("Saved %s\n", options.screenshot.c_str());
            } else {
                std::fprintf(stderr, "Couldn't save a screenshot with this renderer\n");
                exitCode = 1;
            }
            break;
        }

        if (options.bench && frame >= benchWarmup) {
            frameMs.push_back(std::chrono::duration<double, std::milli>(end - start).count());
            if (frameMs.size() == benchFrames) {
                printBench(frameMs);
                break;
            }
        }
    }

    Rml::Shutdown();
    return exitCode;
}
