# Tm-UI-Kit-Cpp

A C++ port of [Tm-UI-Kit](https://github.com/Mr0btain/Tm-UI-Kit) dony by AI. Mostly just to see how much of a performance
increase we can get with out apps. C++ apps get the same look: the Bench, Copper and Mono palettes, Barlow/Atkinson/JetBrains
Mono type, glass floating layers and the `Tm*` components. Built on [RmlUi](https://github.com/mikke89/RmlUi) and SDL3, for 
Windows (x64, arm64), Linux (x64, arm64) and macOS.

Version 0.1.0: the theme, the app framework, every Kotlin component, platform services (file pickers, clipboard,
settings, drag and drop), the gallery and visual tests.

- [docs/USING.md](docs/USING.md): adding the kit to an app (start here; [`examples/hello`](examples/hello) is a whole
  small app)
- [docs/CORE.md](docs/CORE.md): the app, resources, actions, the platform services
- [docs/COMPONENTS.md](docs/COMPONENTS.md): every component, in markup and C++
- [docs/THEME.md](docs/THEME.md): colors, type and variables
- [docs/GALLERY.md](docs/GALLERY.md) and [docs/VISUAL_TESTS.md](docs/VISUAL_TESTS.md)
- [docs/PLAN.md](docs/PLAN.md): how the port was planned

```bash
cmake --preset release
cmake --build --preset release
./build/release/gallery/tm-gallery         # every component in every state, with theme pickers
./build/release/spike/tm-spike             # the test screen; --selftest drives it and checks the results
ctest --test-dir build/release              # unit tests
python3 tools/visual_test.py                # visual tests (Linux)
```

MIT licensed, like Tm-UI-Kit ([LICENSE](LICENSE)). The fonts are SIL Open Font License and the icons Feather (MIT);
[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) lists them and the libraries built in.
