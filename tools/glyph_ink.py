#!/usr/bin/env python3
"""Measure how much ink each printable character puts in each quarter of its
cell, and print the rows of glyphs.inc.

    python3 tools/glyph_ink.py [font.ttf] > src/glyphs.inc  (or: make glyphs)

Needs Pillow. Measure again when the terminal's font changes: the picture is
drawn with whichever character lies most like the light inside each cell.
"""
import sys

from PIL import Image, ImageDraw, ImageFont

FONT = "/usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf"
SIZE = 80  # pixels: large enough for the quarters to be measured finely
MOST = 1.5  # a quarter holds at most this many times the average of the densest character


def quarters(font, width, height, character):
    """Share of each quarter of the cell that `character` inks."""
    image = Image.new("L", (width, height), 0)
    ImageDraw.Draw(image).text((0, 0), character, fill=255, font=font)
    pixels = image.load()
    shares = []
    for qy in range(2):
        for qx in range(2):
            x0, x1 = qx * width // 2, (qx + 1) * width // 2
            y0, y1 = qy * height // 2, (qy + 1) * height // 2
            ink = sum(pixels[x, y] for x in range(x0, x1) for y in range(y0, y1))
            shares.append(ink / 255 / ((x1 - x0) * (y1 - y0)))
    return shares


def c_literal(character):
    return {"'": "'\\''", "\\": "'\\\\'"}.get(character, "'%s'" % character)


def main():
    path = sys.argv[1] if len(sys.argv) > 1 else FONT
    font = ImageFont.truetype(path, SIZE)
    ascent, descent = font.getmetrics()
    width, height = int(round(font.getlength("M"))), ascent + descent
    measured = [(chr(code), quarters(font, width, height, chr(code))) for code in range(32, 127)]
    densest = max(sum(shares) / 4 for _, shares in measured)
    print("// Made by tools/glyph_ink.py from %s: do not edit by hand." % font.getname()[0])
    for character, shares in measured:
        ink = ", ".join("%.2f" % min(MOST, share / densest) for share in shares)
        print("    {%s, {%s}}," % (c_literal(character), ink))


if __name__ == "__main__":
    main()
