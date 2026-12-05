// tmui::Platform on SDL3: its file dialogs, clipboard, URL opening and pref path
#include "tmui/Platform.hpp"

#include <RmlUi/Core/Log.h>
#include <SDL3/SDL.h>

#include <atomic>
#include <cctype>
#include <filesystem>
#include <memory>

namespace tmui {

namespace {

/**
 * Set to false when the platform goes, so a picker that answers later doesn't call into an app that's gone.
 * Shared with every open picker
 */
using AliveFlag = std::shared_ptr<std::atomic<bool>>;

/** One open picker: what SDL needs kept alive until it answers (the filters aren't copied), and where the answer goes */
struct PickRequest {
    AliveFlag alive;
    std::function<void(std::function<void()>)> post;
    std::function<void(std::vector<std::string>)> done;
    std::vector<FileFilter> filters;
    std::vector<SDL_DialogFileFilter> sdlFilters;
    SDL_PropertiesID properties = 0;

    ~PickRequest()
    {
        if (properties)
            SDL_DestroyProperties(properties);
    }
};

std::filesystem::path utf8Path(std::string_view text) { return std::u8string(text.begin(), text.end()); }

/** SDL's answer, from any thread: hands the paths to the UI thread */
void SDLCALL answered(void* userdata, const char* const* files, int /*filter*/)
{
    std::unique_ptr<PickRequest> request(static_cast<PickRequest*>(userdata));
    std::vector<std::string> paths;
    if (!files)
        Rml::Log::Message(Rml::Log::LT_WARNING, "The file picker failed: %s", SDL_GetError());
    else
        for (const char* const* file = files; *file; ++file)
            paths.emplace_back(*file);
    if (!request->alive->load())
        return;
    auto done = std::move(request->done);
    auto post = request->post;
    if (post)
        post([done = std::move(done), paths = std::move(paths)]() mutable { done(std::move(paths)); });
    else
        done(std::move(paths));
}

class SdlPlatform final : public Platform {
public:
    explicit SdlPlatform(SdlPlatformOptions options) : options_(std::move(options))
    {
        if (!options_.appName.empty()) {
            const char* organization = options_.organization.empty() ? nullptr : options_.organization.c_str();
            if (char* folder = SDL_GetPrefPath(organization, options_.appName.c_str())) {
                settings_ = std::make_unique<FileSettings>(utf8Path(folder) / "settings.txt");
                SDL_free(folder);
            } else {
                Rml::Log::Message(Rml::Log::LT_WARNING, "No folder for settings, so they won't be kept: %s", SDL_GetError());
            }
        }
        if (!settings_)
            settings_ = std::make_unique<MemorySettings>();
    }

    ~SdlPlatform() override { alive_->store(false); }

    void pickFiles(const PickOptions& options, std::function<void(std::vector<std::string>)> done) override
    {
        open(SDL_FILEDIALOG_OPENFILE, options, std::move(done));
    }

    void pickFolder(const PickOptions& options, std::function<void(std::string)> done) override
    {
        PickOptions one = options;
        one.many = false;
        one.filters.clear();
        open(SDL_FILEDIALOG_OPENFOLDER, one, first(std::move(done)));
    }

    void pickSaveFile(const PickOptions& options, std::function<void(std::string)> done) override
    {
        PickOptions one = options;
        one.many = false;
        open(SDL_FILEDIALOG_SAVEFILE, one, first(std::move(done)));
    }

    std::string clipboardText() override
    {
        std::string text;
        if (char* clipboard = SDL_GetClipboardText()) {
            text = clipboard;
            SDL_free(clipboard);
        }
        return text;
    }

    bool setClipboardText(std::string_view text) override { return SDL_SetClipboardText(std::string(text).c_str()); }

    bool openUrl(std::string_view url) override
    {
        // Only web and mail links: other schemes can run things (a .desktop file, a custom handler)
        const std::size_t colon = url.find(':');
        std::string scheme(url.substr(0, colon == std::string_view::npos ? 0 : colon));
        for (char& c : scheme)
            c = char(std::tolower(static_cast<unsigned char>(c)));
        if (scheme != "http" && scheme != "https" && scheme != "mailto") {
            Rml::Log::Message(Rml::Log::LT_WARNING, "Not opening '%.*s': only http, https and mailto links open",
                int(url.size()), url.data());
            return false;
        }
        return open(std::string(url));
    }

    bool openPath(std::string_view path) override { return !path.empty() && open(fileUri(path)); }

    SettingsStore& settings() override { return *settings_; }

private:
    static bool open(const std::string& url)
    {
        if (SDL_OpenURL(url.c_str()))
            return true;
        Rml::Log::Message(Rml::Log::LT_WARNING, "Couldn't open %s: %s", url.c_str(), SDL_GetError());
        return false;
    }

    static std::function<void(std::vector<std::string>)> first(std::function<void(std::string)> done)
    {
        return [done = std::move(done)](std::vector<std::string> paths) {
            if (done)
                done(paths.empty() ? std::string() : std::move(paths.front()));
        };
    }

    void open(SDL_FileDialogType type, const PickOptions& options, std::function<void(std::vector<std::string>)> done)
    {
        auto request = std::make_unique<PickRequest>();
        request->alive = alive_;
        request->post = options_.post;
        request->done = done ? std::move(done) : [](std::vector<std::string>) {};
        request->filters = options.filters;
        for (const FileFilter& filter : request->filters)
            request->sdlFilters.push_back({filter.name.c_str(), filter.pattern.empty() ? "*" : filter.pattern.c_str()});

        SDL_PropertiesID properties = SDL_CreateProperties();
        request->properties = properties;
        if (!request->sdlFilters.empty()) {
            SDL_SetPointerProperty(properties, SDL_PROP_FILE_DIALOG_FILTERS_POINTER, request->sdlFilters.data());
            SDL_SetNumberProperty(properties, SDL_PROP_FILE_DIALOG_NFILTERS_NUMBER, Sint64(request->sdlFilters.size()));
        }
        if (options_.window)
            SDL_SetPointerProperty(properties, SDL_PROP_FILE_DIALOG_WINDOW_POINTER, options_.window);
        if (!options.startIn.empty())
            SDL_SetStringProperty(properties, SDL_PROP_FILE_DIALOG_LOCATION_STRING, options.startIn.c_str());
        SDL_SetBooleanProperty(properties, SDL_PROP_FILE_DIALOG_MANY_BOOLEAN, options.many);
        if (!options.title.empty())
            SDL_SetStringProperty(properties, SDL_PROP_FILE_DIALOG_TITLE_STRING, options.title.c_str());
        if (!options.acceptLabel.empty())
            SDL_SetStringProperty(properties, SDL_PROP_FILE_DIALOG_ACCEPT_STRING, options.acceptLabel.c_str());

        // From here the request is SDL's, until it calls answered (always exactly once, even on failure)
        SDL_ShowFileDialogWithProperties(type, answered, request.release(), properties);
    }

    SdlPlatformOptions options_;
    AliveFlag alive_ = std::make_shared<std::atomic<bool>>(true);
    std::unique_ptr<SettingsStore> settings_;
};

} // namespace

std::unique_ptr<Platform> createSdlPlatform(SdlPlatformOptions options)
{
    return std::make_unique<SdlPlatform>(std::move(options));
}

} // namespace tmui
