#pragma once

#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace Rml {
class Element;
}

namespace tmui {

class App;

/**
 * An app's own section in the gallery (GallerySection), shown after the kit's: its components built on the kit, in
 * every state. Give its content as RML, or build it in C++, or both (the RML first)
 */
struct GallerySection {
    /** The element's id, which --section scrolls to; letters, digits and '-' */
    std::string id;
    std::string title;
    std::string description;
    /** RML put in the section under its title, like "<div class='specimen'>...</div>" */
    std::string rml;
    /** Then called with the section's element, to add to it or wire it up */
    std::function<void(Rml::Element* section, App& app)> build;
};

struct GalleryOptions {
    std::string windowTitle = "Tm-UI-Kit gallery";
    /** Where the gallery keeps the theme picked last (AppOptions::organization and appName) */
    std::string organization = "Tm";
    std::string appName = "Tm-UI-Kit gallery";
    /** The app's sections, after the kit's (KitGallery's extraSections) */
    std::vector<GallerySection> extraSections;
    /** The palettes the picker offers, by id; empty for every one registered (tmui::Palettes::add adds an app's) */
    std::vector<std::string> palettes;
    /** The same for fonts */
    std::vector<std::string> fonts;
    /** Stylesheets the app's sections need, like "app://rcss/app.rcss", after the kit's */
    std::vector<std::string> stylesheets;
};

/**
 * Opens the gallery and runs it until it's closed (KitGallery): every kit component in every state, with pickers
 * for the palette, font, mode and reduce transparency. Takes the tm-gallery command line:
 *
 *     --palette ID --font ID --light --solid   the theme to start with (otherwise the last one picked)
 *     --size WxH                              window size in dp; narrow windows get one column
 *     --section ID                            start scrolled to a section
 *     --screenshot FILE                       draw a few frames, save the last one as a PNG, exit; with a fixed
 *                                             clock and no input, so it's the same every run
 *     --scale N                               N pixels per dp, rather than the display's
 *     --only ID                               only that section
 *     --fit                                   size the window to the page's height
 *     --press ACTION                          click the element with that action once it's up
 *     --live                                  read the gallery's own files from the source tree
 *
 * Returns the exit code
 */
int runGallery(int argc, char** argv, const GalleryOptions& options = {});

/** A faint caption over a row of samples, naming the state they show (Specimen). Returns the row to add them to */
Rml::Element* addSpecimen(Rml::Element* parent, std::string_view label);

} // namespace tmui
