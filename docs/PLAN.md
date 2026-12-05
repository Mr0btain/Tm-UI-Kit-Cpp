# Tm-UI-Kit-Cpp: Plan

A C++ port of [Tm-UI-Kit](https://github.com/Mr0btain/Tm-UI-Kit) (Compose Multiplatform, Kotlin), so C++ projects
get the same look and feel: the Bench/Copper/Mono palettes, Barlow/Atkinson/JetBrains Mono type, glass floating
layers over a glowing backdrop, and the same `Tm*` components.

Built on **RmlUi** (HTML/CSS-like UI library, MIT) with **SDL3** for windows and input.

## Goals

- Look the same as the Kotlin kit, close enough that a screen built with either reads as the same product.
- Desktop targets: Windows x64 and arm64, Linux x64 and arm64, macOS (arm64 and x64, as a universal build).
- Usable by any C++ project, not just TicketMan and Tuners Toolkit: no app-specific dependencies, everything
  extendable by the app (palettes, fonts, icons, components, gallery sections).
- Permissive licenses only, so apps can link statically and ship one executable.

Out of scope for now: Android, iOS, web, screen reader support (RmlUi has none), right-to-left text.

## Decisions

| Topic | Decision | Why |
|---|---|---|
| UI library | RmlUi 6.3+ | MIT, `backdrop-filter` for glass, flexbox, CSS variables (6.3), IME on SDL, transitions |
| Window/input | SDL3 | One backend on all targets, high DPI, IME, touch, file drop events, file dialogs, clipboard |
| Renderer | DirectX 12 on Windows, OpenGL 3 on Linux and macOS | All three support RmlUi's filters; DX12 avoids weak OpenGL drivers on Windows arm64. RmlUi has no Metal renderer, macOS's GL 4.1 is enough |
| Text | FreeType font engine, system fallback fonts for CJK | RmlUi's HarfBuzz engine is only a sample; add it if an app needs complex scripts or color emoji |
| Icons | SVG (RmlUi SVG plugin) | The Kotlin kit's PNGs are Feather icons, which exist as MIT SVGs |
| Language | C++20 | |
| Build | CMake 3.25+ with presets, dependencies through `FetchContent` pinned to tags | No package manager required by apps; system packages allowed with an option |
| Namespace / target | `tmui::`, headers in `include/tmui/`, CMake target `TmUiKit::tmui` | `tm` clashes with C's `struct tm` (Phase 0 finding) |
| Theme source of truth | One token file, `tokens/tm-tokens.json` | The C++ (and later Kotlin) themes are generated from it, so the two kits can't drift |

## How the kit is shaped

### Two ways to use a component

Every component is a registered RmlUi custom element, so it works in RML markup:

```html
<tm-button variant="primary" icon="check" data-event-click="save">Save customer</tm-button>
```

and has a C++ wrapper for code-first screens, closer to how the Compose kit is used:

```cpp
auto save = tmui::Button(row, "Save customer", {.variant = tmui::Variant::Primary, .icon = "check"});
save.onClick([&] { saveCustomer(); });
```

The wrappers are thin: they create the element, set attributes and connect callbacks. Behavior lives in the element,
styling lives in RCSS.

### Theme

- `tm-tokens.json` holds palettes (dark and light for each), the type scale, spacing, corner radii, control sizes.
- `tools/gen_tokens.py` turns it into `assets/rcss/tm-tokens.rcss` (every token as a `--tm-*` variable, the default
  palette's colors, and the type classes) and `include/tmui/theme/Tokens.hpp` (the same values for C++). Generated
  files are committed, so apps never need Python.
- Components only use `var(--tm-...)`. `tmui::Theme::apply` sets the picked palette's colors and font as variables on
  each document's body. Details in [THEME.md](THEME.md).
- `tmui::Theme` is the runtime entry point: palette, font, dark mode, reduce transparency. Apps register their own
  palettes with `tmui::Palettes::add(...)` (same idea as `TmPalettes.all + own`).

### Glass

`backdrop-filter: blur()` blurs whatever was already drawn underneath, which is what `glassSource()` did in the
Kotlin kit, so it isn't needed here. The noise in the Kotlin glass needs a small custom shader or a tiled noise
image. Reduce transparency replaces glass with `surfaceRaised`, as now. RmlUi 6.3 leaves a faint sharp copy of the content
at a blur sigma of 16dp or more, so glass uses 12dp until that's fixed (see `PHASE0.md`).

### Resources

Fonts, icons and stylesheets are embedded in the library and read through an RmlUi `FileInterface` with a `tm://`
scheme. Apps can add their own files (icons, fonts, RCSS) under their own scheme.

### Platform services

One interface, `tmui::Platform`, with an SDL3 implementation: file and folder pickers, OS file drop, clipboard,
opening URLs, and a small settings store (palette id, font, dark mode). Apps can replace any part of it.

## Repository layout

```
CMakeLists.txt  CMakePresets.json
cmake/                 dependencies, resource embedding, TmUiKit.cmake for apps
tokens/tm-tokens.json
tools/                 gen_tokens.py, tm_rules.py
include/tmui/          public headers: App.hpp, theme/, components/, platform/
src/
  core/                app, window, render loop, renderer choice, file interface, element registration
  backends/            RmlUi's SDL3 platform and DX12/GL3 renderer files (copied from RmlUi, MIT)
  theme/
  components/          one folder per Kotlin package: foundation, buttons, inputs, files, selection,
                       search, containers, feedback, data, navigation
  platform/
assets/                fonts, icons (SVG), rcss
gallery/               the gallery app
tests/                 unit tests, visual tests and their reference images
docs/
```

## Phases

Estimates are for one developer. The total is about 9–14 weeks.

### Phase 0: Spike (1–2 weeks)

Status and findings: [PHASE0.md](PHASE0.md).

Prove the risky parts before building the kit.

- CMake skeleton, presets for each target, RmlUi + SDL3 + FreeType pulled in and building.
- Window on each target with the right renderer (DX12 on Windows, GL3 elsewhere), high DPI working.
- Hand-written Bench dark variables, the backdrop glow, a glass panel blurring a scrolling list behind it.
- One button with hover and press transitions, one text field with IME input.
- Touch: tap and drag-to-scroll on a touch screen (the LARGE control size is for counter and kiosk screens).
- CI building all five targets (see Phase 6) and uploading a screenshot from each.

**Done when** the glass looks right on all targets and stays smooth on a low-end machine, and all five builds pass.
**Decide:** keep DX12 on Windows or use GL3 everywhere; whether blur performance needs reduce transparency to be the
default on some machines.

### Phase 1: Tokens and theme (about 1 week)

Status: **done** on Linux arm64; CI runs the same tests on every target once there's a remote. How to use it:
[THEME.md](THEME.md). Screenshots: `docs/phase1/`. Type classes are named `tm-title` and so on, so they don't
collide with an app's own.

- Write `tm-tokens.json` from `TmPalettes.kt`, `TmTypography.kt`, `TmSpacing.kt`, `TmShapes.kt`,
  `TmControlSize.kt`: Bench, Copper, Mono, each dark and light.
- `gen_tokens.py` writing the RCSS variable sheets and `Tokens.hpp`.
- Base stylesheet: type classes (`display`, `title`, `subtitle`, `body-large`, `body`, `label`, `caption`,
  `numeric`, `numeric-large`, `numeric-display`, `numeric-hero`), surfaces, dividers.
- `tmui::Theme`: palette, font, dark mode and reduce transparency, all switchable at runtime.
- Fonts: bundle Barlow, Atkinson Hyperlegible, JetBrains Mono. The "System" font option needs a font file per OS
  (Segoe UI on Windows, the system font on macOS, fontconfig's default on Linux).

**Done when** a test window switches between all six palettes, both modes and all three fonts at runtime.

### Phase 2: Core framework (2–3 weeks)

Status: **done** on Linux arm64 (unit tests plus the spike's self-test, on the GPU and on Mesa's software renderer).
CI runs both on every target once there's a remote. How to use it: [CORE.md](CORE.md).

- `tmui::App` / `tmui::Window`: setup, render loop that only redraws on changes, DPI scaling, window size class
  (wide vs compact, used by the app shell). Done: idle CPU is near zero; `post()` hands work to the UI thread.
- Embedded resources and the `tm://` file interface. Done: `tmui_embed_resources` builds files into any target
  with CMake alone; apps mount theirs under their own scheme; `TMUI_ASSETS_DIR` reads `tm://` from disk while
  editing.
- Custom element registration and the C++ wrapper pattern, with callbacks (`onClick`, `onChange`, ...). Done with
  `tm-button`; `action="name"` in markup runs handlers registered with `onAction`.
- Interaction shared by everything clickable: hover and press tint, disabled alpha (0.4), and a focus ring that only
  shows for keyboard focus. RmlUi 6.3 has `:focus-visible` for Tab and arrow keys; the kit clears it on pointer
  presses and adds `tmui::focus()` for focus from code. Tab order is document order, disabled controls skipped.
- Overlay layer: popups anchored to an element (menus, dropdowns), modal dialogs with scrim, closing on outside
  click and Escape, focus kept inside the dialog. Done: each overlay is a modal RmlUi document; `openMenu`,
  `Dialog`, `confirm`.
- Styled scrollbars (`TmScrollbar`), scroll containers. Done: `tm-scroll`, `tm-scroll-x`.

Left for Phase 3: menus that leave focus in a text field (search suggestions), and open/close animations (RmlUi's
opacity layer hides the glass blur while fading).

**Done when** a test screen has a focusable button row, a menu that opens and closes correctly, and a modal dialog,
all working with mouse, keyboard and touch.

### Phase 3: Components (4–6 weeks)

Ported in batches, each with gallery entries as it lands. The Kotlin file is the spec for each one.

**3a. Foundation, buttons, feedback (about 1 week)**: done. See [COMPONENTS.md](COMPONENTS.md) and the gallery
(`gallery/`). `TmProgressBar` came along too.
`TmBackdrop`, `TmSurface` (base/raised/sunken), `TmGlassSurface`, `TmDivider`, `TmButton` (primary, secondary,
ghost, danger; small/medium/large; loading spinner), `TmIconButton`, `TmButtonRow`, `TmBadge`, `TmDot`, `TmNotice`,
`TmEmptyState`, `TmLoading`.

**3b. Inputs, search, selection (1–1.5 weeks)**: done, except `TmSwitchRow`, which moves to 3c with `TmListRow`.
`TmFieldFrame`, `TmTextField`, `TmPasswordField` (with the password strength logic and its tests), `TmFieldPair`,
`TmSearchField`, `highlightMatch` (with its tests), `TmDropdown`, `TmMenu`, `TmSegmented`, `TmFilterChip`,
`TmSwitch`, `TmCheckbox`, `TmRadio`.

**3c. Containers and dialogs (about 1 week)**: done, with `TmSwitchRow`, `TmPaneHeader`, `TmStickyHeader` and
`TmSectionLabel`. Snackbars auto-close after 4 seconds, or 10 with an action, where Compose keeps one with an action
until it's dismissed.
`TmPanel`, `TmPageHeader`, `TmListRow`, `TmTabs`, `TmScrollColumn`, `TmDialog`, `TmConfirmDialog`,
`TmConfirmDeleteDialog`, `TmTextEditDialog`, `TmFullScreenDialog`, `TmSnackbarHost` and its queue.

**3d. Data, navigation, files (1.5–2 weeks)**: done. Lazy columns need row heights up front (there's no
measuring), so log lines don't wrap and are selected whole lines at a time. The stepper takes the last step that can
be opened rather than a function. Drop zones already take the window's file drops through SDL; Phase 4 adds the
pickers and parsing dropped text.
- `TmLazyColumn`: a custom element that only creates rows on screen, for long lists.
- `TmTable` taking a column and row model, `TmStatTile`, `TmCountBar`, `TmKeyValueRow`.
- `TmLogTerminal` taking a generic `tmui::LogLine` (time, level, tag, message, stack trace) instead of Tm-AppLogger's
  type, virtualized, with selectable and copyable text (needs a custom element, RmlUi only selects inside inputs).
- `TmAppShell` (wide: nav rail that expands; compact: bottom bar), `TmNavRail`, `TmBottomNav`, `TmTopBar`,
  `TmStepper`.
- `TmPathField`, `TmDropZone` (on top of Phase 4's file drop).

**Done when** every component in the Kotlin README exists, in every state the Kotlin gallery shows.

### Phase 4: Platform services (about 1 week, alongside Phase 3)

`tmui::Platform` with the SDL3 implementation: file and folder pickers, OS file drop (and the dropped paths parsing,
ported with its tests), clipboard, open URL, settings store. Apps can swap any of them for their own.

Done; see [CORE.md](CORE.md#platform). Apps swap the whole platform rather than one service at a time. Added:
save pickers, `openPath`, Windows paths and `text/uri-list` in the dropped paths parsing, and the theme remembered
between runs. `openUrl` only opens http, https and mailto links.

### Phase 5: Gallery, tests and rules (1–2 weeks): done

- **Gallery app (done, 5b):** every component in every state, with palette, mode, font and reduce transparency
  pickers. Apps add their own sections and palettes, as with `KitGallery(extraSections = ...)`: see
  [GALLERY.md](GALLERY.md).
- **Unit tests:** password strength, highlight match, dropped paths, token generation.
- **Visual tests (done, 5c; see [VISUAL_TESTS.md](VISUAL_TESTS.md)):** render each gallery section off-screen to PNG and compare against committed reference images
  with a tolerance. Also produce side-by-side images with the Kotlin kit's `KitGalleryRenderTest` output for review.
  Skia and FreeType draw text slightly differently, so that comparison is reviewed by eye, not pass/fail.
- **Rules checker (done, 5a):** `tools/tm_rules.py`, the port of `KitRules`, run from an app's tests or CI. It fails on hex or
  `rgb()` colors and `Rml::Colourb` literals in app code, hand-set `font-size` and `border-radius` in app RCSS, and
  `font-family` outside the kit. Apps add new things to the kit, or as their own `Tm*` component with a gallery
  entry, then use them.

### Phase 6: Packaging, CI, release (about 1 week): done but the pilot

Done: `cmake/TmUiKit.cmake` (`tmui_add_kit`, apps copy it in), `examples/hello` built by CI the way an app adds the
kit, `docs/USING.md`, LICENSE and THIRD_PARTY_NOTICES.md, a sanitizer job, and a release with each target's gallery on
`v*` tags. Version 0.1.0 (`tmui/Version.hpp`). Left: the pilot screen below, which waits on a C++ app to port into.

- **CI matrix** (GitHub-hosted runners, plus Gitea runners if wanted):

  | Target | Runner |
  |---|---|
  | Windows x64 | `windows-latest` |
  | Windows arm64 | `windows-11-arm` |
  | Linux x64 | `ubuntu-24.04` |
  | Linux arm64 | `ubuntu-24.04-arm` |
  | macOS universal | `macos-latest` |

  Each job builds the library and gallery and runs the unit tests. Visual tests run on one target with fixed
  rendering settings so the reference images stay stable.
- **Using it from an app**, the same order the Kotlin kit uses: `TMUI_SOURCE_DIR` or `<sharedLibsDir>/Tm-UI-Kit-Cpp`,
  then `../Tm-UI-Kit-Cpp`, then `FetchContent` from the GitHub mirror at the tag the app pins. Shipped as
  `cmake/TmUiKit.cmake`.
- Releases are `v*` tags. A `docs/USING.md` with a minimal app, adding palettes, components and gallery sections.
- License file covering the kit (MIT), fonts (OFL), Feather icons (MIT) and the dependencies.
- Port one real screen from TicketMan or Tuners Toolkit as a pilot, and fix what it finds.

## Additions over the Kotlin kit

These make the kit usable by projects other than the two current apps:

1. The shared token file, which can later generate the Kotlin theme too.
2. SVG icons, and apps registering their own.
3. Runtime registries for palettes, fonts, icons and gallery sections.
4. The `tmui::Platform` services layer.
5. Generic models: `tmui::LogLine` for the terminal, column and row models for tables and lazy lists.
6. Components usable from RML markup or C++.
7. The rules checker and visual tests, so apps stay on the kit's look.

## Risks

| Risk | What we do |
|---|---|
| Blur too slow on low-end or arm64 machines | Measured in Phase 0. Smaller blur radius, blur at lower resolution, or reduce transparency on by default there |
| Windows arm64 GPU drivers | DX12 renderer on Windows; CI on a real arm64 runner |
| OpenGL deprecated on macOS | Works today. If Apple removes it, switch macOS to RmlUi's Vulkan renderer through MoltenVK |
| No `:focus-visible` in RmlUi | Not a problem: RmlUi 6.3 has it for keyboard navigation; the kit handles pointer presses and focus from code (Phase 2) |
| Text selection only in inputs | Custom element for `TmLogTerminal` (Phase 3d) |
| Touch scrolling behavior | Checked in the Phase 0 spike |
| No screen reader support | Accepted for now. Apps that need it should use something else |
| Large blur radius leaves a sharp ghost (RmlUi 6.3) | 12dp for now; fix in our renderer copy or upstream (still open) |
| RmlUi upstream changes | Pin to a tag, update on purpose, visual tests catch changes |

## Open questions

- Which app is the pilot, TicketMan or Tuners Toolkit, and which screen?
- Minimum OS versions: proposed Windows 10 (DX12), macOS 11, Linux with glibc from Ubuntu 22.04.
- Does the Kotlin kit move to the shared token file now or later?
