#include "tmui/App.hpp"

#include <RmlUi/Core.h>

#include <atomic>
#include <mutex>
#include <vector>

namespace tmui {

namespace {
// Below this, processEvents woke because RmlUi has something due (an animation, the caret blinking); at or above
// it, the wake was only its idle timeout, so there's nothing to draw
constexpr double idleWake = 0.5;
} // namespace

struct App::Impl {
    AppOptions options;
    std::unique_ptr<Window> window;
    Rml::Context* context = nullptr;
    Theme theme;
    std::unique_ptr<Platform> platform;
    std::vector<std::function<void(SizeClass)>> sizeClassHandlers;

    std::mutex postedMutex;
    std::vector<std::function<void()>> posted;
    std::atomic<bool> redraw{true};
    bool quit = false;

    SizeClass computeSizeClass() const
    {
        const float widthDp = float(window->pixelWidth()) / window->dpRatio();
        return widthDp >= options.wideFrom ? SizeClass::Wide : SizeClass::Compact;
    }

    void updateSize()
    {
        const Rml::Vector2i size{window->pixelWidth(), window->pixelHeight()};
        if (context->GetDimensions() != size)
            context->SetDimensions(size);
        const SizeClass now = computeSizeClass();
        if (now != tmui::sizeClass(context)) {
            setSizeClass(context, now);
            for (const auto& handler : sizeClassHandlers)
                handler(now);
        }
    }

    bool runPosted()
    {
        std::vector<std::function<void()>> tasks;
        {
            std::lock_guard lock(postedMutex);
            tasks.swap(posted);
        }
        for (auto& task : tasks)
            task();
        return !tasks.empty();
    }
};

std::unique_ptr<App> App::create(AppOptions options)
{
    auto impl = std::make_unique<Impl>();
    impl->options = std::move(options);
    impl->theme = Theme(impl->options.theme);

    impl->window = Window::create(impl->options.window);
    if (!impl->window)
        return nullptr;

    Rml::SetSystemInterface(impl->window->systemInterface());
    Rml::SetRenderInterface(impl->window->renderInterface());
    if (!initialise())
        return nullptr;

    impl->context = Rml::CreateContext("main", {impl->window->pixelWidth(), impl->window->pixelHeight()});
    if (!impl->context) {
        shutdown();
        return nullptr;
    }
    impl->context->SetDensityIndependentPixelRatio(impl->window->dpRatio());

    Impl* raw = impl.get();
    impl->platform = createSdlPlatform({.window = impl->window->sdlWindow(),
        .organization = impl->options.organization,
        .appName = impl->options.appName,
        .post = [raw](std::function<void()> task) {
            {
                std::lock_guard lock(raw->postedMutex);
                raw->posted.push_back(std::move(task));
            }
            Window::wake();
        }});
    tmui::setPlatform(impl->platform.get());
    if (impl->options.rememberTheme)
        impl->theme.setSettings(loadThemeSettings(impl->platform->settings(), impl->options.theme));
    setSizeClass(impl->context, impl->computeSizeClass());
    impl->theme.apply(impl->context);

    return std::unique_ptr<App>(new App(std::move(impl)));
}

App::App(std::unique_ptr<Impl> impl) : impl_(std::move(impl)) {}

App::~App()
{
    // RmlUi first: its renderer resources go before the window and its GPU context
    shutdown();
    if (tmui::platform() == impl_->platform.get())
        tmui::setPlatform(nullptr);
}

Rml::Context* App::context() const { return impl_->context; }

Window& App::window() const { return *impl_->window; }

Theme& App::theme() { return impl_->theme; }

Platform& App::platform() { return *impl_->platform; }

void App::setPlatform(std::unique_ptr<Platform> platform)
{
    if (!platform)
        return;
    if (tmui::platform() == impl_->platform.get())
        tmui::setPlatform(platform.get());
    impl_->platform = std::move(platform);
}

void App::applyTheme()
{
    if (impl_->options.rememberTheme)
        saveThemeSettings(impl_->platform->settings(), impl_->theme.settings());
    impl_->theme.apply(impl_->context);
    impl_->redraw = true;
}

Rml::ElementDocument* App::loadDocument(const std::string& path, bool show)
{
    Rml::ElementDocument* document = impl_->context->LoadDocument(path);
    if (!document) {
        Rml::Log::Message(Rml::Log::LT_ERROR, "Couldn't load %s", path.c_str());
        return nullptr;
    }
    if (show)
        document->Show();
    impl_->redraw = true;
    return document;
}

void App::onAction(std::string_view name, std::function<void(Rml::Element&)> handler)
{
    tmui::onAction(impl_->context, name, std::move(handler));
}

SizeClass App::sizeClass() const { return tmui::sizeClass(impl_->context); }

void App::onSizeClassChange(std::function<void(SizeClass)> handler)
{
    if (handler)
        impl_->sizeClassHandlers.push_back(std::move(handler));
}

void App::post(std::function<void()> task)
{
    {
        std::lock_guard lock(impl_->postedMutex);
        impl_->posted.push_back(std::move(task));
    }
    Window::wake();
}

void App::requestRedraw()
{
    impl_->redraw = true;
    Window::wake();
}

FrameResult App::frame(const FrameOptions& options)
{
    FrameResult result;
    Rml::Context* context = impl_->context;

    const double due = context->GetNextUpdateDelay();
    bool sawEvents = false;
    if (impl_->quit || !impl_->window->processEvents(context, options.wait, &sawEvents)) {
        result.running = false;
        return result;
    }
    const bool ranTasks = impl_->runPosted();
    if (impl_->quit) {
        result.running = false;
        return result;
    }

    const float ratio = impl_->window->dpRatio();
    if (context->GetDensityIndependentPixelRatio() != ratio)
        context->SetDensityIndependentPixelRatio(ratio);
    impl_->updateSize();
    context->Update();

    const bool render = options.forceRender || !options.wait || !options.screenshot.empty() || sawEvents ||
                        ranTasks || due < idleWake || impl_->redraw.exchange(false);
    if (!render)
        return result;

    impl_->window->beginFrame();
    context->Render();
    result.screenshotSaved = impl_->window->endFrame(options.screenshot, options.screenshotHeight);
    result.rendered = true;
    return result;
}

int App::run()
{
    while (frame().running) {
    }
    return 0;
}

void App::quit()
{
    impl_->quit = true;
    Window::wake();
}

} // namespace tmui
