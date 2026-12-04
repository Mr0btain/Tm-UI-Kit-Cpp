#include "tmui/Resources.hpp"

#include <RmlUi/Core/FileInterface.h>

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <memory>
#include <mutex>
#include <unordered_map>
#include <variant>
#include <vector>

TMUI_DECLARE_RESOURCES(tm)

namespace tmui {

namespace {

using Mount = std::variant<std::unordered_map<std::string, ResourceData>, std::string>;

struct Registry {
    std::mutex mutex;
    std::map<std::string, Mount, std::less<>> mounts;
    // Disk files read through read(): kept so the returned pointers stay valid
    std::map<std::string, std::unique_ptr<std::vector<unsigned char>>, std::less<>> diskCache;
    bool kitMounted = false;
};

Registry& registry()
{
    static Registry instance;
    return instance;
}

std::unordered_map<std::string, ResourceData> index(ResourceBundle bundle)
{
    std::unordered_map<std::string, ResourceData> files;
    for (std::size_t i = 0; i < bundle.count; ++i)
        files[bundle.files[i].path] = {bundle.files[i].data, bundle.files[i].size};
    return files;
}

// The kit's tm:// is mounted on first use, from disk when TMUI_ASSETS_DIR is set
void mountKit(Registry& r)
{
    if (r.kitMounted)
        return;
    r.kitMounted = true;
    if (r.mounts.count("tm"))
        return;
    if (const char* dir = std::getenv("TMUI_ASSETS_DIR"); dir && *dir)
        r.mounts["tm"] = std::string(dir);
    else
        r.mounts["tm"] = index(TMUI_RESOURCES(tm));
}

/** "scheme://rest" split, or nullopt for a plain path. A Windows drive ("C:/") isn't a scheme */
std::optional<std::pair<std::string_view, std::string_view>> splitScheme(std::string_view path)
{
    const auto at = path.find("://");
    if (at == std::string_view::npos || at < 2)
        return std::nullopt;
    for (char c : path.substr(0, at))
        if (!(std::isalnum(static_cast<unsigned char>(c)) || c == '-' || c == '_' || c == '.'))
            return std::nullopt;
    return std::pair{path.substr(0, at), path.substr(at + 3)};
}

/** Where a path is: in memory, on disk at a file path, or nowhere */
struct Location {
    std::optional<ResourceData> memory;
    std::string file;
};

Location locate(std::string_view path)
{
    Registry& r = registry();
    std::lock_guard lock(r.mutex);
    mountKit(r);

    const auto split = splitScheme(path);
    if (!split)
        return {std::nullopt, std::string(path)};
    const auto [scheme, rest] = *split;
    if (scheme == "file")
        return {std::nullopt, std::string(rest)};

    const auto mount = r.mounts.find(scheme);
    if (mount == r.mounts.end())
        return {};
    if (const auto* files = std::get_if<0>(&mount->second)) {
        const auto file = files->find(std::string(rest));
        if (file == files->end())
            return {};
        return {file->second, {}};
    }
    return {std::nullopt, (std::filesystem::path(std::get<1>(mount->second)) / std::filesystem::path(rest)).string()};
}

/** An open file: a view of memory, or a FILE on disk */
struct Handle {
    const unsigned char* data = nullptr;
    std::size_t size = 0;
    std::size_t position = 0;
    std::FILE* file = nullptr;
};

class FileInterface final : public Rml::FileInterface {
public:
    Rml::FileHandle Open(const Rml::String& path) override
    {
        Location where = locate(path);
        auto handle = std::make_unique<Handle>();
        if (where.memory) {
            handle->data = where.memory->data;
            handle->size = where.memory->size;
        } else if (!where.file.empty()) {
            handle->file = std::fopen(where.file.c_str(), "rb");
            if (!handle->file)
                return 0;
        } else {
            return 0;
        }
        return reinterpret_cast<Rml::FileHandle>(handle.release());
    }

    void Close(Rml::FileHandle file) override
    {
        auto* handle = reinterpret_cast<Handle*>(file);
        if (handle->file)
            std::fclose(handle->file);
        delete handle;
    }

    size_t Read(void* buffer, size_t size, Rml::FileHandle file) override
    {
        auto* handle = reinterpret_cast<Handle*>(file);
        if (handle->file)
            return std::fread(buffer, 1, size, handle->file);
        const size_t count = std::min(size, handle->size - handle->position);
        std::memcpy(buffer, handle->data + handle->position, count);
        handle->position += count;
        return count;
    }

