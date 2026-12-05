#pragma once

#include <memory>
#include <string>

struct SDL_Window;

namespace Rml {
class Context;
class RenderInterface;
class SystemInterface;
} // namespace Rml

namespace tmui {

struct WindowOptions {
    std::string title = "Tm";
    // Size in density independent pixels, scaled by the display's content scale
    int width = 1100;
    int height = 720;
    bool resizable = true;
    // Off for benchmarks, so frame times aren't capped at the refresh rate
    bool vsync = true;
    /**
     * Physical pixels per dp, instead of the display's scale. For screenshots that must come out the same size on any
     * machine; 0 follows the display
     */
    float scale = 0.f;
    /**
     * For screenshots that must match from run to run: a clock that moves 1/60 s each frame instead of real time (so
     * animations are at the same point), and no mouse, keyboard or touch input (so nothing is hovered by chance)
     */
    bool reproducible = false;
};

/**
 * One SDL window with its renderer (DX12 on Windows, OpenGL 3.3 elsewhere) and RmlUi's system interface.
 * tmui::App uses one; apps with their own loop can use it directly
 */
class Window {
public:
    /** Opens the window, or returns null and logs why. Initializes SDL; create one window per process for now */
    static std::unique_ptr<Window> create(const WindowOptions& options);
    ~Window();

    Window(const Window&) = delete;
    Window& operator=(const Window&) = delete;

    Rml::SystemInterface* systemInterface();
    Rml::RenderInterface* renderInterface();

    /** The SDL window, for app code that needs SDL directly */
    SDL_Window* sdlWindow() const;

    /** "DirectX 12" or "OpenGL 3.3" */
    const char* rendererName() const;

    /** Window size in physical pixels */
    int pixelWidth() const;
    int pixelHeight() const;

    /** Physical pixels per dp: the display's scale, for Rml::Context::SetDensityIndependentPixelRatio */
    float dpRatio() const;

    /**
     * Handles pending input and window events. With [wait], sleeps until there's an event, the context has an
     * animation due, or wake() is called, so an idle window uses no CPU. [sawEvents] says whether anything arrived.
     * Returns false once the window is closed
     */
    bool processEvents(Rml::Context* context, bool wait, bool* sawEvents = nullptr);

    /** Wakes processEvents from any thread */
    static void wake();

    void beginFrame();
    /**
     * Shows the frame. With a [screenshotPath], also writes the frame to that PNG first and returns whether it
     * worked (GL3 only for now, always false on DX12). A [screenshotHeight] keeps only that many rows from the top
     */
    bool endFrame(const std::string& screenshotPath = {}, int screenshotHeight = 0);

    struct Impl;

private:
    explicit Window(std::unique_ptr<Impl> impl);
    std::unique_ptr<Impl> impl_;
};

} // namespace tmui
