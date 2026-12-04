# Tm-UI-Kit-Cpp

A C++ port of [Tm-UI-Kit](https://github.com/Mr0btain/Tm-UI-Kit), so C++ apps get the same look: the Bench, Copper
and Mono palettes, Barlow/Atkinson/JetBrains Mono type, glass floating layers and the `Tm*` components. Built on
[RmlUi](https://github.com/mikke89/RmlUi) and SDL3, for Windows (x64, arm64), Linux (x64, arm64) and macOS.

Early days: the theme (Phase 1) and the core framework (Phase 2) are in, and the components (Phase 3) are landing
in batches. See [docs/PLAN.md](docs/PLAN.md) for the plan, [docs/CORE.md](docs/CORE.md) for how an app uses the kit,
[docs/COMPONENTS.md](docs/COMPONENTS.md) for the components,
[docs/THEME.md](docs/THEME.md) for colors and type, and [docs/PHASE0.md](docs/PHASE0.md) for the spike.

```bash
cmake --preset release
cmake --build --preset release
./build/release/gallery/tm-gallery         # every component in every state, with theme pickers
./build/release/spike/tm-spike             # the test screen; --selftest drives it and checks the results
ctest --test-dir build/release              # unit tests
```

Licenses: the kit will be MIT like Tm-UI-Kit (no LICENSE file yet). Fonts are SIL Open Font License, icons are Feather (MIT); see `assets/licenses/`.
