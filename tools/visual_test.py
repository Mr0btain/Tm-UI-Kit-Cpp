#!/usr/bin/env python3
"""
Visual tests: draws gallery sections and compares them with the reference images in tests/visual/reference.

    tools/visual_test.py [--build DIR] [--out DIR] [--update] [--kotlin DIR] [CASE...]

Each case is one gallery section in one theme, drawn at 1 pixel per dp with Mesa's software renderer (llvmpipe), a
fixed clock and no input, so it comes out the same on any Linux machine, and the same as on CI. A case passes when
its picture matches the reference within a small tolerance (tm-image-diff); otherwise the new picture and one with the
differences in red are left in --out (build/visual), to look over. When a change is meant, --update makes the new
pictures the references; commit them with the change.

--kotlin DIR also draws the whole gallery the way the Kotlin kit's KitGalleryRenderTest does (1440 wide, each theme,
mode and font it drew) and puts each next to the Kotlin picture of the same name from DIR (its build/kit-gallery),
in --out/kotlin. Skia and FreeType draw text a little differently, so those are for looking over, not pass or fail.

Needs a display: on Linux without one it runs under xvfb-run. Only OpenGL can take screenshots, so not on Windows.
"""

import argparse
import os
import shutil
import struct
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
REFERENCES = os.path.join(ROOT, "tests", "visual", "reference")

WIDTH = 900

# name: gallery arguments. Dark Bench in Barlow unless they say otherwise
CASES = {
    "buttons": ["--only", "buttons"],
    "fields": ["--only", "fields"],
    "choosing": ["--only", "choosing"],
    "search": ["--only", "search"],
    "badges": ["--only", "badges"],
    "messages": ["--only", "messages"],
    "lists": ["--only", "lists"],
    "panels": ["--only", "panels"],
    "dialog": ["--only", "dialog"],
    "tables": ["--only", "tables"],
    "numbers": ["--only", "numbers"],
    "logs": ["--only", "logs"],
    "navigation": ["--only", "navigation"],
    "files": ["--only", "files"],
    "colors": ["--only", "colors"],
    "type": ["--only", "type"],
    # Light mode, the other palettes, reduce transparency and the other bundled font
    "buttons-light": ["--only", "buttons", "--light"],
    "fields-light": ["--only", "fields", "--light"],
    "lists-light": ["--only", "lists", "--light"],
    "navigation-light": ["--only", "navigation", "--light"],
    "messages-copper": ["--only", "messages", "--palette", "copper"],
    "badges-mono-light": ["--only", "badges", "--palette", "mono", "--light"],
    "navigation-solid": ["--only", "navigation", "--solid"],
    "type-atkinson": ["--only", "type", "--font", "atkinson"],
    # A narrow window, and dialogs open over the page
    "fields-narrow": ["--only", "fields", "--size", "420x600"],
    "dialog-delete": ["--only", "dialog", "--press", "gallery:delete"],
    "dialog-edit": ["--only", "dialog", "--press", "gallery:edit"],
}

# KitGalleryRenderTest's pictures: name: gallery arguments
KOTLIN = {
    "bench-dark-barlow": [],
    "bench-light-barlow": ["--light"],
    "copper-dark-barlow": ["--palette", "copper"],
    "copper-light-barlow": ["--palette", "copper", "--light"],
    "mono-dark-barlow": ["--palette", "mono"],
    "mono-light-barlow": ["--palette", "mono", "--light"],
    "bench-dark-atkinson": ["--font", "atkinson"],
    "bench-dark-system": ["--font", "system"],
    "bench-dark-barlow-solid": ["--solid"],
    "bench-dark-barlow-720": ["--size", "720x3900"],
}


def environment():
    env = dict(os.environ)
    # The same renderer everywhere, and times of day in UTC
    env["LIBGL_ALWAYS_SOFTWARE"] = "1"
    env["TZ"] = "UTC"
    return env


def display_wrapper():
    """xvfb-run when there's no display to open a window on"""
    if not sys.platform.startswith("linux") or os.environ.get("DISPLAY") or os.environ.get("WAYLAND_DISPLAY"):
        return []
    if not shutil.which("xvfb-run"):
        sys.exit("No display, and no xvfb-run to make one (apt install xvfb)")
    return ["xvfb-run", "-a", "-s", "-screen 0 2000x4200x24"]


def draw(gallery, args, path):
    """Draws the gallery with [args] to [path]; the gallery's output when it couldn't"""
    if os.path.exists(path):
        os.remove(path)
    command = display_wrapper() + [gallery, "--scale", "1", "--screenshot", path] + args
    result = subprocess.run(command, env=environment(), capture_output=True, text=True, timeout=300)
    if result.returncode != 0 or not os.path.exists(path):
        return (result.stdout + result.stderr).strip()[-2000:] or f"exit code {result.returncode}"
    return None


