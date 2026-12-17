#!/usr/bin/env python3
"""Draw the core's two launcher logos: port/assets/header.png and pad.png.

    python3 tools/make_logos.py [--font PATH.ttf]

The launcher shows them in one colour: pack_core.py takes every DARK pixel
as the drawing (r + g + b < 384), so both are black on white -- the other
way round, the whole background would light up. The header (138x17), the
system's name in its tab: "TIC-80" in a bold italic face (Liberation Sans
Bold Italic, or --font; without one, a pixel font drawn here). The pad
(32x22), the picture beside it: a little computer -- TIC-80 calls itself a
fantasy computer -- drawn here pixel by pixel. Neither is TIC-80's own logo
artwork. Needs Pillow.
"""
import argparse
import os
from PIL import Image, ImageDraw, ImageFont

FONTS = ["/usr/share/fonts/truetype/liberation/LiberationSans-BoldItalic.ttf",
         "/usr/share/fonts/truetype/dejavu/DejaVuSansMono-BoldOblique.ttf"]

# 5x7 glyphs for the fallback, '#' = on
GLYPHS = {
    "T": ["#####", "..#..", "..#..", "..#..", "..#..", "..#..", "..#.."],
    "I": ["#####", "..#..", "..#..", "..#..", "..#..", "..#..", "#####"],
    "C": [".####", "#....", "#....", "#....", "#....", "#....", ".####"],
    "-": [".....", ".....", ".....", "#####", ".....", ".....", "....."],
    "8": [".###.", "#...#", "#...#", ".###.", "#...#", "#...#", ".###."],
    "0": [".###.", "#...#", "#..##", "#.#.#", "##..#", "#...#", ".###."],
}

# the pad: a monitor with a prompt on its screen, on a stand, and a keyboard
PAD = [
    "......####################......",
    "......#..................#......",
    "......#.################.#......",
    "......#.#..............#.#......",
    "......#.#..............#.#......",
    "......#.#.##...........#.#......",
    "......#.#..##..........#.#......",
    "......#.#...##.........#.#......",
    "......#.#..##..........#.#......",
    "......#.#.##..#####....#.#......",
    "......#.#..............#.#......",
    "......#.################.#......",
    "......#..................#......",
    "......####################......",
    ".............######.............",
    "............########............",
    "................................",
    "...##########################...",
    "...#.#.#.#.#.#.#.#.#.#.#.#.##...",
    "..##.#.#.#.#.#.#.#.#.#.#.#.###..",
    "..#.#.#.#.................#.#...",
    "..############################..",
]


def header(font_path):
    w, h = 138, 17
    im = Image.new("L", (w, h), 255)
    d = ImageDraw.Draw(im)
    if font_path:
        for size in range(24, 8, -1):          # the largest that fits the height
            f = ImageFont.truetype(font_path, size)
            l, t, r, b = d.textbbox((0, 0), "TIC-80", font=f)
            if b - t <= h - 1 and r - l <= w - 2:
                break
        d.text(((w - (r - l)) // 2 - l, (h - (b - t)) // 2 - t), "TIC-80", font=f, fill=0)
        return im.point(lambda v: 0 if v < 128 else 255)
    scale, gap, text = 2, 1, "TIC-80"
    tw = (len(text) * (5 + gap) - gap) * scale
    x0, y0 = (w - tw) // 2, (h - 7 * scale) // 2
    for i, ch in enumerate(text):
        for y, row in enumerate(GLYPHS[ch]):
            for x, c in enumerate(row):
                if c == "#":
                    d.rectangle([x0 + (i * (5 + gap) + x) * scale, y0 + y * scale,
                                 x0 + (i * (5 + gap) + x) * scale + scale - 1, y0 + y * scale + scale - 1], fill=0)
    return im


def pad():
    im = Image.new("L", (32, 22), 255)
    for y, row in enumerate(PAD):
        for x, c in enumerate(row):
            if c == "#":
                im.putpixel((x, y), 0)
    return im


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--font", help="a TrueType font for the header")
    a = ap.parse_args()
    font = a.font or next((f for f in FONTS if os.path.exists(f)), None)
    d = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "port", "assets")
    os.makedirs(d, exist_ok=True)
    header(font).convert("RGB").save(os.path.join(d, "header.png"))
    pad().convert("RGB").save(os.path.join(d, "pad.png"))
    print("written", d, "(header font:", font or "the pixel font", ")")


if __name__ == "__main__":
    main()
