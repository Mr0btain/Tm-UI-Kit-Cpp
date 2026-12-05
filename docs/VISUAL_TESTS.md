# Visual tests

`tools/visual_test.py` draws gallery sections and compares them with the pictures in `tests/visual/reference`. CI
runs it on Linux; when a case differs, the new pictures and the differences (in red) are in the job's artifact.

```sh
python3 tools/visual_test.py              # every case; new pictures and differences go in build/visual
python3 tools/visual_test.py logs fields  # some of them (--list names them all)
python3 tools/visual_test.py --update     # the change is meant: make the new pictures the references
```

Commit updated references with the change that made them.

## Why they come out the same everywhere

- **Mesa's software renderer** (`LIBGL_ALWAYS_SOFTWARE=1`), not the GPU, so a machine draws like CI does.
- **1 pixel per dp** (`--scale 1`) whatever the display's scale.
- **A reproducible window** (`WindowOptions::reproducible`, on for every `--screenshot`): the clock moves 1/60 s a
  frame, so animations and the caret are at the same point, and mouse and keyboard input is ignored, so nothing is
  hovered by chance. The log demo uses a fixed time, printed in UTC.
- **One section a picture** (`--only`), with the window sized to it (`--fit`), so a change in one section doesn't
  move the others.

A pixel counts as different when a channel is more than 24 out of 255 apart, and a case fails when more than 0.2% of
its pixels do, or its size changed (`tm-image-diff compare`). That allows for small rounding differences between
Mesa versions and between x64 and arm64.

## The cases

Every section in dark Bench with Barlow, then: buttons, fields, lists and navigation in light mode; messages in
Copper; badges in Mono light; navigation with reduce transparency; type in Atkinson Hyperlegible; fields in a 420dp
window; and the two step delete and edit dialogs open over the page. The system font isn't tested, since it's
whatever the machine has. Add a case to `CASES` in the script, then run it with `--update`.

## Next to the Kotlin kit

```sh
python3 tools/visual_test.py --kotlin ../Tm-UI-Kit/tm-ui-kit/build/kit-gallery
```

draws the whole gallery the way the Kotlin kit's `KitGalleryRenderTest` does (1440 wide, each palette, mode and font
it drew) and puts each picture next to the Kotlin one, in `build/visual/kotlin`. Skia and FreeType draw text a little
differently, so these are for looking over, not pass or fail. Run it under `xvfb-run` to get the full 3900 pixel
height; a real screen limits the window to its own height.