def png_size(path):
    with open(path, "rb") as file:
        return struct.unpack(">II", file.read(24)[16:24])


def compare(diff_tool, expected, actual, diff):
    result = subprocess.run([diff_tool, "compare", expected, actual, "--diff", diff], capture_output=True, text=True)
    return result.returncode, (result.stdout + result.stderr).strip()


def run_cases(args, gallery, diff_tool):
    names = args.cases or list(CASES)
    unknown = [name for name in names if name not in CASES]
    if unknown:
        sys.exit("No such case: " + ", ".join(unknown) + "\nCases: " + ", ".join(CASES))
    actual_dir = os.path.join(args.out, "actual")
    diff_dir = os.path.join(args.out, "diff")
    os.makedirs(actual_dir, exist_ok=True)
    os.makedirs(diff_dir, exist_ok=True)
    if args.update:
        os.makedirs(REFERENCES, exist_ok=True)

    failed = []
    for name in names:
        gallery_args = list(CASES[name])
        if "--size" not in gallery_args:
            gallery_args += ["--size", f"{WIDTH}x600"]
        gallery_args.append("--fit")
        actual = os.path.join(actual_dir, name + ".png")
        reference = os.path.join(REFERENCES, name + ".png")
        diff = os.path.join(diff_dir, name + ".png")
        if os.path.exists(diff):
            os.remove(diff)

        error = draw(gallery, gallery_args, actual)
        if error:
            print(f"{name}: couldn't draw it\n{error}")
            failed.append(name)
            continue
        if args.update:
            shutil.copyfile(actual, reference)
            print(f"{name}: reference updated")
            continue
        if not os.path.exists(reference):
            print(f"{name}: no reference yet (run with --update to make it from {actual})")
            failed.append(name)
            continue
        code, message = compare(diff_tool, reference, actual, diff)
        print(f"{name}: {message}")
        if code != 0:
            failed.append(name)

    if failed:
        print(f"\n{len(failed)} of {len(names)} differ: {', '.join(failed)}")
        print(f"The new pictures are in {actual_dir}, the differences in red in {diff_dir}.")
        print("If the change is meant, run with --update and commit the new references.")
        return 1
    print(f"\nAll {len(names)} {'updated' if args.update else 'match'}")
    return 0


def run_kotlin(args, gallery, diff_tool):
    out = os.path.join(args.out, "kotlin")
    os.makedirs(out, exist_ok=True)
    made = 0
    for name, extra in KOTLIN.items():
        kotlin = os.path.join(args.kotlin, name + ".png")
        if not os.path.exists(kotlin):
            print(f"{name}: no {kotlin}, skipped")
            continue
        ours = os.path.join(out, name + "-cpp.png")
        gallery_args = list(extra)
        if "--size" not in gallery_args:
            gallery_args += ["--size", "1440x3900"]
        error = draw(gallery, gallery_args, ours)
        if error:
            print(f"{name}: couldn't draw it\n{error}")
            continue
        wanted = int(gallery_args[gallery_args.index("--size") + 1].split("x")[1])
        height = png_size(ours)[1]
        if height < wanted:
            print(f"{name}: the screen kept the window to {height} of {wanted} pixels high; run under xvfb-run for all of it")
        both = os.path.join(out, name + ".png")
        subprocess.run([diff_tool, "side-by-side", kotlin, ours, both], check=True)
        print(f"{name}: Kotlin on the left, C++ on the right, in {both}")
        made += 1
    return 0 if made else 1


def main():
    parser = argparse.ArgumentParser(description="Draws gallery sections and compares them with their references")
    parser.add_argument("--build", default=os.path.join(ROOT, "build", "release"), help="the build folder")
    parser.add_argument("--out", default=os.path.join(ROOT, "build", "visual"), help="where new pictures go")
    parser.add_argument("--update", action="store_true", help="make the new pictures the references")
    parser.add_argument("--kotlin", help="the Kotlin kit's build/kit-gallery, for side by side pictures")
    parser.add_argument("--list", action="store_true", help="list the cases")
    parser.add_argument("cases", nargs="*", help="only these cases")
    args = parser.parse_args()

    if args.list:
        print("\n".join(CASES))
        return 0
    gallery = os.path.join(args.build, "gallery", "tm-gallery")
    diff_tool = os.path.join(args.build, "tests", "tm-image-diff")
    for path in (gallery, diff_tool):
        if not os.path.exists(path):
            sys.exit(f"Not built: {path}")
    if args.kotlin:
        return run_kotlin(args, gallery, diff_tool)
    return run_cases(args, gallery, diff_tool)


if __name__ == "__main__":
    sys.exit(main())
