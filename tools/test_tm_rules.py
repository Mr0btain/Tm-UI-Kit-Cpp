"""Tests for tm_rules.py (KitRulesTest). Run: python3 -I tools/test_tm_rules.py"""

import os
import shutil
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import tm_rules  # noqa: E402


def lines(problems):
    return [line for line, _ in problems]


class RcssRules(unittest.TestCase):
    def test_catches_what_it_should(self):
        rcss = "\n".join([
            "#header-row, .tm-row:hover { color: var(--tm-text); }",      # 1 fine: ids in selectors aren't colors
            ".a { color: #ff0000; }",                                      # 2 hex
            ".b { background-color: rgba(0, 0, 0, 0.5); }",                # 3 rgba
            ".c { border: 1dp solid red; }",                               # 4 named color
            ".d { color: transparent; border-color: currentColor; }",      # 5 fine
            ".e { font-size: 13dp; }",                                     # 6 text size
            ".f { border-radius: 6dp; }",                                  # 7 shape
            ".g { border-radius: var(--tm-radius-control); }",             # 8 fine
            ".h { border-radius: 0; font-family: var(--tm-font-mono); }",  # 9 fine
            ".i { font-family: Arial; }",                                  # 10 font
            "/* .j { color: #fff; font-size: 2dp; } */",                   # 11 fine: a comment
            ".k {",                                                        # 12
            "    padding: var(--tm-space-sm);",                            # 13 fine
            "    decorator: image(icons/red-dot.png);",                    # 14 fine: a file name
            "    decorator: linear-gradient(#000, var(--tm-glass));",      # 15 hex
            "}",
            "@keyframes spin { from { color: var(--tm-text); } to { color: blue; } }",  # 17 named color
        ])
        self.assertEqual([2, 3, 4, 6, 7, 10, 15, 17], lines(tm_rules.check(rcss, ".rcss")))

    def test_reasons_say_what_to_use(self):
        (_, why), = tm_rules.check(".a { font-size: 13dp; }", ".rcss")
        self.assertIn("tm-caption", why)


class RmlRules(unittest.TestCase):
    def test_style_blocks_and_attributes(self):
        rml = "\n".join([
            "<rml><head>",
            "<style>",
            "  body { color: var(--tm-text); }",                          # 3 fine
            "  .x { color: #123456; }",                                   # 4 hex
            "</style></head>",
            '<body><div id="ok" style="padding: var(--tm-space-md);"/>',  # 6 fine
            "<p style='font-size: 30dp'>Big</p>",                          # 7 text size
            "<!-- <p style=\"color: red\"/> -->",                         # 8 fine: a comment
            '<div class="tm-surface"',
            '     style="margin: 4dp;',
            '            border-radius: 3dp;"/>',                          # 11 shape, on its own line
            "</body></rml>",
        ])
        self.assertEqual([4, 7, 11], lines(tm_rules.check(rml, ".rml")))


class CodeRules(unittest.TestCase):
    def test_catches_what_it_should(self):
        code = "\n".join([
            '#include "tmui/tmui.hpp"',                                     # 1
            "auto a = Rml::Colourb(255, 0, 0);",                            # 2 Colourb
            'element->SetProperty("color", "var(--tm-text)");',             # 3 fine
            'element->SetProperty("font-size", "18dp");',                   # 4 text size
            'element->SetProperty("background-color", "#202020");',         # 5 hex
            "// Rml::Colourb(1, 2, 3) in a comment is fine",                # 6 fine
            'const char* label = "Colourb( in a string is fine";',          # 7 fine
            'const char* tint = "#aabbcc";',                                # 8 a color string
            'element->SetProperty("padding", "8dp");',                      # 9 fine
            "/* element->SetProperty(\"font-size\", \"1dp\");",            # 10 fine: a comment
            "   still the comment */ int x = 1'000;",                       # 11 fine
            'element->SetProperty("border-radius", "var(--tm-radius-pill)"); element->SetProperty("font-family", "Comic");',  # 12 font
            "Rml::ColourbPremultiplied tint{1, 2, 3, 4};",                  # 13 Colourb
            'addTicket("#1042"); const char* shade = "rgb(1, 2, 3)";',      # 14 rgb(), but not the ticket number
        ])
        self.assertEqual([2, 4, 5, 8, 12, 13, 14], lines(tm_rules.check(code, ".cpp")))

    def test_raw_strings_are_strings(self):
        code = 'auto rml = R"(<p style="color: red">x</p>)"; // R"( in a comment\nauto b = Rml::Colourb{};'
        self.assertEqual([2], lines(tm_rules.check(code, ".cpp")))


class Files(unittest.TestCase):
    def setUp(self):
        self.root = tempfile.mkdtemp(prefix="tm-rules-")

    def tearDown(self):
        shutil.rmtree(self.root)

    def write(self, name, text):
        path = os.path.join(self.root, *name.split("/"))
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, "w", encoding="utf-8") as file:
            file.write(text)
        return path

    def test_files_are_named_relative_to_the_root(self):
        self.write("screens/main.rcss", ".ok { color: var(--tm-text); }\n.bad { color: #000; }\n")
        self.write("screens/notes.txt", "color: #000")
        self.assertEqual(
            ["screens/main.rcss:2 has a hard coded color, use the theme's var(--tm-...) colors"],
            tm_rules.check_files(self.root, [os.path.join(self.root, "screens")]),
        )

    def test_exit_codes(self):
        good = self.write("good.rml", "<rml><body/></rml>")
        bad = self.write("bad.cpp", "auto c = Rml::Colourb(1, 2, 3);\n")
        self.assertEqual(0, tm_rules.main(["--root", self.root, good]))
        self.assertEqual(1, tm_rules.main(["--root", self.root, good, bad]))
        self.assertEqual(2, tm_rules.main([os.path.join(self.root, "missing")]))


if __name__ == "__main__":
    unittest.main()
