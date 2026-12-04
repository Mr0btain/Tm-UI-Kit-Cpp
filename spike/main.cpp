// Phase 0 spike: checks glass blur, type, buttons, text fields with IME, and touch on every target.
//
//   tm-spike                          open the window
//   tm-spike --light --solid          start in light mode, reduce transparency on
//   tm-spike --simulate-touch         mouse sends touch events, to try drag scrolling without a touch screen
//   tm-spike --screenshot out.png     draw a few frames, save the last one, exit
//   tm-spike --scroll 900             start with the list scrolled down by that many dp (for screenshots)
//   tm-spike --bench                  scroll the list under the glass without vsync, report frame times, exit

#include <tmui/Window.hpp>

#include <RmlUi/Core.h>
#include <RmlUi/Debugger.h>

#include <SDL3/SDL.h>
// SDL3 entry point handling (needed on some platforms, harmless elsewhere)
#include <SDL3/SDL_main.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace {

struct Options {
    std::string screenshot;
    bool bench = false;
    bool light = false;
    bool solid = false;
    bool simulateTouch = false;
    float scroll = 0;
};

Options parseArgs(int argc, char** argv)
{
    Options options;
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--screenshot" && i + 1 < argc)
            options.screenshot = argv[++i];
        else if (arg == "--bench")
            options.bench = true;
        else if (arg == "--light")
            options.light = true;
        else if (arg == "--solid")
            options.solid = true;
        else if (arg == "--scroll" && i + 1 < argc)
            options.scroll = std::stof(argv[++i]);
        else if (arg == "--simulate-touch")
            options.simulateTouch = true;
    }
    return options;
}

const std::string assetsDir = TMUI_SPIKE_ASSETS_DIR;
const std::string uiDir = TMUI_SPIKE_UI_DIR;

// Families and weights are given rather than read from the files: jbmono_medium.ttf calls itself
// "JetBrains Mono NL", which would split the family
bool loadFonts()
{
    using Rml::Style::FontWeight;
    struct Face {
        const char* file;
        const char* family;
        int weight;
    };
    const Face faces[] = {
        {"barlow_regular.ttf", "Barlow", 400},
        {"barlow_medium.ttf", "Barlow", 500},
        {"barlow_semibold.ttf", "Barlow", 600},
        {"barlow_bold.ttf", "Barlow", 700},
        {"jbmono_reg.ttf", "JetBrains Mono", 400},
        {"jbmono_medium.ttf", "JetBrains Mono", 500},
        {"jbmono_semibold.ttf", "JetBrains Mono", 600},
        {"jbmono_bold.ttf", "JetBrains Mono", 700},
        {"atkinson_regular.ttf", "Atkinson Hyperlegible", 400},
        {"atkinson_bold.ttf", "Atkinson Hyperlegible", 700},
    };
    for (const Face& face : faces) {
        if (!Rml::LoadFontFace(assetsDir + "/fonts/" + face.file, face.family, Rml::Style::FontStyle::Normal,
                FontWeight(face.weight)))
            return false;
    }
    return true;
}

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
            "<span class=\"numeric-large\">#%04d</span>"
            "<div class=\"grow\"><p class=\"label\">%s</p><p class=\"caption muted\">Bay %d, booked %d:%02d</p></div>"
            "<span class=\"badge %s</span>"
            "<span class=\"numeric\">$%d.%02d</span>"
            "</div>",
            1042 + i, names[i % 6], 1 + i % 4, 8 + i % 9, (i * 15) % 60, badges[i % 3], 40 + (i * 37) % 400, (i * 13) % 100);
        rml += row;
    }
    list->SetInnerRML(rml);
}

// Clicks on anything with data-action
class Actions : public Rml::EventListener {
public:
    explicit Actions(Rml::ElementDocument* document) : document_(document) {}

    void ProcessEvent(Rml::Event& event) override
    {
        for (Rml::Element* element = event.GetTargetElement(); element; element = element->GetParentNode()) {
            const Rml::String action = element->GetAttribute<Rml::String>("data-action", "");
            if (action.empty())
                continue;
            if (action == "toggle-theme")
                setLight(!light_);
            else if (action == "toggle-glass")
                setSolid(!solid_);
            return;
        }
    }

    void setLight(bool light)
    {
        light_ = light;
        Rml::Element* body = document_;
        body->SetClass("bench-dark", !light);
        body->SetClass("bench-light", light);
        document_->GetElementById("theme-label")->SetInnerRML(light ? "Dark" : "Light");
    }

    void setSolid(bool solid)
    {
        solid_ = solid;
        document_->SetClass("solid", solid);
        document_->GetElementById("glass-label")->SetInnerRML(solid ? "Glass" : "Reduce transparency");
    }

private:
    Rml::ElementDocument* document_;
    bool light_ = false;
    bool solid_ = false;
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

    if (!loadFonts()) {
        std::fprintf(stderr, "Couldn't load the fonts from %s/fonts\n", assetsDir.c_str());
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

    char info[160];
    std::snprintf(info, sizeof(info), "%s renderer, %s video, %.2fx scale", window->rendererName(), SDL_GetCurrentVideoDriver(),
        double(window->dpRatio()));
    document->GetElementById("renderer-info")->SetInnerRML(info);

    Actions actions(document);
    document->AddEventListener(Rml::EventId::Click, &actions);
    actions.setLight(options.light);
    actions.setSolid(options.solid);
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

    Rml::Element* scroller = document->GetElementById("scroller");
    const bool automated = !options.screenshot.empty() || options.bench;
    constexpr int screenshotFrame = 30;
    constexpr int benchWarmup = 30;
    constexpr int benchFrames = 600;
    std::vector<double> frameMs;
    int exitCode = 0;

    for (int frame = 0;; ++frame) {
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
        const bool saved = window->endFrame(takeScreenshot ? options.screenshot : std::string());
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
