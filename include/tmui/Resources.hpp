#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>

namespace Rml {
class FileInterface;
}

namespace tmui {

/** One file built into the program by tmui_embed_resources */
struct EmbeddedFile {
    const char* path; // relative, with forward slashes, like "icons/check.svg"
    const unsigned char* data;
    std::size_t size;
};

/** The files tmui_embed_resources built in under one name */
struct ResourceBundle {
    const EmbeddedFile* files = nullptr;
    std::size_t count = 0;
};

/** The bytes of one resource. Points into the program or into Resources' cache, so it stays valid */
struct ResourceData {
    const unsigned char* data = nullptr;
    std::size_t size = 0;
};

/**
 * Files addressed as scheme://path. The kit's own fonts, icons, textures and stylesheets are built into the library
 * as tm:// (tm://rcss/tm-base.rcss, tm://icons/check.svg). Apps mount their own:
 *
 *     TMUI_DECLARE_RESOURCES(myapp)                            // from tmui_embed_resources(... NAME myapp ...)
 *     tmui::Resources::mount("app", TMUI_RESOURCES(myapp));     // app://screens/home.rml
 *     tmui::Resources::mount("dev", "/home/me/project/ui");     // or a folder on disk
 *
 * Anything without a scheme is a normal file path. Set the environment variable TMUI_ASSETS_DIR to the source tree's
 * assets folder to read tm:// from disk instead, so stylesheet edits show without rebuilding
 */
class Resources {
public:
    /** Serves scheme:// from files built into the program. Replaces whatever the scheme had */
    static void mount(std::string_view scheme, ResourceBundle bundle);
    /** Serves scheme:// from a folder on disk */
    static void mount(std::string_view scheme, std::string directory);
    static void unmount(std::string_view scheme);

    /** Whether the file exists, for any path RmlUi accepts */
    static bool exists(std::string_view path);
    /** The whole file, or nothing if it can't be read. Disk files are read once and kept */
    static std::optional<ResourceData> read(std::string_view path);

    /**
     * Resolves [path] relative to the document or stylesheet at [base], the way RmlUi's SystemInterface::JoinPath
     * should: scheme:// and absolute paths stay as they are, ".." is resolved within the scheme
     */
    static std::string join(std::string_view base, std::string_view path);

    /** RmlUi's file interface for all of the above; tmui::initialise installs it */
    static Rml::FileInterface* fileInterface();
};

} // namespace tmui

/** Declares the function tmui_embed_resources(... NAME name ...) generated. Use at namespace scope */
#define TMUI_DECLARE_RESOURCES(name) ::tmui::ResourceBundle tmui_resources_##name();
/** The bundle tmui_embed_resources(... NAME name ...) built in */
#define TMUI_RESOURCES(name) tmui_resources_##name()
