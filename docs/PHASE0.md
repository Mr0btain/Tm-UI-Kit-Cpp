# Phase 0: Spike

Status: **in progress**. The spike builds and runs on Linux arm64. CI for the other four targets is written but
hasn't run yet: the repo has no remote.

## What's here

| Path | What it is |
|---|---|
| `CMakeLists.txt`, `CMakePresets.json`, `cmake/Dependencies.cmake` | The build. SDL3 3.4.22, FreeType 2.14.3, lunasvg 3.5.0, RmlUi 6.3 and stb, all fetched at pinned versions and linked statically |
| `include/tmui/Window.hpp`, `src/core/Window.cpp` | A window with its renderer: SDL3, plus RmlUi's SDL input code and its DX12 (Windows) or GL3 (others) renderer. It replaces RmlUi's sample backend, which needs SDL_image |
| `spike/` | The spike app (`tm-spike`) and its RML/RCSS: a TmWideShell-like layout, glass rail and header, buttons, text fields, a long list, theme and reduce-transparency toggles |
| `assets/` | The kit's fonts (from Tm-UI-Kit), Feather icons as SVG (stroke set to white so `image-color` tints them), a noise tile for the glass grain, and licenses |
| `.github/workflows/ci.yml` | Builds all five targets, draws screenshots and measures frame times on Linux |

## Running it

```bash
cmake --preset release            # Windows: windows-x64 or windows-arm64; macOS: macos-universal
cmake --build --preset release
./build/release/spike/tm-spike
```

Options: `--palette <id>`, `--font <id>`, `--light`, `--solid` (reduce transparency), `--simulate-touch` (the mouse
sends touch events), `--scroll <dp>`, `--screenshot <file.png>`, `--bench`, `--selftest [dir]`. F8 opens RmlUi's
debugger.

## Self-test

`tm-spike --selftest [dir]` drives the window with real SDL events and checks the results, saving screenshots to
`dir` (GL3 only). It covers everything from SDL's events onward; the OS's own input method and touch driver still need
a person (see below). CI runs it on every target.

| Check | How |
|---|---|
| Hover tints a button 6% | mouse motion onto "Save customer", reads the tint's computed opacity |
| Pressing tints it 12% | mouse button down |
| Releasing clicks it once | mouse button up, counts click events |
| Clicking focuses without the ring | the clicked button has focus but not `:focus-visible` (Phase 2) |
| Tab moves focus and shows the accent ring | Tab key; the next control is `:focus-visible`, the ring is drawn and doesn't change its size |
| Clicking a text field and typing enters text | click, then a text input event |
| IME composition shows in the field | a text editing event ("ni hao"), shown inline with an underline |
| IME commit replaces the composition | an empty editing event plus text input ("你好") |
| A click opens the menu under its button | Phase 2: mouse on "Ticket actions" |
| A click on an item picks it and closes the menu | the item's callback runs |
| Keyboard: Enter opens the confirm dialog, Tab stays inside, Escape closes | focus stays in the dialog, comes back to the button with the ring |
| Touch: tap opens the form dialog, tap Rename confirms | finger taps |
| Touch drag scrolls the list | finger down, 10 moves, finger up; the list scrolls over 100px |
| Touch tap picks a palette | finger tap on "Copper" |
| Mouse click switches to light mode and restyles the page | click "Light"; the page background is Copper's light background |

It found one bug: text fields were 2dp too short for their line, which clipped the IME composition underline. Fixed
(9dp vertical padding).

Building on Linux needs SDL3's dev packages; the list is in `ci.yml`. If some are missing, turn the matching SDL
feature off, for example `-DSDL_X11_XCURSOR=OFF -DSDL_WAYLAND=OFF`.

## Screenshots (Linux arm64, Adreno 690, 2x scale)

| Dark | Light |
|---|---|
| ![dark](phase0/dark.png) | ![light](phase0/light.png) |

| Glass over the scrolled list | Reduce transparency |
|---|---|
| ![glass](phase0/glass-over-list.png) | ![solid](phase0/reduce-transparency.png) |

## Findings so far

1. **The `tm` namespace can't be used.** It clashes with C's `struct tm` from `<ctime>`, which RmlUi pulls in. The
   namespace is `tmui::` and headers live under `include/tmui/`.
2. **Glass blur works, with one limit.** `backdrop-filter: blur()` blurs whatever is under the element, including
   scrolling content. At a sigma of 16dp or more, RmlUi 6.3 also leaves a faint sharp copy of the content (the same on
   freedreno and on Mesa's software renderer, so it's RmlUi rather than the driver). Chaining two smaller blurs doesn't
   avoid it. The Kotlin kit's 28dp haze radius is about a 16dp sigma; the spike uses 12dp, which is clean and looks
   close. Fix it in our copy of the GL3 renderer in Phase 2 or report it upstream, and check DX12 for the same thing.
3. **Performance is fine here.** `--bench` scrolls the list under the glass for 600 frames without vsync at
   2200x1440 on an Adreno 690 (freedreno): mean 3.0 ms, p99 4.0 ms with glass; mean 1.5 ms with reduce
   transparency. Still to measure: a low-end Windows machine and an Intel/AMD iGPU.
4. **CSS variables work for theming.** Palettes are `--tm-*` variables on `body`, and switching dark/light swaps a class.
   The default palette's variables have to sit on plain `body` too: on first load RmlUi resolves styles before the
   class from the RML applies, and warns about undefined variables otherwise.
5. **Bare text inside a flex container doesn't render.** `<button>Save</button>` with `display: flex` shows nothing;
   `<button><span>Save</span></button>` works. Components will always wrap their text (Phase 2's custom elements
   generate the markup anyway).
6. **Fonts need their family set explicitly.** `jbmono_medium.ttf` names itself "JetBrains Mono NL", which split the
   family. Fonts are now loaded with family and weight given, the same as `TmFonts.kt`.
7. **SVG icons tint fine.** Feather icons stored with a white stroke, tinted with `image-color`.
8. **HarfBuzz isn't part of RmlUi's library.** It's a sample font engine. The spike uses the FreeType engine, which
   has kerning and looks right. Phase 1 decides whether to bring in the HarfBuzz engine (for complex scripts and
   emoji) or stay on FreeType.

## Still to check before closing Phase 0

- [ ] CI green on all five targets (needs a remote to push to)
- [ ] DX12 on a real Windows x64 machine and a Windows arm64 machine: looks, blur, frame times, `--selftest`
- [ ] macOS: GL3 looks, frame times, `--selftest`
- [x] Input handling from SDL's events onward: hover, press, click, Tab focus, typing, IME composition and commit,
      touch drag and tap (`--selftest`, passing on Linux with the GPU and with Mesa's software renderer)
- [ ] IME with a real input method (Pinyin, Mozc/Anthy, Hangul) on Windows, macOS and Linux. Linux builds now have
      IBus on
- [ ] Touch on a real touch screen
- [x] Hover, press and focus look right (selftest screenshots). Phase 2 fixed the two problems found: the ring is
      drawn inside the control now, and it shows for keyboard focus only
- [ ] Decide: DX12 or GL3 on Windows, and whether any target needs reduce transparency on by default
