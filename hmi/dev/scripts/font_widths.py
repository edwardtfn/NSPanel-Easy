#!/usr/bin/env python3
"""Writes the advance widths of the TFTs' font-00 for the firmware.

The firmware wraps text for fields drawn in font-00 (Sarasa 16, 16 px), such
as the button labels, by the width each line takes on the screen. Nextion's
own word wrap breaks words in the middle, and counting characters does not
match a proportional font ("Workstation" fits a line where "WWWWWWWWWW" does
not), so the firmware needs the real advance of each character.

The advances of the ranges in RANGES are written as tables of 4 bits per
character, to keep the firmware small: ADVANCE_BASE plus the value, from 1 to
15, or 0 when the font lacks the character. Any other character counts as
WIDE_ADVANCE when it is a wide one (CJK, Hangul, Kana, full-width forms; the
firmware decides which) and as OTHER_ADVANCE otherwise, both taken from the
font. Right-to-left scripts and scripts whose marks stack (Hebrew, Arabic,
Thai) have no table: Nextion draws them a character after the other anyway.

The font is found in hmi/dev/fonts by the checksum the landscape source lists
for fonts/font-00.zi, so the tables always match the font the TFTs carry. Run
it again whenever that font changes. It needs nxwright, to read the font:

    source hmi/dev/scripts/nxwright_env.sh && nxwright_install
    "${NX_PYTHON}" hmi/dev/scripts/font_widths.py

Usage:
    font_widths.py [--check]

With --check, nothing is written: the exit status is 1 when the committed
header differs from what would be written.
"""
import argparse
import hashlib
import os
import statistics
import sys

from nxwright.project.zi_font import decode_font, text_codes

SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))
REPO_DIR = os.path.normpath(os.path.join(SCRIPT_DIR, "..", "..", ".."))
FONTS_DIR = os.path.join(REPO_DIR, "hmi", "dev", "fonts")
MANIFEST = os.path.join(REPO_DIR, "hmi", "src", "nspanel_landscape", "fonts.sha256")
FONT_PATH = "fonts/font-00.zi"
HEADER = os.path.join(REPO_DIR, "components", "nspanel_easy", "font_widths.h")

# Inclusive ranges of code points written as tables: (first, last, description)
# Left-to-right scripts of the display languages (esphome/nspanel_esphome_localization.yaml) the font holds:
# (first, last, description, define). A table with a define is built only when the component defines it, for the
# display languages that use the script (LANGUAGE_FONT_WIDTHS in
# components/nspanel_easy/__init__.py).
RANGES = (
    (0x0020, 0x00FF, "Basic Latin and Latin-1 Supplement", None),
    (0x0100, 0x024F, "Latin Extended-A and Latin Extended-B", "USE_NSPANEL_EASY_FONT_WIDTHS_LATIN_EXTENDED"),
    (0x0384, 0x03CE, "Greek", "USE_NSPANEL_EASY_FONT_WIDTHS_GREEK"),
    (0x0400, 0x045F, "Cyrillic", "USE_NSPANEL_EASY_FONT_WIDTHS_CYRILLIC"),
    (0x1EA0, 0x1EF9, "Latin Extended Additional (Vietnamese)", "USE_NSPANEL_EASY_FONT_WIDTHS_VIETNAMESE"),
)

# A table value v (1 to 15) is an advance of ADVANCE_BASE + v pixels; advances outside are clamped
ADVANCE_BASE = 3

# Sample of a wide character, whose advance is WIDE_ADVANCE
WIDE_SAMPLE = "\u4e2d"  # CJK ideograph "middle"

# Code points sampled for OTHER_ADVANCE: scripts with no table of their own, below the wide ranges
OTHER_SAMPLE_RANGES = ((0x0250, 0x02FF), (0x0460, 0x06FF), (0x0E00, 0x0E7F), (0x1E00, 0x1E9F), (0x1F00, 0x1FFF))

BYTES_PER_ROW = 16


def font_file() -> str:
    """Returns the file in hmi/dev/fonts with the checksum the manifest lists for font-00."""
    with open(MANIFEST, encoding="utf-8") as manifest:
        hashes = {path.strip(): digest for digest, path in (line.split(maxsplit=1) for line in manifest if line.strip())}
    wanted = hashes[FONT_PATH] if FONT_PATH in hashes else None
    if wanted is None:
        sys.exit("ERROR: %s lists no %s." % (MANIFEST, FONT_PATH))
    for name in sorted(os.listdir(FONTS_DIR)):
        path = os.path.join(FONTS_DIR, name)
        if not name.endswith(".zi"):
            continue
        with open(path, "rb") as candidate:
            if hashlib.sha256(candidate.read()).hexdigest() == wanted:
                return path
    sys.exit("ERROR: no font in %s matches %s (%s)." % (FONTS_DIR, FONT_PATH, wanted))


