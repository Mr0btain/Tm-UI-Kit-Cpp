# Theme

The kit's colors, type, spacing, corners and control sizes all come from one file, `tokens/tm-tokens.json`, the
same values as Tm-UI-Kit's `theme` package. Screens use them through RCSS variables and never hard code them.

## Files

| File | What it is |
|---|---|
| `tokens/tm-tokens.json` | The tokens. Edit this, then run `python3 tools/gen_tokens.py` |
| `assets/rcss/tm-tokens.rcss` | Generated. Every token as a `--tm-*` variable on `body` (the default palette's colors), and the type classes |
| `include/tmui/theme/Tokens.hpp` | Generated. The same tokens as C++ constants, in `tmui::tokens` |
| `assets/rcss/tm-base.rcss` | Hand written. The basics RmlUi lacks, the backdrop, surfaces, glass, dividers, the hover/press tint and focus ring, scrollbars |
| `assets/rcss/tm-components.rcss` | Hand written. The components: tm-button, menus, dialogs |
| `include/tmui/Theme.hpp` | `tmui::Theme`, `tmui::Palettes`, `tmui::Fonts` |

A test (`tokens-up-to-date`) fails if the generated files don't match the JSON.

## Using it

With `tmui::App` (see [CORE.md](CORE.md)), the theme is part of the app:

```cpp
auto app = tmui::App::create({.theme = {.palette = "copper", .font = "barlow", .dark = true}});
app->loadDocument("app://screens/home.rml");

app->theme().setDark(false);   // the user flips to light mode
app->applyTheme();
```

Without App, after `tmui::initialise()` (which loads the kit's fonts, the device's font and CJK fallbacks):

```cpp
tmui::Theme theme({.palette = "copper"});
theme.apply(context);          // every document in the context, and documents loaded later (dialogs, menus)
```

Each document links the kit stylesheets before its own:

```html
<link type="text/rcss" href="tm://rcss/tm-tokens.rcss"/>
<link type="text/rcss" href="tm://rcss/tm-base.rcss"/>
<link type="text/rcss" href="tm://rcss/tm-components.rcss"/>
```

`apply` sets the palette's colors and the text font as variables on each document's `body`, and these classes:
`tm-dark` or `tm-light`, `tm-solid` with reduce transparency on, and `tm-palette-<id>`.

## Variables

| Group | Variables |
|---|---|
| Colors | `--tm-background`, `--tm-glow`, `--tm-glass`, `--tm-surface`, `--tm-surface-raised`, `--tm-surface-sunken`, `--tm-hairline`, `--tm-outline`, `--tm-text`, `--tm-text-muted`, `--tm-text-faint`, `--tm-scrim`, `--tm-scrollbar` (textFaint at half alpha) |
| Tones | for each of `accent`, `success`, `warning`, `danger`, `neutral`: `--tm-<tone>`, `--tm-on-<tone>`, `--tm-<tone>-soft` |
| Fonts | `--tm-font-text` (the picked font), `--tm-font-mono` (JetBrains Mono) |
| Spacing | `--tm-space-xxs` 2, `xs` 4, `sm` 8, `md` 12, `lg` 16, `xl` 24, `xxl` 32 (dp) |
| Corners | `--tm-radius-chip` 6, `control` 10, `panel` 14, `sheet` 18, `pill` |
| Control sizes | `--tm-control-<small/medium/large>-<height/padding/icon>` |
| Glass | `--tm-glass-blur`, `--tm-glass-noise` |
| Interaction | `--tm-hover-alpha`, `--tm-pressed-alpha`, `--tm-disabled-alpha` |

## Classes

- Type: `tm-display`, `tm-title`, `tm-subtitle`, `tm-body-large`, `tm-body`, `tm-label`, `tm-caption`, and for
  numbers `tm-numeric`, `tm-numeric-large`, `tm-numeric-display`, `tm-numeric-hero`. Every class name starts with
  `tm-` so it won't collide with an app's own.
- Text color: `tm-muted`, `tm-faint`.
- Surfaces: `tm-surface` (with `tm-raised`, `tm-sunken`, `tm-borderless`), `tm-glass` with a `<div class="tm-noise"/>`
  first inside, `tm-divider` (with `tm-vertical`).
- Clickable: `tm-clickable` with a `<div class="tm-tint"/>` first inside, and `tm-disabled`. Components like
  `tm-button` generate this markup.
- Scrolling: `tm-scroll` (vertical), `tm-scroll-x`.
- Size class, on body: `tm-wide` or `tm-compact` (see [CORE.md](CORE.md)).

## Adding palettes and fonts

An app adds its own at startup, and they show up wherever palettes and fonts are listed:

```cpp
tmui::Palette brand = tmui::Palettes::byId("bench");   // start from a kit palette
brand.id = "brand";                                      // saved in settings, don't change it later
brand.name = "Brand";
brand.dark.accent = {{0xff, 0x6b, 0x00, 0xff}, {0x1a, 0x0b, 0x00, 0xff}, {0xff, 0x6b, 0x00, 0x29}};
tmui::Palettes::add(brand);

tmui::Fonts::add({"inter", "Inter", "Neutral and wide", "Inter",
    {{"app://fonts/Inter-Regular.ttf", 400}, {"app://fonts/Inter-SemiBold.ttf", 600}}});   // before App::create
```

A palette the kit should ship goes in `tm-tokens.json` instead, and into Tm-UI-Kit's `TmPalettes.kt`.

## The System font

"System" uses the device's own UI font: Segoe UI on Windows, San Francisco on macOS, and fontconfig's `sans-serif` on
Linux. If it can't be found, Barlow stands in under the same name. `Fonts::load` also adds fallback fonts for
Chinese, Japanese and Korean (Microsoft YaHei, Yu Gothic and Malgun Gothic on Windows; PingFang, Hiragino and Apple SD
Gothic Neo on macOS; fontconfig's choice on Linux), so text in those scripts shows whatever font is picked.

## Text shaping

Text uses RmlUi's FreeType font engine, which handles kerning, and the fallback fonts cover CJK. RmlUi's HarfBuzz
engine exists only as a sample, so the kit doesn't use it for now. Bring it in if an app needs complex scripts
(Arabic, Devanagari, Thai) or color emoji.