    bool Seek(Rml::FileHandle file, long offset, int origin) override
    {
        auto* handle = reinterpret_cast<Handle*>(file);
        if (handle->file)
            return std::fseek(handle->file, offset, origin) == 0;
        long base = 0;
        if (origin == SEEK_CUR)
            base = long(handle->position);
        else if (origin == SEEK_END)
            base = long(handle->size);
        const long target = base + offset;
        if (target < 0 || size_t(target) > handle->size)
            return false;
        handle->position = size_t(target);
        return true;
    }

    size_t Tell(Rml::FileHandle file) override
    {
        auto* handle = reinterpret_cast<Handle*>(file);
        return handle->file ? size_t(std::ftell(handle->file)) : handle->position;
    }
};

} // namespace

void Resources::mount(std::string_view scheme, ResourceBundle bundle)
{
    Registry& r = registry();
    std::lock_guard lock(r.mutex);
    r.mounts[std::string(scheme)] = index(bundle);
}

void Resources::mount(std::string_view scheme, std::string directory)
{
    Registry& r = registry();
    std::lock_guard lock(r.mutex);
    r.mounts[std::string(scheme)] = std::move(directory);
}

void Resources::unmount(std::string_view scheme)
{
    Registry& r = registry();
    std::lock_guard lock(r.mutex);
    if (const auto mount = r.mounts.find(scheme); mount != r.mounts.end())
        r.mounts.erase(mount);
}

bool Resources::exists(std::string_view path)
{
    const Location where = locate(path);
    if (where.memory)
        return true;
    std::error_code error;
    return !where.file.empty() && std::filesystem::is_regular_file(where.file, error);
}

std::optional<ResourceData> Resources::read(std::string_view path)
{
    const Location where = locate(path);
    if (where.memory)
        return where.memory;
    if (where.file.empty())
        return std::nullopt;

    Registry& r = registry();
    {
        std::lock_guard lock(r.mutex);
        if (const auto cached = r.diskCache.find(path); cached != r.diskCache.end())
            return ResourceData{cached->second->data(), cached->second->size()};
    }
    std::ifstream in(where.file, std::ios::binary);
    if (!in)
        return std::nullopt;
    auto bytes = std::make_unique<std::vector<unsigned char>>(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    std::lock_guard lock(r.mutex);
    auto& slot = r.diskCache[std::string(path)];
    if (!slot)
        slot = std::move(bytes);
    return ResourceData{slot->data(), slot->size()};
}

std::string Resources::join(std::string_view base, std::string_view path)
{
    // Already complete: scheme://..., /absolute, C:/absolute or C:\absolute
    if (splitScheme(path) || (!path.empty() && (path[0] == '/' || path[0] == '\\')) ||
        (path.size() > 2 && path[1] == ':' && (path[2] == '/' || path[2] == '\\')))
        return std::string(path);

    // Keep "scheme://" (or a leading "/", or a drive) as a prefix that ".." can't climb above
    std::string prefix;
    std::string_view rest = base;
    if (const auto split = splitScheme(base)) {
        prefix = std::string(split->first) + "://";
        rest = split->second;
    } else if (!base.empty() && (base[0] == '/' || base[0] == '\\')) {
        prefix = "/";
        rest = base.substr(1);
    } else if (base.size() > 2 && base[1] == ':' && (base[2] == '/' || base[2] == '\\')) {
        prefix = std::string(base.substr(0, 3));
        rest = base.substr(3);
    }

    // The folder the base is in, then the path's parts on top
    std::vector<std::string> parts;
    auto add = [&parts](std::string_view text, bool dropLast) {
        std::string part;
        std::vector<std::string> pieces;
        for (char c : text) {
            if (c == '/' || c == '\\') {
                pieces.push_back(part);
                part.clear();
            } else {
                part += c;
            }
        }
        if (!dropLast)
            pieces.push_back(part);
        for (const std::string& piece : pieces) {
            if (piece.empty() || piece == ".")
                continue;
            if (piece == ".." && !parts.empty() && parts.back() != "..")
                parts.pop_back();
            else
                parts.push_back(piece);
        }
    };
    add(rest, true);
    add(path, false);

    std::string joined = prefix;
    for (size_t i = 0; i < parts.size(); ++i)
        joined += (i ? "/" : "") + parts[i];
    return joined;
}

Rml::FileInterface* Resources::fileInterface()
{
    static FileInterface instance;
    return &instance;
}

} // namespace tmui