def advance_of(font, code_point: int) -> int:
    """Returns the advance of a character in pixels, or 0 when the font lacks it."""
    codes = text_codes(chr(code_point).encode("utf-8"), font.encoding)
    if len(codes) != 1 or codes[0] not in font.characters:
        return 0
    return font.characters[codes[0]].advance


def header_text(font_name: str, font) -> str:
    """Returns the content of font_widths.h."""
    wide = advance_of(font, ord(WIDE_SAMPLE))
    if wide == 0:
        sys.exit("ERROR: the font lacks the wide sample character.")
    others = [advance_of(font, code_point)
              for first, last in OTHER_SAMPLE_RANGES for code_point in range(first, last + 1)]
    others = [advance for advance in others if advance > 0]
    other = round(statistics.median(others)) if others else font.height // 2

    lines = [
        "// font_widths.h",
        "//",
        "// Advance widths of font-00 of the TFTs (%s), for the firmware's text wrapping." % font_name,
        "// Generated by hmi/dev/scripts/font_widths.py; do not edit.",
        "",
        "#pragma once",
        "",
        "#include <cstdint>",
        "",
        "#include \"esphome/core/defines.h\"",
        "",
        "namespace esphome::nspanel_easy::font_widths {",
        "",
        "/// Height of the font, in pixels",
        "inline constexpr uint8_t FONT_HEIGHT = %d;" % font.height,
        "/// Advance of a wide character (CJK, Hangul, Kana, full-width forms), in pixels",
        "inline constexpr uint8_t WIDE_ADVANCE = %d;" % wide,
        "/// Advance of any other character outside the tables, in pixels",
        "inline constexpr uint8_t OTHER_ADVANCE = %d;" % other,
        "",
        "/// Advance of a character in a table: ADVANCE_BASE plus its 4-bit value (0 when the font lacks it), in pixels",
        "inline constexpr uint8_t ADVANCE_BASE = %d;" % ADVANCE_BASE,
        "",
        "/// Advances of a range of code points, 4 bits each, the first code point in the low bits of a byte",
        "struct AdvanceRange {",
        "  uint16_t first;           ///< First code point",
        "  uint16_t count;           ///< Number of code points",
        "  const uint8_t *advances;  ///< Two advances per byte",
        "};",
        "",
        "// Rows of 32 code points, as generated",
        "// clang-format off",
    ]
    names = []
    for first, last, description, define in RANGES:
        name = "ADVANCES_%04X" % first
        names.append((name, first, last, define))
        values = []
        for code_point in range(first, last + 1):
            advance = advance_of(font, code_point)
            values.append(0 if advance == 0 else min(max(advance - ADVANCE_BASE, 1), 15))
        if len(values) % 2:
            values.append(0)
        packed = [values[idx] | (values[idx + 1] << 4) for idx in range(0, len(values), 2)]
        lines += [""] + (["#ifdef %s" % define] if define else []) + [
            "/// U+%04X to U+%04X: %s" % (first, last, description),
            "inline constexpr uint8_t %s[] = {" % name]
        for start in range(0, len(packed), BYTES_PER_ROW):
            row = packed[start:start + BYTES_PER_ROW]
            lines.append("    " + " ".join("0x%02X," % byte for byte in row))
        lines.append("};")
        if define:
            lines.append("#endif  // %s" % define)
    lines += ["", "inline constexpr AdvanceRange ADVANCE_RANGES[] = {"]
    for name, first, last, define in names:
        if define:
            lines.append("#ifdef %s" % define)
        lines.append("    {0x%04X, %d, %s}," % (first, last - first + 1, name))
        if define:
            lines.append("#endif  // %s" % define)
    lines += ["};", "// clang-format on", "", "}  // namespace esphome::nspanel_easy::font_widths", ""]
    return "\n".join(lines)


def main() -> int:
    parser = argparse.ArgumentParser(description="Writes the advance widths of font-00 for the firmware.")
    parser.add_argument("--check", action="store_true", help="compare with the committed header, writing nothing")
    arguments = parser.parse_args()

    path = font_file()
    with open(path, "rb") as font_data:
        font = decode_font(font_data.read())
    text = header_text(os.path.splitext(os.path.basename(path))[0], font)

    if arguments.check:
        try:
            with open(HEADER, encoding="utf-8") as committed:
                same = committed.read() == text
        except FileNotFoundError:
            same = False
        if not same:
            print("%s is out of date; run font_widths.py." % os.path.relpath(HEADER, REPO_DIR))
            return 1
        print("%s matches the font." % os.path.relpath(HEADER, REPO_DIR))
        return 0

    with open(HEADER, "w", encoding="utf-8", newline="\n") as header:
        header.write(text)
    print("Wrote %s" % os.path.relpath(HEADER, REPO_DIR))
    return 0


if __name__ == "__main__":
    sys.exit(main())
