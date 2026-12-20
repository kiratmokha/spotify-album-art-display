"""Make src/clock_digits.h: the smooth numbers used by the clock face.

The numbers come from the Inter typeface (free, SIL Open Font License -
see tools/fonts/Inter-OFL.txt). Each character is saved as a small
grayscale picture: 0 = empty, 255 = fully covered. Smooth (anti-aliased)
edges are what make large numbers look polished on the panel.

Run it again after changing the sizes or weights below:
    python3 tools/make_clock_digits.py
Needs Python with Pillow (pip install pillow).
"""
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parent.parent
FONT_FILE = ROOT / "tools/fonts/Inter.ttf"
OUTPUT = ROOT / "src/clock_digits.h"

# name, pixel size, weight (100 = thin ... 900 = black), characters
FONTS = [
    ("HOUR_DIGITS",   66, 900, "0123456789"),
    ("MINUTE_DIGITS", 26, 800, "0123456789:"),
]


def load(size, weight):
    font = ImageFont.truetype(str(FONT_FILE), size)
    font.set_variation_by_axes([min(32, size), weight])   # optical size, weight
    return font


lines = [
    "// clock_digits.h - smooth numbers for the clock face.",
    "//",
    "// MADE BY tools/make_clock_digits.py - don't edit by hand, run that instead.",
    "// From the Inter typeface (SIL Open Font License, see tools/fonts/Inter-OFL.txt).",
    "",
    "#pragma once",
    "#include <Arduino.h>",
    "",
    "// One character: a grayscale picture plus where to put it.",
    "struct SmoothGlyph {",
    "  char character;",
    "  int8_t  left;      // from the pen position to the picture's left edge",
    "  int8_t  top;       // from the baseline up to the picture's top (negative = above)",
    "  uint8_t width, height;",
    "  uint8_t advance;   // how far the pen moves on to the next character",
    "  const uint8_t* coverage;   // width x height values, row by row: 0 = empty, 255 = full",
    "};",
    "",
]

for name, size, weight, characters in FONTS:
    font = load(size, weight)
    entries = []
    for ch in characters:
        left, top, right, bottom = font.getbbox(ch, anchor="ls")
        width, height = right - left, bottom - top
        picture = Image.new("L", (width, height), 0)
        ImageDraw.Draw(picture).text((-left, -top), ch, font=font, fill=255, anchor="ls")
        values = list(picture.getdata())
        array = f"{name}_{ord(ch)}"
        lines.append(f"// '{ch}' ({width}x{height})")
        lines.append(f"const uint8_t {array}[] = {{")
        for y in range(height):
            row = values[y * width:(y + 1) * width]
            lines.append("  " + ",".join(f"{v:3d}" for v in row) + ",")
        lines.append("};")
        entries.append(f"  {{'{ch}', {left}, {top}, {width}, {height}, {round(font.getlength(ch))}, {array}}},")
    lines.append("")
    lines.append(f"// Inter {weight} weight, {size} pixels")
    lines.append(f"const SmoothGlyph {name}[] = {{")
    lines.extend(entries)
    lines.append("};")
    lines.append(f"const int {name}_COUNT = {len(characters)};")
    lines.append("")

OUTPUT.write_text("\n".join(lines))
print(f"Wrote {OUTPUT}")
