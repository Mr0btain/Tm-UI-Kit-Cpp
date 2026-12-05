# Using the kit in an app

The whole of a small app is in [`examples/hello`](../examples/hello): a window, one screen with a field and a button,
and a snackbar. This walks through the same steps.

## Adding the kit

Copy [`cmake/TmUiKit.cmake`](../cmake/TmUiKit.cmake) into the app's `cmake` folder, then:

```cmake
cmake_minimum_required(VERSION 3.25)
project(Workshop LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 20)

include(cmake/TmUiKit.cmake)
tmui_add_kit(TAG v0.1.0)

add_executable(workshop src/main.cpp)
target_link_libraries(workshop PRIVATE TmUiKit::tmui)
```

The kit is built from source, from the first of these, the same order the Kotlin apps use for Tm-UI-Kit:

1. `TMUI_SOURCE_DIR`: a checkout, given as `-DTMUI_SOURCE_DIR=...` or in the environment.
2. `<TM_SHARED_LIBS_DIR>/Tm-UI-Kit-Cpp`, with `TM_SHARED_LIBS_DIR` the folder you keep the checkouts in.
3. `../Tm-UI-Kit-Cpp`, checked out next to the app.
4. The GitHub mirror at `TAG`, downloaded on the first configure. `TM_SHARED_LIBS_REMOTE=<url>` downloads it from
   somewhere else, like Gitea.

With a checkout (1 to 3), changes to the kit show up in the app straight away. Moving to a new release is changing
`TAG`. The kit brings SDL3, RmlUi, FreeType and lunasvg with it; the first build takes a few minutes.

## The window and a screen

```cpp
#include <tmui/tmui.hpp>
#include <SDL3/SDL_main.h>

TMUI_DECLARE_RESOURCES(app)

int main(int, char**)
{
    tmui::Resources::mount("app", TMUI_RESOURCES(app));
    auto app = tmui::App::create({.window = {.title = "Workshop"}, .organization = "Mr0btain", .appName = "Workshop"});
    if (!app)
        return 1;
    Rml::ElementDocument* home = app->loadDocument("app://screens/home.rml");
    app->onAction("save", [&](Rml::Element&) { save(); });
    return app->run();
}
```

```cmake
# Screens, stylesheets and icons built into the app, read as app://... (FILES are relative to ROOT)
file(GLOB_RECURSE screens CONFIGURE_DEPENDS RELATIVE "${CMAKE_CURRENT_SOURCE_DIR}/ui" "${CMAKE_CURRENT_SOURCE_DIR}/ui/*")
tmui_embed_resources(workshop NAME app ROOT "${CMAKE_CURRENT_SOURCE_DIR}/ui" FILES ${screens})
```

A screen links the kit's three stylesheets, then its own:

```html
<rml>
<head>
    <link type="text/rcss" href="tm://rcss/tm-tokens.rcss"/>
    <link type="text/rcss" href="tm://rcss/tm-base.rcss"/>
    <link type="text/rcss" href="tm://rcss/tm-components.rcss"/>
    <link type="text/rcss" href="home.rcss"/>
</head>
<body>
    <tm-panel title="Customer" icon="user">
        <tm-field id="name" label="Name"/>
        <div class="tm-button-row"><tm-button action="save">Save</tm-button></div>
    </tm-panel>
</body>
</rml>
```

[CORE.md](CORE.md) covers the app, resources, actions, the size class and the platform services (pickers,
clipboard, settings). [COMPONENTS.md](COMPONENTS.md) has every component in markup and C++, and
[THEME.md](THEME.md) the colors, type and variables.

## Palettes and fonts

```cpp
tmui::Palette forest = tmui::Palettes::byId("bench");    // start from one of the kit's
forest.id = "forest";
forest.name = "Forest";
forest.dark.accent = {.color = {110, 207, 151}, .on = {10, 30, 18}, .soft = {110, 207, 151, 41}};
forest.light.accent = {.color = {30, 122, 70}, .on = {255, 255, 255}, .soft = {30, 122, 70, 31}};
tmui::Palettes::add(forest);

auto app = tmui::App::create({.theme = {.palette = "forest"}, .appName = "Workshop"});
```

Ids are saved in the user's settings, so don't change one once it's released. `tmui::Fonts::add` adds a font the same
way. The theme the user picks is remembered between runs (`AppOptions::rememberTheme`).

## The app's own components

When a screen needs something the kit doesn't have, make it once, from kit parts, and use it everywhere: an RCSS
class built on the kit's variables (`var(--tm-space-md)`, `var(--tm-radius-panel)`, `var(--tm-surface)`) and text
classes (`tm-body`, `tm-caption`), with a C++ function that puts it together. Then show it in the app's gallery in each
of its states. If it'd suit other apps too, add it to the kit instead.

## The app's gallery

```cmake
add_executable(workshop-gallery src/gallery.cpp)
target_link_libraries(workshop-gallery PRIVATE TmUiKit::gallery)
```

`tmui::runGallery` shows the kit's sections and then the app's, with its palettes in the picker. See
[GALLERY.md](GALLERY.md) and [`gallery/example`](../gallery/example).

## Keeping screens on the kit

```cmake
enable_testing()
tmui_check_rules(screens-use-the-kit PATHS ui src/screens)
```

A test that fails when a screen sets its own colors, text sizes, corner radii or fonts, and says what to use instead.
See [CORE.md](CORE.md#keeping-screens-on-the-kit).

## Shipping

Everything is linked statically and the kit's assets are built in, so an app is one executable. Pass on the kit's
[LICENSE](../LICENSE) and [THIRD_PARTY_NOTICES.md](../THIRD_PARTY_NOTICES.md) with it. On Windows, an app built as a
GUI program (`WIN32_EXECUTABLE`) has no console window; `<SDL3/SDL_main.h>` gives it the entry point it needs.
