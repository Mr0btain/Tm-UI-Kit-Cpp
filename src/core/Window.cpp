#include "tmui/Window.hpp"

#include "tmui/Resources.hpp"
#include "tmui/Platform.hpp"
#include "tmui/components/Files.hpp"

#include "RmlUi_Platform_SDL.h"

#include <RmlUi/Core/Context.h>
#include <RmlUi/Core/Core.h>
#include <RmlUi/Core/Log.h>
#include <RmlUi/Core/Math.h>

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include <stb_image_write.h>

#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#if defined(TMUI_RENDERER_DX12)
    #include "RmlUi_Renderer_DX12.h"
#else
    #include "RmlUi_Renderer_GL3.h"
#endif

namespace tmui {

#if defined(TMUI_RENDERER_DX12)
using Renderer = RenderInterface_DX12;
#else
using Renderer = RenderInterface_GL3;
#endif

// RmlUi's SDL system interface, with paths joined so scheme:// resources (tm://, app://) resolve, and the
// reproducible clock
class SystemInterface final : public SystemInterface_SDL {
public:
    using SystemInterface_SDL::SystemInterface_SDL;

    /** Below zero, real time */
    double fixedTime = -1.0;

    double GetElapsedTime() override { return fixedTime >= 0.0 ? fixedTime : SystemInterface_SDL::GetElapsedTime(); }

    void JoinPath(Rml::String& translated, const Rml::String& documentPath, const Rml::String& path) override
    {
        translated = Resources::join(documentPath, path);
    }
};

struct Window::Impl {
    explicit Impl(SDL_Window* window) : window(window), systemInterface(window) {}

    SDL_Window* window;
    WindowOptions options;
    SystemInterface systemInterface;
    TextInputMethodEditor_SDL textInput;
    /** The paths of a file drop as they arrive, given to the drop zone at SDL_EVENT_DROP_COMPLETE */
    std::vector<std::string> dropped;
    std::unique_ptr<Renderer> renderer;
#if defined(TMUI_RENDERER_GL3)
    SDL_GLContext glContext = nullptr;
#endif
};

namespace {

SDL_Window* openSdlWindow(const WindowOptions& options, bool openGl)
{
    // Let the OS's input method draw its own candidate list; RmlUi draws the text being composed
    SDL_SetHint(SDL_HINT_IME_IMPLEMENTED_UI, "composition");
    // A click that focuses the window also clicks what's under it
    SDL_SetHint(SDL_HINT_MOUSE_FOCUS_CLICKTHROUGH, "1");
    // Touch goes to RmlUi as touch, not as synthesized mouse events
    SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "0");

    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS)) {
        Rml::Log::Message(Rml::Log::LT_ERROR, "SDL_Init failed: %s", SDL_GetError());
        return nullptr;
    }

    if (openGl) {
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, 0);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
        SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    }

    // A fixed scale gives the window exactly that many pixels per dp: sized in pixels, without the OS scaling it up
    const bool fixedScale = options.scale > 0.f;
    const float scale = fixedScale ? options.scale : SDL_GetDisplayContentScale(SDL_GetPrimaryDisplay());
    SDL_PropertiesID props = SDL_CreateProperties();
    SDL_SetStringProperty(props, SDL_PROP_WINDOW_CREATE_TITLE_STRING, options.title.c_str());
    SDL_SetNumberProperty(props, SDL_PROP_WINDOW_CREATE_X_NUMBER, SDL_WINDOWPOS_CENTERED);
    SDL_SetNumberProperty(props, SDL_PROP_WINDOW_CREATE_Y_NUMBER, SDL_WINDOWPOS_CENTERED);
    SDL_SetNumberProperty(props, SDL_PROP_WINDOW_CREATE_WIDTH_NUMBER, int(float(options.width) * (scale > 0 ? scale : 1.f)));
    SDL_SetNumberProperty(props, SDL_PROP_WINDOW_CREATE_HEIGHT_NUMBER, int(float(options.height) * (scale > 0 ? scale : 1.f)));
    SDL_SetBooleanProperty(props, SDL_PROP_WINDOW_CREATE_OPENGL_BOOLEAN, openGl);
    SDL_SetBooleanProperty(props, SDL_PROP_WINDOW_CREATE_RESIZABLE_BOOLEAN, options.resizable);
    SDL_SetBooleanProperty(props, SDL_PROP_WINDOW_CREATE_HIGH_PIXEL_DENSITY_BOOLEAN, !fixedScale);
    SDL_Window* window = SDL_CreateWindowWithProperties(props);
    SDL_DestroyProperties(props);

    if (!window) {
        Rml::Log::Message(Rml::Log::LT_ERROR, "SDL couldn't open a window: %s", SDL_GetError());
        SDL_Quit();
    }
    return window;
}

} // namespace

