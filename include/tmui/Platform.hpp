#pragma once

#include "tmui/Theme.hpp"

#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

struct SDL_Window;

namespace tmui {

// --- Settings ---

/**
 * Small values an app keeps between runs, like the theme or the last folder used. Keys can't be empty or hold '=',
 * '\n' or '\r'; values can be any text
 */
class SettingsStore {
public:
    virtual ~SettingsStore() = default;

    virtual std::optional<std::string> get(std::string_view key) const = 0;
    virtual void set(std::string_view key, std::string_view value) = 0;
    virtual void remove(std::string_view key) = 0;

    std::string getString(std::string_view key, std::string_view fallback = {}) const;
    /** "true" or "false"; anything else gives [fallback] */
    bool getBool(std::string_view key, bool fallback) const;
    long long getInt(std::string_view key, long long fallback) const;
    double getDouble(std::string_view key, double fallback) const;
    void setBool(std::string_view key, bool value);
    void setInt(std::string_view key, long long value);
    void setDouble(std::string_view key, double value);

    /** Whether [key] can be stored */
    static bool validKey(std::string_view key);
};

/** Settings kept only while the app runs, for tests and apps without a name */
class MemorySettings final : public SettingsStore {
public:
    std::optional<std::string> get(std::string_view key) const override;
    void set(std::string_view key, std::string_view value) override;
    void remove(std::string_view key) override;

private:
    std::map<std::string, std::string, std::less<>> values_;
};

/**
 * Settings in a text file, one key=value a line, written again on every change (to a temporary file that then
 * replaces it, so a crash never leaves half a file). Lines it can't read are skipped
 */
class FileSettings final : public SettingsStore {
public:
    explicit FileSettings(std::filesystem::path path);

    std::optional<std::string> get(std::string_view key) const override;
    void set(std::string_view key, std::string_view value) override;
    void remove(std::string_view key) override;

    const std::filesystem::path& path() const { return path_; }
    /** Writes the file now; false (and logged) when it couldn't */
    bool save() const;

private:
    std::filesystem::path path_;
    std::map<std::string, std::string, std::less<>> values_;
};

/** The theme saved by saveThemeSettings, with [defaults] for anything not saved yet */
ThemeSettings loadThemeSettings(const SettingsStore& settings, const ThemeSettings& defaults = {});
void saveThemeSettings(SettingsStore& settings, const ThemeSettings& theme);

// --- Dropped files ---

enum class PathStyle {
    /** The one of the system it runs on */
    Native,
    /** /home/dana/a.mkv */
    Posix,
    /** C:\Users\Dana\a.mkv, \\server\share\a.mkv */
    Windows,
};

/**
 * Dropped file: URIs as local paths (ep%201.mkv becomes ep 1.mkv, and a folder loses its trailing slash). Anything
 * else (a link dragged from a browser, text that isn't a URI, a file on another computer) is left out
 */
std::vector<std::string> droppedPaths(const std::vector<std::string>& uris, PathStyle style = PathStyle::Native);
/** The same for dropped text in text/uri-list form: a URI a line, # comment lines skipped */
std::vector<std::string> droppedPathsFromText(std::string_view text, PathStyle style = PathStyle::Native);
/** A local path as a file: URI, for openPath and handing to other apps */
std::string fileUri(std::string_view path, PathStyle style = PathStyle::Native);

// --- Platform ---

/** A kind of file the picker offers: a name, and extensions without dots, separated by ';' ("mkv;mp4"), or "*" */
struct FileFilter {
    std::string name;
    std::string pattern;
};

struct PickOptions {
    /** The picker's title; the system's own when empty */
    std::string title;
    /** The label of its OK button */
    std::string acceptLabel;
    /** The folder it opens in, or for pickSaveFile the file it suggests */
    std::string startIn;
    std::vector<FileFilter> filters;
    /** pickFiles: let several be picked */
    bool many = false;
};

/**
 * What the kit needs from the system around it. tmui::App makes the SDL one (createSdlPlatform); apps can swap the
 * whole thing (App::setPlatform), say to use their own pickers, or for tests
 */
class Platform {
public:
    virtual ~Platform() = default;

    /** Opens the system's file picker. [done] runs on the UI thread with the paths, empty when cancelled or failed */
    virtual void pickFiles(const PickOptions& options, std::function<void(std::vector<std::string> paths)> done) = 0;
    /** Opens the folder picker. [done] gets the folder, empty when cancelled */
    virtual void pickFolder(const PickOptions& options, std::function<void(std::string path)> done) = 0;
    /** Opens the save picker. [done] gets where to save, empty when cancelled */
    virtual void pickSaveFile(const PickOptions& options, std::function<void(std::string path)> done) = 0;

    virtual std::string clipboardText() = 0;
    virtual bool setClipboardText(std::string_view text) = 0;

    /** Opens an http, https or mailto link in the user's browser or mail app; false for other schemes or on error */
    virtual bool openUrl(std::string_view url) = 0;
    /** Opens a local file or folder with its usual app (a folder in the file manager) */
    virtual bool openPath(std::string_view path) = 0;

    virtual SettingsStore& settings() = 0;
};

struct SdlPlatformOptions {
    /** The window pickers belong to */
    SDL_Window* window = nullptr;
    /** Settings go in SDL_GetPrefPath(organization, appName)/settings.txt; with no appName, only in memory */
    std::string organization;
    std::string appName;
    /** Runs a task on the UI thread (App::post); pickers' answers can come from another thread */
    std::function<void(std::function<void()>)> post;
};

/** The SDL3 platform. SDL has to be initialized and its events handled, which tmui::App and tmui::Window do */
std::unique_ptr<Platform> createSdlPlatform(SdlPlatformOptions options);

/** The platform components use (like PathField::browseForFolder): tmui::App's, or the one given to setPlatform */
Platform* platform();
/** For apps with their own loop. Not owned; null to unset */
void setPlatform(Platform* platform);

} // namespace tmui
