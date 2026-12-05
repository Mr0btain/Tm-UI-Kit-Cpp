// The gallery: every kit component in every state, with pickers for the theme, font, mode and reduce transparency.
// The C++ port of KitGallery.kt; check a component here before using it on a real screen.
//
//   tm-gallery                               open it
//   tm-gallery --palette copper --font atkinson --light --solid
//   tm-gallery --size 800x900                window size in dp (narrow windows get one column)
//   tm-gallery --section badges              start scrolled to a section
//   tm-gallery --screenshot out.png          draw a few frames, save the last one, exit
//   tm-gallery --press gallery:dialog       press the button with that action once it's up, to screenshot dialogs
//   tm-gallery --live                        read the gallery's own files from the source tree, not the build

#include <tmui/tmui.hpp>

#include <RmlUi/Core.h>
#include <RmlUi/Debugger.h>

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include <cmath>
#include <cstdio>
#include <string>
#include <functional>
#include <vector>

TMUI_DECLARE_RESOURCES(gallery)

namespace {

/** KitGallery's TWO_COLUMN_WIDTH */
constexpr float twoColumnWidth = 1100.f;

struct Options {
    tmui::ThemeSettings theme;
    int width = 1280;
    int height = 860;
    std::string section;
    std::string screenshot;
    std::string press;
    bool live = false;
};

Options parseArgs(int argc, char** argv)
{
    Options options;
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        const bool hasValue = i + 1 < argc;
        if (arg == "--palette" && hasValue)
            options.theme.palette = argv[++i];
        else if (arg == "--font" && hasValue)
            options.theme.font = argv[++i];
        else if (arg == "--light")
            options.theme.dark = false;
        else if (arg == "--solid")
            options.theme.reduceTransparency = true;
        else if (arg == "--size" && hasValue)
            std::sscanf(argv[++i], "%dx%d", &options.width, &options.height);
        else if (arg == "--section" && hasValue)
            options.section = argv[++i];
        else if (arg == "--screenshot" && hasValue)
            options.screenshot = argv[++i];
        else if (arg == "--press" && hasValue)
            options.press = argv[++i];
        else if (arg == "--live")
            options.live = true;
    }
    return options;
}

/** The header's pickers: TmSegmented for the palette, font and mode, a switch for reduce transparency */
class Pickers {
public:
    Pickers(tmui::App& app, Rml::ElementDocument* document) : app_(app), document_(document) {}

    void build()
    {
        std::vector<tmui::Option> palettes;
        for (const tmui::Palette& palette : tmui::Palettes::all())
            palettes.push_back({palette.id, palette.name});
        tmui::Segmented(document_->GetElementById("palette-picker"))
            .setOptions(palettes)
            .setValue(app_.theme().palette().id)
            .onSelect([this](const std::string& id) { change([&] { app_.theme().setPalette(id); }); });

        std::vector<tmui::Option> fonts;
        for (const tmui::Font& font : tmui::Fonts::all())
            fonts.push_back({font.id, font.name});
        tmui::Segmented(document_->GetElementById("font-picker"))
            .setOptions(fonts)
            .setValue(app_.theme().font().id)
            .onSelect([this](const std::string& id) { change([&] { app_.theme().setFont(id); }); });

        tmui::Segmented(document_->GetElementById("mode-picker"))
            .setOptions({{"dark", "Dark"}, {"light", "Light"}})
            .setValue(app_.theme().settings().dark ? "dark" : "light")
            .onSelect([this](const std::string& mode) { change([&] { app_.theme().setDark(mode == "dark"); }); });

        tmui::Switch(document_->GetElementById("glass-switch"))
            .setChecked(app_.theme().settings().reduceTransparency)
            .onChange([this](bool reduce) { change([&] { app_.theme().setReduceTransparency(reduce); }); });
    }

private:
    void change(const std::function<void()>& apply)
    {
        apply();
        app_.applyTheme();
    }

    tmui::App& app_;
    Rml::ElementDocument* document_;
};

