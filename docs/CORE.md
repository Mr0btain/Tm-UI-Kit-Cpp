# Core

How an app runs the kit: the app and its loop, files, elements and callbacks, focus, menus and dialogs. Colors, type
and the theme are in [THEME.md](THEME.md).

## An app

```cpp
#include <tmui/tmui.hpp>

TMUI_DECLARE_RESOURCES(workshop)   // the app's own files, built in (see Resources)

int main()
{
    tmui::Resources::mount("app", TMUI_RESOURCES(workshop));

    auto app = tmui::App::create({.window = {.title = "Workshop"}, .theme = {.palette = "copper"}});
    if (!app)
        return 1;
    app->loadDocument("app://screens/home.rml");
    app->onAction("save", [&](Rml::Element&) { saveTicket(); });
    return app->run();
}
```

`App::create` opens the window (DirectX 12 on Windows, OpenGL 3.3 elsewhere), starts RmlUi with the kit, loads the
fonts and applies the theme. It also creates a context that follows the window's size and scale.

`run()` only draws a frame when something changed: input, an animation, the caret blinking in a text field, a task
from `post()`, or `requestRedraw()`. An idle window uses no CPU or GPU. Apps with their own loop call `frame()` each
turn. Its `FrameOptions` can skip the wait (for benchmarks) or save a screenshot (OpenGL for now).

`post(task)` runs a task on the UI thread and is safe from any thread. Use it to hand results from worker threads to
the UI.

Without App: set RmlUi's system and render interfaces (a `tmui::Window` provides both), call `tmui::initialise()`,
create a context and call `Theme::apply` on it. `tmui::shutdown()` at the end.

## Resources

Files are addressed as `scheme://path`. The kit's own are built into the library as `tm://`:

| Path | What |
|---|---|
| `tm://rcss/tm-tokens.rcss`, `tm-base.rcss`, `tm-components.rcss` | The kit's stylesheets |
| `tm://icons/<name>.svg` | Feather icons, white, tinted with `image-color` |
| `tm://fonts/...` | Barlow, Atkinson Hyperlegible, JetBrains Mono |
| `tm://textures/noise.tga` | The glass grain |
| `tm://licenses/...` | Font and icon licenses, for an about screen |

An app builds its own files in the same way, in CMake:

```cmake
file(GLOB_RECURSE UI_FILES CONFIGURE_DEPENDS ui/*)
tmui_embed_resources(workshop NAME workshop ROOT "${CMAKE_CURRENT_SOURCE_DIR}/ui" FILES ${UI_FILES})
```

and mounts them with `Resources::mount("app", TMUI_RESOURCES(workshop))`. A folder on disk works too:
`Resources::mount("app", "/path/to/ui")`. Paths without a scheme are ordinary files. Relative links resolve within
their scheme, so `../icons/logo.svg` in `app://screens/home.rml` is `app://icons/logo.svg`.

While working on the kit's stylesheets, set `TMUI_ASSETS_DIR` to the source tree's `assets` folder. `tm://` then
reads from disk, so you don't have to rebuild after each edit.

## Elements and callbacks

Components are RmlUi elements, so markup can use them:

```html
<tm-button variant="secondary" size="small" icon="check" action="save">Save customer</tm-button>
```

Each also has a C++ wrapper. A wrapper is a handle that creates or wraps the element and connects callbacks:

```cpp
tmui::Button(row, "Save customer", {.icon = "check"}).onClick([&] { save(); });
tmui::Button(document->GetElementById("save")).setDisabled(true);
```

There are three ways to react to input:

- `action="name"` in markup with `app->onAction("name", handler)`: the screen's markup names what each control does.
- The wrappers' `onClick` and friends.
- `tmui::listen(element, Rml::EventId::..., handler)` for any RmlUi event. The listener goes away with the element.

Click handlers don't run for disabled elements (`disabled` attribute or `tm-disabled` class) or busy ones
(`loading="true"`). Enter and Space activate
whatever is focused, like a click.

The components themselves are listed in [COMPONENTS.md](COMPONENTS.md).

## Hover, press and focus

Anything with `tm-clickable` and a `<div class="tm-tint"/>` first inside gets the kit's tint: 6% on hover, 12% while
pressed. Disabled controls are drawn at 40% and skipped by Tab.

The accent focus ring (`:focus-visible`) shows for keyboard focus only, as in Interaction.kt. Tab and the arrow keys
show it. Clicking or tapping focuses a control without it, and pressing the focused control hides it. To focus from
code, use `tmui::focus(element)`: it shows the ring only if the user was last on the keyboard. The ring is drawn
inside the control, so focusing doesn't move anything.

