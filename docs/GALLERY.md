# Gallery

The gallery (KitGallery) shows every kit component in every state, with pickers for the palette, font, mode and
reduce transparency. Check a component there before using it on a real screen. `tm-gallery` is the kit's;
`TmUiKit::gallery` is the same thing as a library, for an app's own gallery with its components added after the kit's.

```cpp
#include <tmui/Gallery.hpp>
#include <tmui/tmui.hpp>
#include <SDL3/SDL_main.h>

int main(int argc, char** argv)
{
    tmui::Palettes::add(myPalette());           // shows in the picker
    tmui::GalleryOptions options;
    options.appName = "Workshop gallery";       // where the picked theme is remembered
    options.stylesheets = {"app://rcss/app.rcss"};
    options.extraSections.push_back({
        .id = "tickets",
        .title = "Ticket cards",
        .description = "Our own component, built from kit parts",
        .rml = "",                               // RML under the title, and/or
        .build = [](Rml::Element* section, tmui::App& app) {
            Rml::Element* row = tmui::addSpecimen(section, "Open, waiting and done");
            addTicketCard(row, ...);
        },
    });
    return tmui::runGallery(argc, argv, options);
}
```

```cmake
target_link_libraries(workshop-gallery PRIVATE TmUiKit::gallery)
```

- `GalleryOptions::palettes` and `fonts` limit the pickers to those ids; empty offers every one registered.
- `addSpecimen` is Specimen: a faint caption naming the state, over a row of samples that wraps.
- [`gallery/example/main.cpp`](../gallery/example/main.cpp) (`tm-gallery-example`) is a whole one: a Forest palette
  and a ticket card section, styled by `example.rcss` with the kit's variables only, and checked by the rules.

## Command line

| | |
|---|---|
| `--palette ID --font ID --light --solid` | The theme to start with. Otherwise it's the one picked last time |
| `--size WxH` | Window size in dp. Below 1100dp wide the sections are in one column |
| `--section ID` | Start scrolled to a section |
| `--screenshot FILE` | Draw a few frames, save the last as a PNG, and exit (OpenGL only) |
| `--press ACTION` | Click the element with `action="ACTION"` once it's up, to screenshot dialogs |
| `--live` | Read the gallery's own files from the source tree, so edits show without a rebuild |

F8 opens RmlUi's debugger.

![An app's gallery with its own palette and section](phase3/gallery-example.png)