std::unique_ptr<Window> Window::create(const WindowOptions& options)
{
#if defined(TMUI_RENDERER_DX12)
    SDL_Window* sdlWindow = openSdlWindow(options, false);
    if (!sdlWindow)
        return nullptr;

    auto impl = std::make_unique<Impl>(sdlWindow);
    void* hwnd = SDL_GetPointerProperty(SDL_GetWindowProperties(sdlWindow), SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr);

    Backend::RmlRendererSettings settings = {};
    settings.vsync = options.vsync;
    settings.msaa_sample_count = RMLUI_RENDER_BACKEND_FIELD_MSAA_SAMPLE_COUNT;
    impl->renderer = std::make_unique<Renderer>(hwnd, settings);
    if (!hwnd || !*impl->renderer) {
        Rml::Log::Message(Rml::Log::LT_ERROR, "Couldn't start the DirectX 12 renderer");
        impl.reset();
        SDL_DestroyWindow(sdlWindow);
        SDL_Quit();
        return nullptr;
    }
#else
    SDL_Window* sdlWindow = openSdlWindow(options, true);
    if (!sdlWindow)
        return nullptr;

    SDL_GLContext glContext = SDL_GL_CreateContext(sdlWindow);
    if (!glContext) {
        Rml::Log::Message(Rml::Log::LT_ERROR, "Couldn't create an OpenGL 3.3 context: %s", SDL_GetError());
        SDL_DestroyWindow(sdlWindow);
        SDL_Quit();
        return nullptr;
    }
    SDL_GL_MakeCurrent(sdlWindow, glContext);
    SDL_GL_SetSwapInterval(options.vsync ? 1 : 0);

    Rml::String message;
    if (!RmlGL3::Initialize(&message)) {
        Rml::Log::Message(Rml::Log::LT_ERROR, "Couldn't load OpenGL: %s", message.c_str());
        SDL_GL_DestroyContext(glContext);
        SDL_DestroyWindow(sdlWindow);
        SDL_Quit();
        return nullptr;
    }
    Rml::Log::Message(Rml::Log::LT_INFO, "%s", message.c_str());
    using GetString = const unsigned char* (*)(unsigned int);
    if (auto getString = reinterpret_cast<GetString>(SDL_GL_GetProcAddress("glGetString"))) {
        constexpr unsigned int glVendor = 0x1F00, glRenderer = 0x1F01;
        Rml::Log::Message(Rml::Log::LT_INFO, "GPU: %s, %s", getString(glVendor), getString(glRenderer));
    }

    auto impl = std::make_unique<Impl>(sdlWindow);
    impl->glContext = glContext;
    impl->renderer = std::make_unique<Renderer>();
    if (!*impl->renderer) {
        Rml::Log::Message(Rml::Log::LT_ERROR, "Couldn't start the OpenGL 3 renderer");
        impl.reset();
        RmlGL3::Shutdown();
        SDL_GL_DestroyContext(glContext);
        SDL_DestroyWindow(sdlWindow);
        SDL_Quit();
        return nullptr;
    }
#endif

    int width = 0, height = 0;
    SDL_GetWindowSizeInPixels(sdlWindow, &width, &height);
    impl->renderer->SetViewport(width, height);

    Rml::SetTextInputHandler(&impl->textInput);
    impl->options = options;
    if (options.reproducible)
        impl->systemInterface.fixedTime = 0.0;

    return std::unique_ptr<Window>(new Window(std::move(impl)));
}

Window::Window(std::unique_ptr<Impl> impl) : impl_(std::move(impl)) {}

