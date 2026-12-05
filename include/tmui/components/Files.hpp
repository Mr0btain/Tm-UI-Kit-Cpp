#pragma once

#include "tmui/Platform.hpp"
#include "tmui/components/Component.hpp"

#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace Rml {
class Context;
class Element;
} // namespace Rml

namespace tmui {

struct PathFieldOptions {
    std::string label;
    /** Shown with nothing chosen, like what happens then */
    std::string placeholder;
    std::string supportingText;
    std::string error;
    std::string path;
    std::string browseText = "Browse";
    /** An × in the field while a path is set, for going back to none */
    bool clearable = false;
    bool disabled = false;
};

/**
 * TmPathField: a chosen file or folder: its path (read only, since it's picked rather than typed) with Browse beside
 * it. The app opens its own picker from onBrowse, so the kit doesn't depend on one.
 *
 *     <tm-path-field label="Save to" placeholder="Next to each video" path="/home/dana/Videos" clearable="true"
 *                    browse-action="pick-folder"/>
 *
 * The × clears path= and sends a change event with an empty value; browse-action and clear-action name actions
 */
class PathField : public Component {
public:
    PathField() = default;
    PathField(Rml::Element* parent, const PathFieldOptions& options);
    explicit PathField(Rml::Element* element) : Component(element) {}

    std::string path() const;
    PathField& setPath(std::string_view path);
    PathField& setError(std::string_view error);
    PathField& setDisabled(bool disabled);
    PathField& onBrowse(std::function<void()> handler);
    /** After the × cleared the path */
    PathField& onClear(std::function<void()> handler);
    /** After a pick or the × changed the path (empty when cleared) */
    PathField& onChange(std::function<void(const std::string& path)> handler);

    /**
     * Makes Browse open tmui::platform()'s folder picker, in the current folder unless options.startIn says
     * otherwise; a pick sets the path and sends a change event
     */
    PathField& browseForFolder(PickOptions options = {});
    /** The same with the file picker (one file) */
    PathField& browseForFile(PickOptions options = {});
};

/**
 * TmDropZone: takes files and folders dragged in from the file manager onto its content. While something is dragged
 * over, it's outlined in the accent color with the hint over it. Screens should offer a picker too.
 *
 *     <tm-drop-zone hint="Drop to add"><tm-empty-state title="No videos yet" message="Drop videos or folders here"/></tm-drop-zone>
 *
 * tmui::App feeds it the window's file drops; apps with their own loop call dragFilesOver and dropFiles
 */
class DropZone : public Component {
public:
    DropZone() = default;
    DropZone(Rml::Element* parent, std::string_view hint);
    explicit DropZone(Rml::Element* element) : Component(element) {}

    DropZone& setDisabled(bool disabled);
    /** Called with the local paths of what was dropped, never empty */
    DropZone& onDrop(std::function<void(const std::vector<std::string>& paths)> handler);
};

/** Files are being dragged over the window at [x], [y] (px, the context's coordinates): highlights the drop zone there */
void dragFilesOver(Rml::Context* context, float x, float y);
/** The drag left the window or was cancelled */
void dragFilesEnd(Rml::Context* context);
/** Files were dropped at [x], [y]: gives them to the drop zone there. False when there's none to take them */
bool dropFiles(Rml::Context* context, float x, float y, const std::vector<std::string>& paths);

} // namespace tmui
