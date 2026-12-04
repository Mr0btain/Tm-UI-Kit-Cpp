# Tm-UI-Kit-Cpp

A C++ port of [Tm-UI-Kit](https://github.com/Mr0btain/Tm-UI-Kit), so C++ apps get the same look: the Bench, Copper
and Mono palettes, Barlow/Atkinson/JetBrains Mono type, glass floating layers and the `Tm*` components. Built on
[RmlUi](https://github.com/mikke89/RmlUi) and SDL3, for Windows (x64, arm64), Linux (x64, arm64) and macOS.

Early days: Phase 0 (the spike) is under way. See [docs/PLAN.md](docs/PLAN.md) for the plan and
[docs/PHASE0.md](docs/PHASE0.md) for where the spike stands.

```bash
cmake --preset release
cmake --build --preset release
./build/release/spike/tm-spike
```

Licenses: the kit will be MIT like Tm-UI-Kit (no LICENSE file yet). Fonts are SIL Open Font License, icons are Feather (MIT); see `assets/licenses/`.