Window::~Window()
{
    SDL_Window* window = impl_->window;
#if defined(TMUI_RENDERER_GL3)
    SDL_GLContext glContext = impl_->glContext;
#endif
    impl_.reset();
#if defined(TMUI_RENDERER_GL3)
    RmlGL3::Shutdown();
    SDL_GL_DestroyContext(glContext);
#endif
    SDL_DestroyWindow(window);
    SDL_Quit();
}

Rml::SystemInterface* Window::systemInterface() { return &impl_->systemInterface; }

Rml::RenderInterface* Window::renderInterface() { return impl_->renderer.get(); }

SDL_Window* Window::sdlWindow() const { return impl_->window; }

const char* Window::rendererName() const
{
#if defined(TMUI_RENDERER_DX12)
    return "DirectX 12";
#else
    return "OpenGL 3.3";
#endif
}

int Window::pixelWidth() const
{
    int width = 0;
    SDL_GetWindowSizeInPixels(impl_->window, &width, nullptr);
    return width;
}

int Window::pixelHeight() const
{
    int height = 0;
    SDL_GetWindowSizeInPixels(impl_->window, nullptr, &height);
    return height;
}

float Window::dpRatio() const
{
    if (impl_->options.scale > 0.f)
        return impl_->options.scale;
    const float scale = SDL_GetWindowDisplayScale(impl_->window);
    return scale > 0.f ? scale : 1.f;
}

namespace {

/** Mouse, keyboard, touch, pen and text input, which a reproducible window ignores */
bool isUserInput(Uint32 type)
{
    return (type >= SDL_EVENT_KEY_DOWN && type < SDL_EVENT_JOYSTICK_AXIS_MOTION) ||
           (type >= SDL_EVENT_FINGER_DOWN && type < SDL_EVENT_CLIPBOARD_UPDATE) ||
           (type >= SDL_EVENT_PEN_PROXIMITY_IN && type < SDL_EVENT_CAMERA_DEVICE_ADDED) ||
           (type >= SDL_EVENT_DROP_FILE && type < SDL_EVENT_AUDIO_DEVICE_ADDED);
}

// An event that only wakes processEvents, from wake()
Uint32 wakeEventType()
{
    static const Uint32 type = SDL_RegisterEvents(1);
    return type;
}

} // namespace

void Window::wake()
{
    SDL_Event event{};
    event.type = wakeEventType();
    SDL_PushEvent(&event);
}

bool Window::processEvents(Rml::Context* context, bool wait, bool* sawEvents)
{
    bool running = true;
    if (sawEvents)
        *sawEvents = false;
    if (impl_->options.reproducible)
        impl_->systemInterface.fixedTime += 1.0 / 60.0;

    SDL_Event event;
    bool hasEvent;
    if (wait) {
        // Wake for the next animation step, or at least every half second
        const double delay = Rml::Math::Min(context->GetNextUpdateDelay(), 0.5);
        hasEvent = SDL_WaitEventTimeout(&event, static_cast<Sint32>(delay * 1000.0));
    } else {
        hasEvent = SDL_PollEvent(&event);
    }

    while (hasEvent) {
        if (sawEvents)
            *sawEvents = true;
        if (impl_->options.reproducible && isUserInput(event.type)) {
            hasEvent = SDL_PollEvent(&event);
            continue;
        }
        switch (event.type) {
        case SDL_EVENT_QUIT:
            running = false;
            break;
        case SDL_EVENT_TEXT_EDITING:
            impl_->textInput.HandleEdit(event.edit);
            break;
        case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
            impl_->renderer->SetViewport(event.window.data1, event.window.data2);
            RmlSDL::InputEventHandler(context, impl_->window, event);
            break;
        // Files dragged in from the file manager, for TmDropZone
        case SDL_EVENT_DROP_BEGIN:
            impl_->dropped.clear();
            break;
        case SDL_EVENT_DROP_POSITION: {
            const float density = SDL_GetWindowPixelDensity(impl_->window);
            dragFilesOver(context, event.drop.x * density, event.drop.y * density);
            break;
        }
        case SDL_EVENT_DROP_FILE:
            if (event.drop.data) {
                // A path, though some systems hand over the file: URI as it came
                const std::string data = event.drop.data;
                if (data.compare(0, 5, "file:") == 0)
                    for (std::string& path : droppedPaths({data}))
                        impl_->dropped.push_back(std::move(path));
                else
                    impl_->dropped.push_back(data);
            }
            break;
        case SDL_EVENT_DROP_TEXT:
            // Some file managers drop text/uri-list as text; anything that isn't a local file (a link) is ignored
            if (event.drop.data)
                for (std::string& path : droppedPathsFromText(event.drop.data))
                    impl_->dropped.push_back(std::move(path));
            break;
        case SDL_EVENT_DROP_COMPLETE: {
            const float density = SDL_GetWindowPixelDensity(impl_->window);
            if (impl_->dropped.empty())
                dragFilesEnd(context);
            else
                dropFiles(context, event.drop.x * density, event.drop.y * density, impl_->dropped);
            impl_->dropped.clear();
            break;
        }
        case SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED:
            context->SetDensityIndependentPixelRatio(dpRatio());
            break;
        default:
            RmlSDL::InputEventHandler(context, impl_->window, event);
            break;
        }
        hasEvent = SDL_PollEvent(&event);
    }

#if defined(TMUI_RENDERER_DX12)
    // A minimized window has no swapchain; wait here until it's back
    while (running && !impl_->renderer->IsSwapchainValid()) {
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_EVENT_QUIT) {
                SDL_RestoreWindow(impl_->window);
                running = false;
            }
        }
        SDL_Delay(10);
        impl_->renderer->RecreateSwapchain();
    }
