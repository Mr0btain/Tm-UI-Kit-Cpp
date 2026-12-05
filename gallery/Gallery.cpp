// The gallery: every kit component in every state, with pickers for the theme, font, mode and reduce transparency.
// The C++ port of KitGallery.kt; check a component here before using it on a real screen. tm-gallery runs it as
// it is; apps run it with their own sections and palettes added (tmui/Gallery.hpp)

#include "tmui/Gallery.hpp"

#include <tmui/tmui.hpp>

#include <RmlUi/Core.h>
#include <RmlUi/Debugger.h>
#include <SDL3/SDL.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <memory>
#include <optional>
#include <string>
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
    /** A theme flag or a screenshot: use the theme as given, rather than the one saved last time */
    bool fixedTheme = false;
    /** Pixels per dp; 0 for the display's */
    float scale = 0.f;
    /** Only this section */
    std::string only;
    /** Grow or shrink the window to the content's height, for screenshots of whole sections */
    bool fit = false;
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
        else if (arg == "--scale" && hasValue)
            options.scale = float(std::atof(argv[++i]));
        else if (arg == "--only" && hasValue)
            options.only = argv[++i];
        else if (arg == "--fit")
            options.fit = true;
        if (arg == "--palette" || arg == "--font" || arg == "--light" || arg == "--solid" || arg == "--screenshot")
            options.fixedTheme = true;
    }
    return options;
}

/** The header's pickers: TmSegmented for the palette, font and mode, a switch for reduce transparency */
class Pickers {
public:
    Pickers(tmui::App& app, Rml::ElementDocument* document, const tmui::GalleryOptions& options)
        : app_(app), document_(document), options_(options)
    {
    }