Tab follows document order through everything focusable. Pressing part of a control (a switch's thumb, a
checkbox's label) focuses the control itself, so Enter and Space work on it next.

## Menus and dialogs

```cpp
tmui::openMenu(button, {
    {.text = "Assign to bay 2", .onClick = [&] { assign(2); }, .icon = "inbox"},
    {.text = "Mark ready", .onClick = [&] { markReady(); }, .selected = true},
    {.text = "Delete", .onClick = [&] { askDelete(); }, .destructive = true},
});

tmui::confirm(context, {.title = "Delete ticket 1042?", .message = "This can't be undone.",
                        .confirmText = "Delete", .destructive = true},
              [&] { deleteTicket(); });

auto dialog = tmui::Dialog::open(context, {.title = "Rename ticket", .dismissOnOutsideClick = false});
dialog.content()->SetInnerRML("<input type='text' id='name'/>");
dialog.addAction("Cancel", {.variant = tmui::Variant::Ghost}, [dialog]() mutable { dialog.close(); });
```

Both are overlays (`tmui::Overlay`): each is a document over the whole window, and it is modal.

- **Input:** nothing underneath gets input until the overlay closes. Tab cycles inside it.
- **Closing:** Escape closes it. Pressing outside a menu closes it. Clicking the scrim closes a dialog, unless
  `dismissOnOutsideClick` is off.
- **Focus:** when it closes, focus returns to where it was, with the ring if the user is on the keyboard.
- **Menus** open below their anchor, or above it when there's more room there, and stay inside the window. They
  focus the current choice. Up, Down, Home and End move between items. Picking an item closes the menu and then runs
  the item's callback.
- **Look:** overlays follow the context's theme and size class. The stylesheets of the document that opened them
  apply inside too, so an app's own styles work in its dialogs.

`tmui::Overlay::open(context, rml, options)` is the base for other popups (dropdowns, pickers). Put
`class="tm-overlay-panel"` on the part that counts as inside.

Not yet: menus that open while typing and leave focus in the text field (Kotlin's `focusable = false`, for search
suggestions; Phase 3). Open and close animations are also missing: RmlUi's opacity layer would hide the glass blur
while fading, so this needs a different approach.

## Size class

Windows at least 600dp wide are `SizeClass::Wide`; narrower ones are `Compact`. The threshold is set by
`AppOptions::wideFrom`. Every document's body gets `tm-wide` or `tm-compact`, so stylesheets can switch layouts, and
`app->onSizeClassChange(...)` reports changes. The app shell in Phase 3 uses it to pick between the nav rail and the
bottom bar, like `TmAppShell(wide = ...)`.

## Platform

`tmui::Platform` is what the kit needs from the system: pickers, the clipboard, opening links and files, and
settings. `tmui::App` makes the SDL one; `app->platform()` reaches it, and so does `tmui::platform()` from anywhere,
which is how `PathField::browseForFolder` finds it. `app->setPlatform(...)` swaps the whole thing, say for the app's
own pickers or a fake in tests.

```cpp
auto app = tmui::App::create({.organization = "Mr0btain", .appName = "Tuners Toolkit"});
app->platform().pickFiles({.title = "Add videos", .filters = {{"Videos", "mkv;mp4"}}, .many = true},
    [&](std::vector<std::string> paths) { add(paths); });   // on the UI thread; empty if cancelled
app->platform().openUrl("https://example.com/help");
app->platform().settings().set("last.folder", folder);
```

- **Pickers** are SDL's: the xdg portal (or zenity) on Linux, the system ones on Windows and macOS. They don't block:
  the answer comes later on the UI thread, even though SDL may give it from another thread. One that answers after
  the app has gone is dropped.
- **`openUrl`** opens http, https and mailto links only, since other schemes can run programs. `openPath` opens a
  local file or folder with its usual app.
- **Settings** go in `SDL_GetPrefPath(organization, appName)/settings.txt` (on Linux,
  `~/.local/share/<organization>/<appName>/`), a `key=value` a line, written again on every change through a temporary
  file. With no `appName` they're kept in memory only. With `AppOptions::rememberTheme` (on by default) the app starts
  with the theme saved last time and `applyTheme()` saves it, so `AppOptions::theme` is only the first run's.
- **Dropped files:** `droppedPaths` turns `file:` URIs into local paths (`ep%201.mkv` is `ep 1.mkv`), and leaves out
  links and files on other computers. `droppedPathsFromText` reads `text/uri-list`. The window uses both for what's
  dropped on it, then hands the paths to the drop zone underneath.

## Keeping screens on the kit

Colors, text sizes, corner radii and fonts belong in the kit, or in an app's own components built on it, so changing
one there changes it everywhere (KitRules). `tools/tm_rules.py` checks an app's screens, and `tmui_check_rules` adds
it as a test:

```cmake
tmui_check_rules(screens-use-the-kit PATHS ui src/screens)
```

It fails on:

- hex, `rgb()`, `rgba()`, `hsl()` and named colors: use the theme's `var(--tm-...)` colors
- `font-size`: use the text classes (`tm-display`, `tm-title`, `tm-subtitle`, `tm-body`, `tm-label`, `tm-caption`)
- `border-radius` other than `var(--tm-radius-...)` or 0
- `font-family` other than `var(--tm-font-text)` or `var(--tm-font-mono)`
- in C++, `Rml::Colourb` made from numbers, and strings that are colors

It reads RCSS files, `<style>` blocks and `style="..."` in RML, and `SetProperty("name", "value")` calls in C++,
skipping comments. `#ids` in selectors aren't colors. Each problem is listed as `path:line reason`. When one comes
up, use a kit component, or add one (to the kit, or as the app's own `Tm*` component with a gallery entry) and use
that. The gallery is checked the same way.

## Scrolling

`class="tm-scroll"` scrolls vertically and `tm-scroll-x` scrolls sideways too. Scrollbars are the kit's (TmScrollbar):
6dp, pill shaped, at least 40dp long, faint until hovered. Touch drags scroll with momentum.

## Screenshots (Linux arm64, from the spike's self-test)

| Menu, opened by mouse | Confirm dialog, keyboard focus | Dialog with the app's own field styles |
|---|---|---|
| ![menu](phase2/menu.png) | ![confirm](phase2/confirm-dialog-keyboard.png) | ![form](phase2/form-dialog.png) |
