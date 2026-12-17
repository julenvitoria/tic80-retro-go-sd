#!/usr/bin/env python3
"""Try a set of carts on the PC as the console would run them, and report.

    python3 tools/try_carts.py CART_OR_DIR [...] [--frames 1200] [--heap-cap 600000]
                                [--out build/run/try] [--sheet]

Each cart (.tic, .png or text project; a directory is searched for them) is
prepared by tools/tic_prep.py as a card gets it (compiled to bytecode when
lupa is there) and run by the console's 32-bit PC build
(build/m32/ticrun, make M32=1 BUILD=build/m32) with the heap capped as on
the console, pressing A now and then (to get past title screens) and the
D-pad, for --frames frames. One line a cart:

    name  lang  verdict  peak KB  pictures  notes

verdict: "runs", "script error" (the first error line in the notes),
"out of memory", "not Lua" / other reasons tic_prep.py gives for the console
not running it; pictures: how many different frames it drew (1 = a still
screen). --sheet writes OUT/sheet.png, a contact sheet of every cart at a
third and at the end of the run (needs Pillow). The carts are not copied
anywhere but OUT, which is build scratch.

The heap cap is a little under the console's (632 KB) because the PC's
allocator is not the console's: a cart close to the cap may still fail
there.
"""
import argparse
import os
import re
import subprocess
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
EXT = (".tic", ".png", ".lua", ".moon", ".fnl", ".js", ".py", ".rb", ".wren", ".nut", ".janet", ".scm")


def carts_in(paths):
    for p in paths:
        if os.path.isdir(p):
            for f in sorted(os.listdir(p)):
                if f.lower().endswith(EXT):
                    yield os.path.join(p, f)
        else:
            yield p


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("carts", nargs="+")
    ap.add_argument("--frames", type=int, default=1200)
    ap.add_argument("--heap-cap", type=int, default=600000)
    ap.add_argument("--out", default=os.path.join(ROOT, "build", "run", "try"))
    ap.add_argument("--sheet", action="store_true")
    a = ap.parse_args()
    runner = os.path.join(ROOT, "build", "m32", "ticrun")
    if not os.path.exists(runner):
        sys.exit("no build/m32/ticrun: make M32=1 BUILD=build/m32")
    prep = os.path.join(ROOT, "tools", "tic_prep.py")
    os.makedirs(a.out, exist_ok=True)
    shots = (a.frames // 3, a.frames - 1)
    # A every 2 s (title screens, dialogues), the D-pad in between
    presses = []
    for f in range(60, a.frames, 120):
        presses += [f"{f}:a", f"{f + 6}:", f"{f + 30}:right", f"{f + 60}:left", f"{f + 90}:"]
    rows = []
    for cart in carts_in(a.carts):
        name = os.path.splitext(os.path.basename(cart))[0]
        info = subprocess.run([sys.executable, prep, cart, "--info"], capture_output=True, text=True)
        text = info.stdout + info.stderr
        m = re.search(r": (\w+), \d+ B of code", text)
        lang = m.group(1) if m else "?"
        warn = [l.strip()[2:] for l in text.splitlines() if l.strip().startswith("!")]
        # a language tic_prep.py turns into Lua (Fennel) is run as Lua
        unsupported = any(w.startswith("written in") for w in warn)
        if info.returncode or unsupported or lang == "?":
            rows.append((name, lang, "not Lua" if lang not in ("lua", "?") else "unreadable", 0, 0,
                         "; ".join(warn) or text.strip().splitlines()[-1]))
            continue
        cdir = os.path.join(a.out, name)
        os.makedirs(cdir, exist_ok=True)
        pr = subprocess.run([sys.executable, prep, cart, "--out-dir", cdir], capture_output=True, text=True)
        tic = os.path.join(cdir, name + ".tic")
        if pr.returncode or not os.path.exists(tic):
            rows.append((name, lang, "not prepared", 0, 0, (pr.stderr.strip().splitlines() or ["?"])[-1][:100]))
            continue
        p = subprocess.run([runner, tic, "--frames", str(a.frames), "--heap-cap", str(a.heap_cap),
                            "--press", ",".join(presses), "--shot", ",".join(map(str, shots)), "--out", cdir],
                           capture_output=True, text=True, timeout=900)
        hashes = {l.split()[1] for l in p.stdout.splitlines() if len(l.split()) == 2}
        errors = [l[7:] for l in p.stderr.splitlines() if l.startswith("error: ")]
        mm = re.search(r"heap peak (\d+)", p.stderr)
        peak = int(mm.group(1)) // 1024 if mm else 0
        if any("not enough memory" in e for e in errors):
            verdict, note = "out of memory", ""   # (the PC runner may crash after it: the console stops)
        elif p.returncode < 0 or p.returncode > 1:
            verdict, note = "crashed", f"exit {p.returncode}"
        elif errors:
            verdict, note = "script error", errors[0][:90]
        else:
            verdict, note = "runs", ""
        if warn:
            note = "; ".join(warn + ([note] if note else []))
        rows.append((name, lang, verdict, peak, len(hashes), note))
    w = max([len(r[0]) for r in rows] + [4])
    for r in rows:
        print(f"{r[0]:<{w}}  {r[1]:<7} {r[2]:<14} {r[3]:>5} KB {r[4]:>5}  {r[5]}")
    ok = sum(r[2] == "runs" for r in rows)
    print(f"{ok} of {len(rows)} run")
    if a.sheet:
        from PIL import Image, ImageDraw
        tiles = []
        for r in rows:
            d = os.path.join(a.out, r[0])
            pics = [os.path.join(d, f"frame_{s:05d}.ppm") for s in shots]
            if all(os.path.exists(x) for x in pics):
                tiles.append((r, [Image.open(x).convert("RGB") for x in pics]))
        cols = 2
        tw, th = 240 * 2 + 6, 136 + 14
        sheet = Image.new("RGB", (cols * tw, ((len(tiles) + cols - 1) // cols) * th), "white")
        dr = ImageDraw.Draw(sheet)
        for k, (r, ims) in enumerate(tiles):
            x, y = (k % cols) * tw, (k // cols) * th
            dr.text((x + 2, y), f"{r[0]} ({r[2]})", fill="black")
            for j, im in enumerate(ims):
                sheet.paste(im, (x + j * 242, y + 12))
        sheet.save(os.path.join(a.out, "sheet.png"))
        print("sheet:", os.path.join(a.out, "sheet.png"))


if __name__ == "__main__":
    main()
