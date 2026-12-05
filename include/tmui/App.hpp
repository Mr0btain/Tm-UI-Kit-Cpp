#pragma once

#include "tmui/Kit.hpp"
#include "tmui/Platform.hpp"
#include "tmui/Theme.hpp"
#include "tmui/Window.hpp"

#include <functional>
#include <memory>
#include <string>
#include <string_view>

namespace Rml {
class Context;
class Element;
class ElementDocument;
} // namespace Rml

namespace tmui {

struct AppOptions {
    WindowOptions window;
    ThemeSettings theme;
    /** Windows at least this wide (dp) are SizeClass::Wide; narrower ones Compact */
    float wideFrom = 600.f;
    /**
     * Where settings are kept: SDL_GetPrefPath(organization, appName), like ~/.local/share/<organization>/<appName>
     * on Linux. With no appName they're only kept while the app runs
     */
    std::string organization;
    std::string appName;
    /** Starts with the theme saved last time (theme above is only the first run's), and applyTheme saves it */
    bool rememberTheme = true;
};

/** What frame() did */
struct FrameResult {
    /** False once the window was closed or quit() was called */
    bool running = true;
    /** Whether anything was drawn; idle frames draw nothing */
    bool rendered = false;
    /** Whether FrameOptions::screenshot was written */
    bool screenshotSaved = false;
};

struct FrameOptions {
    /** Sleep until something happens (true), or return at once, for benchmarks and tests (false) */
    bool wait = true;
    /** Draw this frame even if nothing changed */
    bool forceRender = false;
    /** Also write the frame to this PNG (OpenGL only for now) */
    std::string screenshot;
    /**
     * Keep only this many pixel rows from the top of the screenshot; 0 for all. Window managers can round a window's
     * size, so pictures that must be an exact size crop a window that's at least that tall
     */
    int screenshotHeight = 0;
};

/**
 * A window running the kit: SDL, RmlUi, the kit's fonts and elements, a context sized to the window, the theme and
 * the size class. The quickest way to an app:
 *
 *     auto app = tmui::App::create({.window = {.title = "Workshop"}, .theme = {.palette = "copper"}});
 *     app->loadDocument("app://screens/home.rml");
 *     app->onAction("save", [&](Rml::Element&) { save(); });
 *     return app->run();
 *
 * Only redraws when something changed (input, an animation, a blinking caret, requestRedraw()), so an idle app uses
 * no CPU or GPU. One App per process
 */
class App {
public:
    /** Opens the window and starts everything, or returns null and logs why */
    static std::unique_ptr<App> create(AppOptions options = {});
    ~App();

    App(const App&) = delete;
    App& operator=(const App&) = delete;

    Rml::Context* context() const;
    Window& window() const;

    /** The theme; change it, then call applyTheme() (which also saves it, with AppOptions::rememberTheme) */
    Theme& theme();
    void applyTheme();

    /** Pickers, clipboard, links and settings. Also tmui::platform(), for components */
    Platform& platform();
    /** Swaps in another platform, like one with the app's own pickers */
    void setPlatform(std::unique_ptr<Platform> platform);

    /** Loads an RML document (a file path or a resource like app://screens/home.rml) and shows it. Null on error */
    Rml::ElementDocument* loadDocument(const std::string& path, bool show = true);

    /** Same as tmui::onAction for this app's context */
    void onAction(std::string_view name, std::function<void(Rml::Element&)> handler);

    SizeClass sizeClass() const;
    /** Called when the window crosses AppOptions::wideFrom */
    void onSizeClassChange(std::function<void(SizeClass)> handler);

    /** Runs [task] on the UI thread before the next frame. Safe to call from any thread */
    void post(std::function<void()> task);
    /** Draws the next frame even if nothing in RmlUi changed, for app drawing outside RmlUi. Any thread */
    void requestRedraw();

    /** One turn of the loop: events, posted tasks, update, and a draw if anything changed */
    FrameResult frame(const FrameOptions& options = {});
    /** Runs frames until the window closes or quit() is called; returns 0 */
    int run();
    /** Makes the next frame() return running = false */
    void quit();

    struct Impl;

private:
    explicit App(std::unique_ptr<Impl> impl);
    std::unique_ptr<Impl> impl_;
};

} // namespace tmui