#endif

    return running;
}

void Window::beginFrame()
{
#if defined(TMUI_RENDERER_DX12)
    impl_->renderer->BeginFrame();
    impl_->renderer->Clear();
#else
    impl_->renderer->Clear();
    impl_->renderer->BeginFrame();
#endif
}

namespace {

#if defined(TMUI_RENDERER_GL3)
// Reads the window's back buffer and writes it to a PNG
/** The window's pixels to a PNG; only the top [keep] rows when that's between 0 and the height */
bool writeBackBuffer(const std::string& path, int width, int height, int keep)
{
    using ReadPixels = void (*)(int, int, int, int, unsigned int, unsigned int, void*);
    using BindFramebuffer = void (*)(unsigned int, unsigned int);
    auto readPixels = reinterpret_cast<ReadPixels>(SDL_GL_GetProcAddress("glReadPixels"));
    auto bindFramebuffer = reinterpret_cast<BindFramebuffer>(SDL_GL_GetProcAddress("glBindFramebuffer"));
    if (!readPixels || !bindFramebuffer)
        return false;

    constexpr unsigned int glFramebuffer = 0x8D40, glRgba = 0x1908, glUnsignedByte = 0x1401;
    std::vector<std::uint8_t> pixels(size_t(width) * size_t(height) * 4);
    bindFramebuffer(glFramebuffer, 0);
    readPixels(0, 0, width, height, glRgba, glUnsignedByte, pixels.data());

    // OpenGL rows run bottom up; the window has no alpha, so make every pixel opaque
    std::vector<std::uint8_t> flipped(pixels.size());
    const size_t stride = size_t(width) * 4;
    for (int y = 0; y < height; ++y) {
        std::uint8_t* row = flipped.data() + size_t(y) * stride;
        std::memcpy(row, pixels.data() + size_t(height - 1 - y) * stride, stride);
        for (size_t x = 3; x < stride; x += 4)
            row[x] = 255;
    }
    const int rows = keep > 0 && keep < height ? keep : height;
    return stbi_write_png(path.c_str(), width, rows, 4, flipped.data(), int(stride)) != 0;
}
#endif

} // namespace

bool Window::endFrame(const std::string& screenshotPath, int screenshotHeight)
{
    // RmlUi's renderer draws into its own framebuffers and copies to the window in EndFrame
    impl_->renderer->EndFrame();
    bool saved = false;
#if defined(TMUI_RENDERER_GL3)
    if (!screenshotPath.empty())
        saved = writeBackBuffer(screenshotPath, pixelWidth(), pixelHeight(), screenshotHeight);
    SDL_GL_SwapWindow(impl_->window);
#endif
    return saved;
}

} // namespace tmui
