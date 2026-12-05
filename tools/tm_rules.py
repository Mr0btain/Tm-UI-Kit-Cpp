#!/usr/bin/env python3
"""
Keeps an app's screens on the UI kit (the port of KitRules). Colors, sizes, shapes and fonts belong in the kit, or
in the app's own components built on it, so changing one there changes it everywhere. An app runs this over its
screen files in its tests (tmui_check_rules in CMake does that); when it fails, use or add a kit component instead
of styling the screen directly.

    tm_rules.py [--root DIR] PATH...

PATHs are files or folders (searched for .rcss, .rml, .cpp, .cc, .cxx, .h, .hpp). Prints each broken rule as
"path:line reason", with paths relative to --root (the current folder by default), and exits with 1 if there are any.

The rules, in RCSS, in <style> and style="..." in RML, and in SetProperty("name", "value") calls in C++:
  - no hex, rgb(), rgba(), hsl() or named colors: use the theme's var(--tm-...) colors
  - no font-size: use the text classes (tm-title, tm-body, tm-caption, ...)
  - no border-radius other than var(--tm-radius-...) or 0
  - no font-family other than var(--tm-font-text) or var(--tm-font-mono)
and in C++, no Rml::Colourb literals and no string that's a color (rgb(), or hex with a letter in it).
"""

import argparse
import os
import re
import sys

CODE_EXTENSIONS = {".cpp", ".cc", ".cxx", ".h", ".hpp"}
EXTENSIONS = {".rcss", ".rml"} | CODE_EXTENSIONS

# Values that don't pick a color
ALLOWED_COLOR_WORDS = {"transparent", "currentcolor", "inherit", "initial", "unset", "none"}

# CSS's named colors, the ones RmlUi knows and the common rest
NAMED_COLORS = {
    "black", "silver", "gray", "grey", "white", "maroon", "red", "purple", "fuchsia", "green", "lime", "olive",
    "yellow", "navy", "blue", "teal", "aqua", "orange", "pink", "brown", "cyan", "magenta", "gold", "indigo",
    "violet", "beige", "coral", "crimson", "khaki", "lavender", "salmon", "tomato", "turquoise", "darkgray",
    "darkgrey", "lightgray", "lightgrey", "darkred", "darkgreen", "darkblue", "lightblue", "lightgreen",
}

COLOR_PROPERTIES = re.compile(
    r"^(color|background|background-color|border(-(top|right|bottom|left))?(-color)?|outline(-color)?|"
    r"image-color|box-shadow|text-shadow|decorator|filter|backdrop-filter|mask-image|caret-color|"
    r"scrollbar-[a-z-]*-color|fill|stroke)$"
)

HEX_COLOR = re.compile(r"#[0-9a-fA-F]{3,8}\b")
FUNCTION_COLOR = re.compile(r"\b(rgba?|hsla?)\s*\(", re.IGNORECASE)
WORD = re.compile(r"(?<![\w-])([a-zA-Z]+)(?![\w-])")
KIT_RADIUS = re.compile(r"^var\(\s*--tm-radius-[a-z-]+\s*\)$")
KIT_FONT = re.compile(r"^var\(\s*--tm-font-(text|mono)\s*\)$")
ZERO = re.compile(r"^0(\.0+)?(dp|px|%)?$")

COLOR = "a hard coded color, use the theme's var(--tm-...) colors"


def declaration_problem(name, value):
    """Why a CSS declaration breaks the rules, or None"""
    name = name.strip().lower()
    value = value.strip()
    if name == "font-size":
        return "a hand set text size, use the kit's text classes (tm-title, tm-body, tm-caption, ...)"
    if name == "border-radius" and not (KIT_RADIUS.match(value) or ZERO.match(value)):
        return "a hand made shape, use var(--tm-radius-...)"
    if name == "font-family" and not KIT_FONT.match(value):
        return "a font outside the kit, use var(--tm-font-text) or var(--tm-font-mono)"
    if HEX_COLOR.search(value) or FUNCTION_COLOR.search(value):
        return COLOR
    if COLOR_PROPERTIES.match(name):
        # Not the words in variables' names or file paths
        without_vars = re.sub(r"\b(var|url|image)\([^)]*\)", " ", value)
        for word in WORD.findall(without_vars):
            if word.lower() in NAMED_COLORS and word.lower() not in ALLOWED_COLOR_WORDS:
                return COLOR
    return None


def blank(text, keep_newlines=True):
    """[text] as spaces, keeping line breaks so line numbers still match"""
    return "".join("\n" if c == "\n" and keep_newlines else " " for c in text)


def without_css_comments(text):
    return re.sub(r"/\*.*?\*/", lambda m: blank(m.group(0)), text, flags=re.S)


def check_declarations(text, offset_line=1):
    """Problems in a list of declarations (a block's inside, or a style attribute), as (line, reason)"""
    problems = []
    position = 0
    for part in re.split(r"(;)", text):
        if part != ";":
            if ":" in part:
                name, value = part.split(":", 1)
                if re.fullmatch(r"\s*-?[a-zA-Z][\w-]*\s*", name):
                    why = declaration_problem(name, value)
                    if why:
                        line = offset_line + text.count("\n", 0, position + len(name) - len(name.lstrip()))
                        problems.append((line, why))
        position += len(part)
    return problems


def check_css(text, first_line=1):
    """Problems in a stylesheet. Only what's inside { } is checked, so #ids in selectors are fine"""
    text = without_css_comments(text)
    problems = []
    depth = 0
    start = 0
    for index, c in enumerate(text):
        # Each block's declarations run from its '{' (or the end of a block nested in it, like @keyframes'
        # steps) to the next '}'
        if c == "{":
            start = index + 1
            depth += 1
        elif c == "}":
            if depth > 0:
                problems += check_declarations(text[start:index], first_line + text.count("\n", 0, start))
            depth = max(0, depth - 1)
            start = index + 1
    return sorted(set(problems))


