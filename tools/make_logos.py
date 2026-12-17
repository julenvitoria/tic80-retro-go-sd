#!/usr/bin/env python3
"""Draw the core's two launcher logos: port/assets/header.png and pad.png.

    python3 tools/make_logos.py

The launcher shows them in one colour: pack_core.py takes every DARK pixel
as the drawing (r + g + b < 384), so both are black on white -- the other
way round, the whole background would light up.

- header (138x17), the system's name in its tab: "TIC-80" in the lettering
  of TIC-80's own logo, 5 rows high, each of its pixels 3x3 here, at the
  left as the other systems' names are;
- pad (32x22), the picture beside it: TIC-80's mascot, the little computer
  with a face, its 16x16 pixel art scaled by 1.5 -- lit where the original
  is blue, dark blue or black, so its screen, eyes and smile read in one
  colour.

Both grids were taken from images of TIC-80's logo and mascot (the project
is MIT-licensed). Needs Pillow.
"""
import os
from PIL import Image

# TIC-80's logo lettering: 5 rows, the glyphs one unit apart (' ' is the gap)
LETTERS = [
    "### ### .### ... .##. .##.",
    ".#. .#. #... ... #..# #..#",
    ".#. .#. #... ### .##. #..#",
    ".#. .#. #... ... #..# #..#",
    ".#. ### .### ... .##. .##.",
]

# the mascot, 16x16: B blue, N dark blue, K black (lit); o light, . clear (not)
MASCOT = [
    ".oooooooooooo...",
    "ooNNNNNNNNNNoo..",
    "oBBBBBBBBBBBKo..",
    "oBNNNNNNNNNBKo..",
    "oBoooooooooBKooo",
    "oBooKoooKooBKoKo",
    "oBooKoooKooBKoKo",
    "oBooKoooKooBKoKo",
    "oBoooooooooBKKoo",
    "oBBBBBBBBBBBKoo.",
    "oBBBoBBBoBBBKo..",
    "oBBBBoooBBBBKo..",
    "oBBBBBBBBBBBKo..",
    "oNNNNNNNNNNNoo..",
    "ooKKKoooKKKoo...",
    ".ooooo.ooooo....",
]


def scaled(grid, s):
    """nearest-neighbour by s (1.5: every other pixel twice)"""
    h, w = len(grid), len(grid[0])
    return [[grid[min(h - 1, int(y / s))][min(w - 1, int(x / s))] for x in range(int(w * s + 0.5))]
            for y in range(int(h * s + 0.5))]


def draw(grid, size, left=None):
    im = Image.new("RGB", size, "white")
    h, w = len(grid), len(grid[0])
    ox = left if left is not None else (size[0] - w) // 2
    oy = (size[1] - h) // 2
    for y in range(h):
        for x in range(w):
            if grid[y][x]:
                im.putpixel((ox + x, oy + y), (0, 0, 0))
    return im


def main():
    d = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "port", "assets")
    os.makedirs(d, exist_ok=True)
    letters = [[c == "#" for c in row.replace(" ", ".")] for row in LETTERS]
    draw(scaled(letters, 3), (138, 17), left=1).save(os.path.join(d, "header.png"))
    lit = [[c in "BNK" for c in row] for row in MASCOT]
    rows = [y for y in range(16) if any(lit[y])]
    cols = [x for x in range(16) if any(lit[y][x] for y in range(16))]
    mascot = [[lit[y][x] for x in range(cols[0], cols[-1] + 1)] for y in range(rows[0], rows[-1] + 1)]
    draw(scaled(mascot, 1.5), (32, 22)).save(os.path.join(d, "pad.png"))
    print("written", d)


if __name__ == "__main__":
    main()