/** The search section: results under the field with the typed text in bold (highlightMatch) */
void buildSearchDemo(Rml::ElementDocument* document)
{
    static const char* const names[] = {"Dana Whitfield", "Danny Ortiz", "Jordan Lee", "Adanna Obi", "Sam Danvers"};
    Rml::Element* results = document->GetElementById("search-results");
    auto show = [results](const std::string& query) {
        std::string rml;
        for (const char* name : names)
            if (query.empty() || !tmui::findMatches(name, query).empty())
                rml += "<p class=\"tm-body\">" + tmui::highlightMatch(name, query) + "</p>";
        results->SetInnerRML(rml.empty() ? "<p class=\"tm-body tm-muted\">No matches</p>" : rml);
    };
    show("");
    tmui::SearchField(document->GetElementById("search-field")).onChange(show);
    tmui::SearchField(document->GetElementById("search-field")).onSubmit([](const std::string& query) {
        std::printf("Search: %s\n", query.c_str());
    });
}

/** The Lists section: picking a row selects it; the tabs say which one is open */
void buildListsDemo(Rml::ElementDocument* document)
{
    Rml::Element* rows = document->GetElementById("people-rows");
    for (int i = 0; i < rows->GetNumChildren(); ++i) {
        tmui::ListRow row(rows->GetChild(i));
        row.onClick([rows, i] {
            for (int j = 0; j < rows->GetNumChildren(); ++j)
                tmui::ListRow(rows->GetChild(j)).setSelected(j == i);
        });
    }
    tmui::Tabs(document->GetElementById("list-tabs")).onSelect([](const std::string& tab) {
        std::printf("Tab: %s\n", tab.c_str());
    });
}

/** The buttons that open real dialogs and snackbars */
void buildDialogDemos(tmui::App& app)
{
    Rml::Context* context = app.context();
    app.onAction("gallery:back", [](Rml::Element&) { std::printf("Back\n"); });
    app.onAction("gallery:snackbar", [context](Rml::Element&) {
        static int count = 0;
        tmui::showSnackbar(context, "Record " + std::to_string(++count) + " saved",
            {.actionLabel = "Undo", .onAction = [] { std::printf("Undo\n"); }});
    });
    app.onAction("gallery:dialog", [context](Rml::Element&) {
        tmui::Dialog dialog = tmui::Dialog::open(context, {.title = "Change password", .description = "Used to sign in."});
        tmui::PasswordField(dialog.content(), {.label = "Current password"});
        tmui::PasswordField(dialog.content(), {.label = "New password", .showStrength = true});
        dialog.addAction("Cancel", {.variant = tmui::Variant::Ghost}, [dialog]() mutable { dialog.close(); });
        dialog.addAction("Save", {}, [dialog, context]() mutable {
            dialog.close();
            tmui::showSnackbar(context, "Password changed");
        });
    });
    app.onAction("gallery:delete", [context](Rml::Element&) {
        tmui::confirmDelete(context, {.itemName = "Record", .twoStep = true}, [context] {
            tmui::showSnackbar(context, "Record deleted");
        });
    });
    app.onAction("gallery:edit", [context](Rml::Element&) {
        tmui::editText(context, {.label = "Name", .value = "Sample", .hint = "Shown at the top of every page"},
            [context](const std::string& value) {
                if (value.empty())
                    return false;
                tmui::showSnackbar(context, "Name changed to " + value);
                return true;
            });
    });
    app.onAction("gallery:fullscreen", [context](Rml::Element&) {
        tmui::FullScreenDialog dialog = tmui::FullScreenDialog::open(context);
        if (Rml::Element* content = dialog.content())
            content->SetInnerRML("<div class=\"fullscreen-demo\"><svg class=\"tm-icon\" src=\"tm://icons/monitor.svg\"/>"
                                 "<p class=\"tm-title\">Full screen dialog</p>"
                                 "<p class=\"tm-body tm-muted\">For photos. Close it with the X, Escape or a click around it.</p></div>");
    });
}

/** Puts the sections into one column, or two on wide windows, keeping their order (KitGallery's layout) */
class Columns {
public:
    explicit Columns(Rml::ElementDocument* document) : document_(document)
    {
        Rml::Element* sections = document->GetElementById("sections");
        while (sections->GetNumChildren() > 0) {
            Rml::Element* section = sections->GetFirstChild();
            Rml::ElementPtr moved = sections->RemoveChild(section);
            sections_.push_back(document->GetElementById("column-0")->AppendChild(std::move(moved)));
        }
    }

    void layout(float widthDp)
    {
        const bool two = widthDp >= twoColumnWidth;
        if (laidOut_ && two == two_)
            return;
        laidOut_ = true;
        two_ = two;
        Rml::Element* columns[] = {document_->GetElementById("column-0"), document_->GetElementById("column-1")};
        for (size_t i = 0; i < sections_.size(); ++i) {
            Rml::Element* section = sections_[i];
            Rml::ElementPtr moved = section->GetParentNode()->RemoveChild(section);
            sections_[i] = columns[two ? i % 2 : 0]->AppendChild(std::move(moved));
        }
        columns[1]->SetProperty("display", two ? "flex" : "none");
    }

private:
    Rml::ElementDocument* document_;
    std::vector<Rml::Element*> sections_;
    bool two_ = false;
    bool laidOut_ = false;
};