    void build()
    {
        std::vector<tmui::Option> palettes;
        for (const tmui::Palette& palette : tmui::Palettes::all())
            if (offered(options_.palettes, palette.id))
                palettes.push_back({palette.id, palette.name});
        tmui::Segmented(document_->GetElementById("palette-picker"))
            .setOptions(palettes)
            .setValue(app_.theme().palette().id)
            .onSelect([this](const std::string& id) { change([&] { app_.theme().setPalette(id); }); });

        std::vector<tmui::Option> fonts;
        for (const tmui::Font& font : tmui::Fonts::all())
            if (offered(options_.fonts, font.id))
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
    static bool offered(const std::vector<std::string>& ids, const std::string& id)
    {
        return ids.empty() || std::find(ids.begin(), ids.end(), id) != ids.end();
    }

    void change(const std::function<void()>& apply)
    {
        apply();
        app_.applyTheme();
    }

    tmui::App& app_;
    Rml::ElementDocument* document_;
    const tmui::GalleryOptions& options_;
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

/** Tables and steps: a small table, a 10,000 row one in a lazy column, and the stepper */
void buildTablesDemo(Rml::ElementDocument* document)
{
    static const std::vector<tmui::TableColumn> columns = {
        {.title = "Number", .width = 112.f}, {.title = "Name"}, {.title = "State", .width = 136.f}, {.title = "Size", .width = 88.f, .end = true}};
    struct State {
        const char* label;
        tmui::ToneName tone;
    };
    static const State states[] = {{"Ready", tmui::ToneName::Success}, {"Waiting", tmui::ToneName::Warning},
        {"Failed", tmui::ToneName::Danger}, {"Archived", tmui::ToneName::Neutral}};
    auto fillRow = [](tmui::TableRow& row, std::size_t i) {
        char number[16];
        std::snprintf(number, sizeof(number), "0x%X", unsigned(0x8000 + i * 0x40));
        row.setText(0, number, true).setText(1, "Sample " + std::to_string(i + 1)).setText(3, std::to_string(16 * (i + 1)), true);
        tmui::Badge(row.cell(2), states[i % 4].label, {.tone = states[i % 4].tone});
    };

    Rml::Element* table = document->GetElementById("sample-table");
    tmui::addTableHeader(table, columns);
    auto rows = std::make_shared<std::vector<tmui::TableRow>>();
    for (std::size_t i = 0; i < 4; ++i) {
        tmui::TableRow row(table, columns);
        fillRow(row, i);
        row.setSelected(i == 0);
        row.onClick([rows, i] {
            for (std::size_t j = 0; j < rows->size(); ++j)
                (*rows)[j].setSelected(j == i);
        });
        rows->push_back(row);
    }

    Rml::Element* longTable = document->GetElementById("long-table");
    tmui::addTableHeader(longTable, columns);
    tmui::LazyColumn(longTable, {}).setRows(10000, 46.f, [fillRow](Rml::Element* element, std::size_t i) {
        tmui::TableRow row = tmui::TableRow::fill(element, columns);
        fillRow(row, i);
    });

    tmui::Stepper stepper(document->GetElementById("stepper"));
    stepper.onSelect([stepper](int step) mutable { stepper.setReachable(std::max(step + 1, 2)); });
}

/** A minute of a made up log, and a button that adds lines */
void buildLogDemo(tmui::App& app, Rml::ElementDocument* document, bool reproducible)
{
    using tmui::LogLevel;
    // A fixed time for screenshots (2026-01-01 09:00 UTC), so they match from run to run
    const auto start = reproducible ? std::chrono::system_clock::time_point(std::chrono::seconds(1767258000))
                                    : std::chrono::system_clock::now() - std::chrono::minutes(1);
    struct Sample {
        LogLevel level;
        const char* tag;
        const char* message;
        const char* stack;
    };
    static const Sample samples[] = {
        {LogLevel::Info, "App", "Started", ""},
        {LogLevel::Info, "Server", "Responding at http://0.0.0.0:8080", ""},
        {LogLevel::Debug, "Database:Save", "Saved record 42, revision 4", ""},
        {LogLevel::Warn, "Import", "Unknown keyword FOO on line 120, kept as is", ""},
        {LogLevel::Info, "Notify", "Sent a message", ""},
        {LogLevel::Error, "Mail", "Couldn't reach smtp.example.com",
            "java.net.ConnectException: Connection refused\n\tat java.base/sun.nio.ch.Net.connect0(Native Method)"},
        {LogLevel::Info, "Housekeeping", "Removed 3 expired sessions", ""},
    };
    std::vector<tmui::LogLine> lines;
    for (std::size_t i = 0; i < std::size(samples); ++i)
        lines.push_back({.sequence = std::int64_t(i + 1), .time = start + std::chrono::milliseconds(7300 * i),
            .level = samples[i].level, .tag = samples[i].tag, .message = samples[i].message, .stackTrace = samples[i].stack});
    tmui::LogTerminal log(document->GetElementById("log"));
    log.setLines(std::move(lines));
    app.onAction("gallery:log", [log](Rml::Element&) mutable {
        static int count = 0;
        log.append({.sequence = std::int64_t(100 + ++count), .time = std::chrono::system_clock::now(), .tag = "Gallery",
            .message = "Line " + std::to_string(count) + " added"});
    });
}

/** Navigation and files: picks print, Browse fills in a path, drops list what came */
void buildNavigationAndFilesDemo(tmui::App& app, Rml::ElementDocument* document)
{
    for (const char* id : {"rail-1", "rail-2", "bottom-nav"}) {
        tmui::Choice(document->GetElementById(id)).onSelect([document](const std::string& place) {
            for (const char* other : {"rail-1", "rail-2", "bottom-nav"})
                tmui::Choice(document->GetElementById(other)).setValue(place);
        });
    }
    tmui::PathField saveTo(document->GetElementById("save-to"));
    saveTo.browseForFolder({.title = "Save converted videos to"});
    tmui::PathField(document->GetElementById("ffmpeg")).browseForFile({.title = "Find ffmpeg"}).onChange([](const std::string& path) {
        std::printf("ffmpeg is %s\n", path.c_str());
    });
    // The app's platform each time, in case it's swapped
    app.onAction("gallery:open-link", [&app](Rml::Element&) { app.platform().openUrl("https://github.com/Mr0btain/Tm-UI-Kit-Cpp"); });
    app.onAction("gallery:show-folder", [&app, saveTo](Rml::Element&) {
        if (!saveTo.path().empty())
            app.platform().openPath(saveTo.path());
    });
    app.onAction("gallery:copy-path", [&app, saveTo](Rml::Element&) {
        app.platform().setClipboardText(saveTo.path());
        tmui::showSnackbar(app.context(), "Copied " + saveTo.path());
    });
    tmui::DropZone(document->GetElementById("drop-zone")).onDrop([](const std::vector<std::string>& paths) {
        for (const std::string& path : paths)
            std::printf("Dropped %s\n", path.c_str());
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


/** Hides every section but [id] (hidden rather than removed: the demos still set them up). False if there's none */
bool keepOnly(Rml::ElementDocument* document, const std::string& id)
{
    Rml::Element* sections = document->GetElementById("sections");
    bool found = false;
    for (int i = 0; i < sections->GetNumChildren(); ++i) {
        Rml::Element* section = sections->GetChild(i);
        if (section->GetId() == id)
            found = true;
        else
            section->SetProperty("display", "none");
    }
    return found;
}

/**
 * Sizes the window to the page's height, so a screenshot has all of it, and sets [height] to it in pixels; the
 * screenshot is cropped to that, since window managers may round the window's size up. True if it changed
 */
bool fitHeight(tmui::App& app, Rml::ElementDocument* document, int& height)
{
    // The bottom of the sections plus the page's bottom padding: the scroller's own height never goes below the window's
    Rml::Element* scroller = document->GetElementById("scroller");
    Rml::Element* columns = document->GetElementById("columns");
    const float bottom = columns->GetAbsoluteOffset(Rml::BoxArea::Border).y + columns->GetBox().GetSize(Rml::BoxArea::Border).y +
                         scroller->GetScrollTop() + scroller->GetBox().GetEdge(Rml::BoxArea::Padding, Rml::BoxEdge::Bottom);
    // Rounded, not ceil'd: layouts land on whole pixels give or take a rounding error, which ceil would turn into a
    // pixel more on one machine than another
    const int wanted = int(std::lround(bottom));
    const int now = app.window().pixelHeight();
    height = wanted;
    // A window a little taller is fine: the screenshot is cropped
    if (wanted <= 0 || (now >= wanted && now <= wanted + 2))
        return false;
    // SDL sizes windows in its own units, which can differ from pixels
    SDL_Window* window = app.window().sdlWindow();
    int width = 0, units = 0;
    SDL_GetWindowSize(window, &width, &units);
    const float pixelsPerUnit = units > 0 ? float(now) / float(units) : 1.f;
    SDL_SetWindowSize(window, width, int(std::ceil(float(wanted) / pixelsPerUnit)));
    SDL_SyncWindow(window);
    return true;
}

/** The gallery's page, with the app's stylesheets linked after the kit's */
Rml::ElementDocument* loadPage(tmui::App& app, const tmui::GalleryOptions& options)
{
    const std::optional<tmui::ResourceData> page = tmui::Resources::read("gallery://gallery.rml");
    if (!page) {
        std::fprintf(stderr, "Couldn't read gallery://gallery.rml\n");
        return nullptr;
    }
    std::string rml(reinterpret_cast<const char*>(page->data), page->size);
    std::string links;
    for (const std::string& sheet : options.stylesheets)
        links += "<link type=\"text/rcss\" href=\"" + tmui::escapeRml(sheet) + "\"/>";
    if (const std::size_t head = rml.find("</head>"); head != std::string::npos)
        rml.insert(head, links);
    return app.context()->LoadDocumentFromMemory(rml, "gallery://gallery.rml");
}

/** The app's sections, after the kit's, built like them */
std::vector<std::pair<Rml::Element*, const tmui::GallerySection*>> addExtraSections(
    Rml::ElementDocument* document, const tmui::GalleryOptions& options)
{
    std::vector<std::pair<Rml::Element*, const tmui::GallerySection*>> added;
    Rml::Element* sections = document->GetElementById("sections");
    for (const tmui::GallerySection& extra : options.extraSections) {
        Rml::Element* section = sections->AppendChild(document->CreateElement("div"));
        section->SetClassNames("tm-surface section");
        section->SetId(extra.id);
        std::string rml = "<h2 class=\"tm-subtitle\">" + tmui::escapeRml(extra.title) + "</h2>";
        if (!extra.description.empty())
            rml += "<p class=\"tm-body tm-muted section-description\">" + tmui::escapeRml(extra.description) + "</p>";
        section->SetInnerRML(rml + extra.rml);
        added.emplace_back(section, &extra);
    }
    return added;
}

} // namespace

namespace tmui {

Rml::Element* addSpecimen(Rml::Element* parent, std::string_view label)
{
    if (!parent)
        return nullptr;
    Rml::Element* specimen = parent->AppendChild(parent->GetOwnerDocument()->CreateElement("div"));
    specimen->SetClass("specimen", true);
    Rml::Element* caption = specimen->AppendChild(specimen->GetOwnerDocument()->CreateElement("p"));
    caption->SetClass("tm-caption", true);
    caption->SetInnerRML(escapeRml(label));
    Rml::Element* row = specimen->AppendChild(specimen->GetOwnerDocument()->CreateElement("div"));
    row->SetClass("specimen-row", true);
    return row;
}

int runGallery(int argc, char** argv, const GalleryOptions& galleryOptions)
{
    const Options options = parseArgs(argc, argv);

    if (options.live)
        tmui::Resources::mount("gallery", std::string(TMUI_GALLERY_UI_DIR));
    else
        tmui::Resources::mount("gallery", TMUI_RESOURCES(gallery));

    tmui::AppOptions appOptions;
    appOptions.window.title = galleryOptions.windowTitle;
    appOptions.window.width = options.width;
    appOptions.window.height = options.height;
    appOptions.window.scale = options.scale;
    // Screenshots come out the same each run: a fixed clock, and the mouse doesn't hover anything
    const bool reproducible = !options.screenshot.empty();
    appOptions.window.reproducible = reproducible;
    appOptions.theme = options.theme;
    appOptions.organization = galleryOptions.organization;
    appOptions.appName = galleryOptions.appName;
    appOptions.rememberTheme = !options.fixedTheme;
    auto app = tmui::App::create(appOptions);
    if (!app)
        return 1;
    Rml::Debugger::Initialise(app->context());

    Rml::ElementDocument* document = loadPage(*app, galleryOptions);
    if (!document)
        return 1;
    const auto extraSections = addExtraSections(document, galleryOptions);
    if (!options.only.empty() && !keepOnly(document, options.only)) {
        std::fprintf(stderr, "No section has the id %s\n", options.only.c_str());
        return 1;
    }

    Columns columns(document);
    Pickers pickers(*app, document, galleryOptions);
    pickers.build();
    buildSearchDemo(document);
    buildListsDemo(document);
    buildDialogDemos(*app);
    buildTablesDemo(document);
    buildLogDemo(*app, document, reproducible);
    buildNavigationAndFilesDemo(*app, document);
    app->onAction("gallery:add", [](Rml::Element&) { std::printf("Add one\n"); });
    for (const auto& [section, extra] : extraSections)
        if (extra->build)
            extra->build(section, *app);
    document->Show();

    // F8 opens RmlUi's debugger
    tmui::listen(document, Rml::EventId::Keydown, [](Rml::Event& event) {
        if (event.GetParameter<int>("key_identifier", 0) == Rml::Input::KI_F8)
            Rml::Debugger::SetVisible(!Rml::Debugger::IsVisible());
    });

    auto widthDp = [&] { return float(app->window().pixelWidth()) / app->window().dpRatio(); };
    columns.layout(widthDp());

    int exitCode = 0;
    int fittedHeight = 0;
    for (int frame = 0;; ++frame) {
        columns.layout(widthDp());
        // Measured from the last frame's layout, so draw once more when it changes
        if (frame > 0 && fitHeaderSpace(document))
            app->requestRedraw();
        if (options.fit && frame > 0 && frame % 3 == 0 && frame < 20 && fitHeight(*app, document, fittedHeight))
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
            if (screenshot) {
                frameOptions.screenshot = options.screenshot;
                frameOptions.screenshotHeight = fittedHeight;
            }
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

} // namespace tmui
