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
};

/**
 * One SDL window with its renderer (DX12 on Windows, OpenGL 3.3 elsewhere) and RmlUi's system interface.
 * Phase 0: a thin layer so the spike runs. Phase 2 grows it into tmui::App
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
     * Handles pending input and window events. With [wait], sleeps until there's an event or the context has an
     * animation due, so an idle window uses no CPU. Returns false once the window is closed
     */
    bool processEvents(Rml::Context* context, bool wait);

    void beginFrame();
    /**
     * Shows the frame. With a [screenshotPath], also writes the frame to that PNG first and returns whether it
     * worked (GL3 only for now, always false on DX12)
     */
    bool endFrame(const std::string& screenshotPath = {});

    struct Impl;

private:
    explicit Window(std::unique_ptr<Impl> impl);
    std::unique_ptr<Impl> impl_;
};

} // namespace tmui