def check_rml(text):
    problems = []
    text = re.sub(r"<!--.*?-->", lambda m: blank(m.group(0)), text, flags=re.S)
    for match in re.finditer(r"(<style[^>]*>)(.*?)</style>", text, flags=re.S | re.I):
        problems += check_css(match.group(2), 1 + text.count("\n", 0, match.start(2)))
    for match in re.finditer(r"""\sstyle\s*=\s*("([^"]*)"|'([^']*)')""", text, flags=re.I):
        value = match.group(2) if match.group(2) is not None else match.group(3)
        start = match.start(2) if match.group(2) is not None else match.start(3)
        problems += check_declarations(value, 1 + text.count("\n", 0, start))
    return sorted(set(problems))


def without_code_comments(text):
    """C++ with comments blanked; strings kept, since SetProperty's arguments are strings"""
    out = []
    i = 0
    n = len(text)
    while i < n:
        if text.startswith("//", i):
            end = text.find("\n", i)
            end = n if end < 0 else end
            out.append(blank(text[i:end]))
            i = end
        elif text.startswith("/*", i):
            end = text.find("*/", i + 2)
            end = n if end < 0 else end + 2
            out.append(blank(text[i:end]))
            i = end
        elif text.startswith('R"', i):
            # A raw string: R"delim( ... )delim"
            open_paren = text.find("(", i + 2)
            if open_paren < 0:
                out.append(text[i:])
                break
            delimiter = text[i + 2:open_paren]
            end = text.find(")" + delimiter + '"', open_paren)
            end = n if end < 0 else end + len(delimiter) + 2
            out.append(text[i:end])
            i = end
        elif text[i] == '"' or (text[i] == "'" and not (i > 0 and (text[i - 1].isalnum()))):
            # A string or character literal (a digit separator like 1'000 isn't one)
            quote = text[i]
            j = i + 1
            while j < n and text[j] != quote and text[j] != "\n":
                j += 2 if text[j] == "\\" else 1
            out.append(text[i:j + 1])
            i = j + 1
        else:
            out.append(text[i])
            i += 1
    return "".join(out)


SET_PROPERTY = re.compile(r"""\bSetProperty\s*\(\s*"([\w-]+)"\s*,\s*"((?:[^"\\]|\\.)*)"\s*\)""")
# A Colourb made from numbers: Rml::Colourb(255, 0, 0), Colourb{...}, Rml::ColourbPremultiplied tint{...}
COLOURB = re.compile(r"\bColourb(Premultiplied)?\s*(\w+\s*)?[({]")
STRING_LITERAL = re.compile(r'"(?:[^"\\\n]|\\.)*"')
# A string that's a color. Hex needs a letter in it, so numbers like "#1042" aren't taken for colors; colors given to
# SetProperty are checked whatever they look like
COLOR_STRING = re.compile(r'"\s*(#(?=[0-9]*[a-fA-F])[0-9a-fA-F]{3,8}|(rgba?|hsla?)\s*\([^"]*\))\s*"')


def check_code(text):
    text = without_code_comments(text)
    problems = []
    for index, line in enumerate(text.split("\n")):
        number = index + 1
        if line.lstrip().startswith("#include"):
            continue
        why = None
        if COLOURB.search(STRING_LITERAL.sub('""', line)):
            why = "a hard coded Rml::Colourb, use the theme's colors (var(--tm-...), or tmui::Theme)"
        elif COLOR_STRING.search(line):
            why = COLOR
        else:
            for match in SET_PROPERTY.finditer(line):
                why = declaration_problem(match.group(1), match.group(2))
                if why:
                    break
        if why:
            problems.append((number, why))
    return problems


def check(text, kind):
    """(line, reason) for each broken rule; [kind] is the file's extension, like ".rcss" """
    if kind == ".rcss":
        return check_css(text)
    if kind == ".rml":
        return check_rml(text)
    if kind in CODE_EXTENSIONS:
        return check_code(text)
    return []


def files_under(paths):
    for path in paths:
        if os.path.isdir(path):
            for folder, folders, names in os.walk(path):
                folders.sort()
                for name in sorted(names):
                    if os.path.splitext(name)[1].lower() in EXTENSIONS:
                        yield os.path.join(folder, name)
        else:
            yield path


def check_files(root, paths):
    """Every broken rule in [paths] (files or folders), as "path:line reason" with paths relative to [root]"""
    problems = []
    for path in files_under(paths):
        kind = os.path.splitext(path)[1].lower()
        with open(path, encoding="utf-8", errors="replace") as file:
            text = file.read()
        shown = os.path.relpath(path, root).replace(os.sep, "/")
        problems += [f"{shown}:{line} has {why}" for line, why in check(text, kind)]
    return problems


def main(argv=None):
    parser = argparse.ArgumentParser(description="Checks that screens only style things through the UI kit")
    parser.add_argument("--root", default=os.getcwd(), help="paths are shown relative to this folder")
    parser.add_argument("paths", nargs="+", help="files or folders to check")
    args = parser.parse_args(argv)
    missing = [path for path in args.paths if not os.path.exists(path)]
    if missing:
        print("Not found: " + ", ".join(missing), file=sys.stderr)
        return 2
    problems = check_files(args.root, args.paths)
    if problems:
        print("Styling outside the UI kit (use or add a kit component instead):")
        print("\n".join(problems))
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