/** Keeps the space above the sections as tall as the header floating over them, which wraps on narrow windows */
bool fitHeaderSpace(Rml::ElementDocument* document)
{
    Rml::Element* header = document->GetElementById("header");
    Rml::Element* space = document->GetElementById("header-space");
    const float ratio = document->GetContext()->GetDensityIndependentPixelRatio();
    const float wanted = (header->GetBox().GetSize(Rml::BoxArea::Border).y + header->GetAbsoluteOffset(Rml::BoxArea::Border).y) / ratio + 16.f;
    if (std::abs(space->GetBox().GetSize(Rml::BoxArea::Border).y / ratio - wanted) <= 0.5f)
        return false;
    space->SetProperty("height", std::to_string(wanted) + "dp");
    return true;
}

} // namespace

int main(int argc, char** argv)
{
    const Options options = parseArgs(argc, argv);

    if (options.live)
        tmui::Resources::mount("gallery", std::string(TMUI_GALLERY_UI_DIR));
    else
        tmui::Resources::mount("gallery", TMUI_RESOURCES(gallery));

    tmui::AppOptions appOptions;
    appOptions.window.title = "Tm-UI-Kit gallery";
    appOptions.window.width = options.width;
    appOptions.window.height = options.height;
    appOptions.theme = options.theme;
    auto app = tmui::App::create(appOptions);
    if (!app)
        return 1;
    Rml::Debugger::Initialise(app->context());

    Rml::ElementDocument* document = app->loadDocument("gallery://gallery.rml", false);
    if (!document)
        return 1;

    Columns columns(document);
    Pickers pickers(*app, document);
    pickers.build();
    buildSearchDemo(document);
    buildListsDemo(document);
    buildDialogDemos(*app);
    app->onAction("gallery:add", [](Rml::Element&) { std::printf("Add one\n"); });
    document->Show();

    // F8 opens RmlUi's debugger
    tmui::listen(document, Rml::EventId::Keydown, [](Rml::Event& event) {
        if (event.GetParameter<int>("key_identifier", 0) == Rml::Input::KI_F8)
            Rml::Debugger::SetVisible(!Rml::Debugger::IsVisible());
    });

    auto widthDp = [&] { return float(app->window().pixelWidth()) / app->window().dpRatio(); };
    columns.layout(widthDp());

    int exitCode = 0;
    for (int frame = 0;; ++frame) {
        columns.layout(widthDp());
        // Measured from the last frame's layout, so draw once more when it changes
        if (frame > 0 && fitHeaderSpace(document))
            app->requestRedraw();
        if (frame == 2 && !options.section.empty()) {
            if (Rml::Element* section = document->GetElementById(options.section)) {
                Rml::Element* scroller = document->GetElementById("scroller");
                const float top = section->GetAbsoluteOffset(Rml::BoxArea::Border).y - scroller->GetAbsoluteOffset().y +
                                  scroller->GetScrollTop();
                Rml::Element* space = document->GetElementById("header-space");
                scroller->SetScrollTop(top - space->GetBox().GetSize(Rml::BoxArea::Border).y);
            }
        }

        if (frame == 4 && !options.press.empty()) {
            if (Rml::Element* button = document->QuerySelector("[action=\"" + options.press + "\"]"))
                button->Click();
            else
                std::fprintf(stderr, "Nothing has action=%s\n", options.press.c_str());
        }

        tmui::FrameOptions frameOptions;
        const bool screenshot = !options.screenshot.empty() && frame == 30;
        if (!options.screenshot.empty()) {
            frameOptions.wait = false;
            if (screenshot)
                frameOptions.screenshot = options.screenshot;
        }
        const tmui::FrameResult result = app->frame(frameOptions);
        if (!result.running)
            break;
        if (screenshot) {
            if (result.screenshotSaved) {
                std::printf("Saved %s\n", options.screenshot.c_str());
            } else {
                std::fprintf(stderr, "Couldn't save a screenshot with this renderer\n");
                exitCode = 1;
            }
            break;
        }
    }

    app.reset();
    return exitCode;
}
