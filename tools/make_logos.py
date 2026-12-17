#!/usr/bin/env python3
"""Draw the core's two launcher logos: port/assets/pad.png and header.png.

    python3 tools/make_logos.py

The launcher shows them in one colour (pack_core.py thresholds them to
1 bit): the pad logo (32x22) on the system's tab, the header (138x17) above
its list. Both are the name "TIC-80" in a pixel font drawn here -- not
TIC-80's own logo artwork. Needs Pillow.
"""
import os
from PIL import Image

# 5x7 glyphs, '#' = on
FONT = {
    "T": ["#####", "..#..", "..#..", "..#..", "..#..", "..#..", "..#.."],
    "I": ["#####", "..#..", "..#..", "..#..", "..#..", "..#..", "#####"],
    "C": [".####", "#....", "#....", "#....", "#....", "#....", ".####"],
    "-": [".....", ".....", ".....", "#####", ".....", ".....", "....."],
    "8": [".###.", "#...#", "#...#", ".###.", "#...#", "#...#", ".###."],
    "0": [".###.", "#...#", "#..##", "#.#.#", "##..#", "#...#", ".###."],
}


def text_image(text, scale, gap=1):
    w = len(text) * (5 + gap) - gap
    im = Image.new("1", (w * scale, 7 * scale), 0)
    for i, ch in enumerate(text):
        for y, row in enumerate(FONT[ch]):
            for x, c in enumerate(row):
                if c == "#":
                    for dy in range(scale):
                        for dx in range(scale):
                            im.putpixel(((i * (5 + gap) + x) * scale + dx, y * scale + dy), 1)
    return im


def place(canvas_size, im):
    out = Image.new("RGB", canvas_size, (0, 0, 0))
    x = (canvas_size[0] - im.size[0]) // 2
    y = (canvas_size[1] - im.size[1]) // 2
    out.paste(Image.new("RGB", im.size, (255, 255, 255)), (x, y), im)
    return out


def main():
    d = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "port", "assets")
    os.makedirs(d, exist_ok=True)
    # the pad: "TIC" over "80"
    pad = Image.new("1", (32, 22), 0)
    pad.paste(text_image("TIC", 1), ((32 - 17) // 2, 2))
    pad.paste(text_image("80", 1), ((32 - 11) // 2, 13))
    place((32, 22), pad).save(os.path.join(d, "pad.png"))
    place((138, 17), text_image("TIC-80", 2)).save(os.path.join(d, "header.png"))
    print("written", d)


if __name__ == "__main__":
    main()
