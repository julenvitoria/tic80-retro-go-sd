#!/usr/bin/env python3
"""The console's engine against upstream's, frame by frame, on the PC.

    python3 tests/regress.py [--frames N] [--carts DIR] [--heap-cap BYTES]

Every cart in tests/carts (TIC-80's Lua demos, and its Fennel and MoonScript
demos, which tic_prep.py turns into Lua) is turned into a .tic by
tools/tic_prep.py twice -- compiled to the console's bytecode (as a card
gets it) and as text -- and run for N frames (default 600) by the console's
build, 32-bit as the console is (build/m32/ticrun: the bytecode, a trimmed
cart, the depth buffer lazy and in floats, the picture a row at a time),
and by upstream's engine as it is, from the text (build/full/ticrun, make
FULL=1). Each prints a hash of every frame; any frame that differs is a
failure. Without lupa the console's build runs the text too.

--heap-cap also runs the console's build with its heap capped, as on the
console, and reports which carts run out of memory there -- a report, not a
failure: a cart may simply be too big.

`make test` runs it after building the three. Scratch goes under build/run/
and is removed afterwards.
"""
import argparse
import atexit
import os
import shutil
import subprocess
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))


def run(binary, cart, frames, cap=None):
    cmd = [binary, cart, "--frames", str(frames)]
    if cap:
        cmd += ["--heap-cap", str(cap)]
    p = subprocess.run(cmd, capture_output=True, text=True, timeout=600)
    return p.stdout, p.stderr


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--frames", type=int, default=600)
    ap.add_argument("--carts", default=os.path.join(ROOT, "tests", "carts"))
    ap.add_argument("--heap-cap", type=int, help="also run the 32-bit build with this heap")
    a = ap.parse_args()

    scratch = os.path.join(ROOT, "build", "run", "regress")
    shutil.rmtree(scratch, ignore_errors=True)
    os.makedirs(scratch)
    atexit.register(shutil.rmtree, scratch, True)

    carts = sorted(os.path.join(a.carts, f) for f in os.listdir(a.carts)
                   if f.endswith((".lua", ".fnl", ".moon", ".tic", ".png")))
    text_dir = os.path.join(scratch, "text")
    prep = os.path.join(ROOT, "tools", "tic_prep.py")
    subprocess.run([sys.executable, prep, *carts, "--out-dir", scratch], check=True, capture_output=True)
    subprocess.run([sys.executable, prep, *carts, "--out-dir", text_dir, "--text"], check=True, capture_output=True)
    console = m32 = os.path.join(ROOT, "build", "m32", "ticrun")
    full = os.path.join(ROOT, "build", "full", "ticrun")
    bad = 0
    for c in carts:
        name = os.path.splitext(os.path.basename(c))[0]
        tic = os.path.join(scratch, name + ".tic")
        mine, err = run(console, tic, a.frames)
        theirs, _ = run(full, os.path.join(text_dir, name + ".tic"), a.frames)
        ok = mine == theirs and mine.count("\n") == a.frames
        line = f"{name:12s} {'same' if ok else 'DIFFERS'}"
        if not ok:
            bad += 1
            for x, y in zip(mine.splitlines(), theirs.splitlines()):
                if x != y:
                    line += f" (first at frame {x.split()[0]})"
                    break
        if a.heap_cap:
            capped, cerr = run(m32, tic, a.frames, a.heap_cap)
            line += "   capped: " + ("runs" if capped == mine else
                                     "out of memory" if "not enough memory" in cerr else "draws differently")
        print(line)
    print(f"{len(carts) - bad} of {len(carts)} carts draw every frame as upstream's engine")
    sys.exit(1 if bad else 0)


if __name__ == "__main__":
    main()
