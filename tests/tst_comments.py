"""Comments in our sources have at most 8 words (CONTRIBUTING.md, section 4)."""
import io
import re
import sys
import tokenize
import unittest
from pathlib import Path

sys.dont_write_bytecode = True
ROOT = Path(__file__).resolve().parent.parent
FOLDERS = ("cmake", "firmware", "src", "tests", "tools")
GENERATED = {"OsdTextsDe.cpp", "OsdFilamentData.cpp", "OsdOpenPrintTagData.cpp", "OsdTigerTagData.cpp"}
SLASHES = {".cpp", ".h", ".ino", ".inc"}
HASHES = {".py", ".cmake", ".sh"}
MOST = 8
TEXT = re.compile(r'"(?:[^"\\]|\\.)*"')
# Hints for translators and tools, license lines
OTHER = re.compile(r"[:~!]|\s*(SPDX|Copyright|clang-format|NOLINT)")


def slash_comments(code):
    """Also /* */, line by line."""
    inside = False
    for number, line in enumerate(code.splitlines(), 1):
        if not inside:
            line = TEXT.sub('""', line)
        while line:
            if inside:
                comment, end, line = line.partition("*/")
                yield number, comment.lstrip(" *")
                inside = not end
            else:
                _, start, line = re.split(r"(//|/\*)", line, maxsplit=1) if re.search(r"//|/\*", line) else ("", "", "")
                if start == "//":
                    yield number, line
                    break
                inside = start == "/*"


def comments(code, suffix):
    """Line number and text of every comment."""
    if suffix in SLASHES:
        yield from slash_comments(code)
    elif suffix == ".py":
        for token in tokenize.generate_tokens(io.StringIO(code).readline):
            if token.type == tokenize.COMMENT:
                yield token.start[0], token.string[1:]
    else:
        for number, line in enumerate(code.splitlines(), 1):
            if found := re.search(r"(?:^|\s)#(.*)", TEXT.sub('""', line)):
                yield number, found[1]


def too_long(code, suffix):
    """Line number and text of every comment over the limit."""
    return [(number, comment.strip()) for number, comment in comments(code, suffix)
            if not OTHER.match(comment) and len(comment.split()) > MOST]


def sources():
    yield ROOT / "CMakeLists.txt"
    for folder in FOLDERS:
        for path in sorted((ROOT / folder).rglob("*")):
            ours = path.suffix in SLASHES | HASHES or path.name == "CMakeLists.txt"
            if ours and path.name not in GENERATED and ROOT / "firmware" / "images" not in path.parents:
                yield path


class Comments(unittest.TestCase):
    def test_sources(self):
        seen = {path: too_long(path.read_text(encoding="utf-8"), path.suffix) for path in sources()}
        self.assertGreater(len(seen), 100)
        long = [f"{path.relative_to(ROOT)}:{number}: {text}" for path, all_of in seen.items() for number, text in all_of]
        self.assertEqual(long, [], f"more than {MOST} words")

    def test_counting(self):
        eight, nine = "a b c d e f g h", "a b c d e f g h i"
        for code, suffix, lines in ((f"// {eight}", ".h", []), (f"// {nine}", ".h", [1]),
                                    (f"int a;\nint b; // {nine}", ".cpp", [2]), (f"//: {nine}", ".cpp", []),
                                    (f'x = "http://{nine}";', ".cpp", []), (f'x = "a//b"; // {nine}', ".cpp", [1]),
                                    (f"// SPDX-License-Identifier: {nine}", ".h", []), (f"# {nine}", ".h", []),
                                    (f"/* {eight} */", ".h", []), (f"int a; /* {nine} */ int b;", ".h", [1]),
                                    (f"/* {eight}\n * {nine}\n */\nint a;", ".h", [2]), (f"/* a */ // {nine}", ".h", [1]),
                                    (f"// a/*\nint {nine};", ".h", []), (f'x = "/*";\nint {nine};', ".cpp", []),
                                    (f"# {eight}", ".py", []), (f"    # {nine}\n", ".py", [1]), (f"#!{nine}", ".py", []),
                                    (f"x = 1  # {eight}", ".py", []), (f"x = 1  # {nine}", ".py", [1]),
                                    (f'x = "# {nine}"', ".py", []), (f"x = \"\"\"\n# {nine}\n\"\"\"", ".py", []),
                                    (f"set(A 1) # {eight}", ".cmake", []), (f"set(A 1) # {nine}", ".cmake", [1]),
                                    (f'set(A "# {nine}")', ".cmake", []), (f"  # {nine}", ".txt", [1]),
                                    (f"echo ${{a#b}} # {nine}", ".sh", [1]), (f"// {nine}", ".cmake", [])):
            with self.subTest(code, suffix=suffix):
                self.assertEqual([number for number, _ in too_long(code, suffix)], lines)


if __name__ == "__main__":
    unittest.main()
