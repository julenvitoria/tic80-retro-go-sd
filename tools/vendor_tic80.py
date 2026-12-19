#!/usr/bin/env python3
"""Copy the part of TIC-80 the console core builds into third_party/.

    python3 tools/vendor_tic80.py --src PATH_TO_TIC80_CHECKOUT --lulpeg PATH_TO_LULPEG_CHECKOUT

PATH_TO_TIC80_CHECKOUT is a clone of github.com/nesbox/TIC-80 with the
vendor/lua, vendor/blip-buf and vendor/moonscript submodules checked out
(git submodule update --init --depth 1 vendor/lua vendor/blip-buf
vendor/moonscript); PATH_TO_LULPEG_CHECKOUT one of github.com/pygy/LuLPeg.

What is copied, and what is not:

- third_party/tic80: the engine without the studio -- tic.c, cart.c, the
  script registry, tools, the core (drawing, sound, input), the Lua binding
  and the public headers. Not the other languages (only Lua is built), not
  the PNG/GIF/zlib readers (tools/tic_prep.py turns every cart into a plain
  .tic first; src/stubs.c answers the calls that remain), not the FFT/VQT
  audio-capture code (the console has no microphone; built with
  TIC80_FFT_UNSUPPORTED, the fft()/vqt() calls read zeros).
- third_party/lua: Lua 5.3 as TIC-80 pins it, without the stand-alone
  interpreter, compiler and test files.
- third_party/blip-buf: the band-limited sound buffer the sound chip uses.
- third_party/fennel/fennel.lua: Fennel's compiler, which tools/tic_prep.py
  runs on the PC (with lupa) to turn a Fennel cart into Lua; not built
  into the core.
- third_party/moonscript/moonscript.lua: MoonScript's compiler, all its
  modules in one file as TIC-80 builds it in (taken out of
  vendor/moonscript/moonscript.h); and third_party/lulpeg/lulpeg.lua,
  LuLPeg, LPeg in pure Lua, which it needs on the PC, where lupa cannot
  load LPeg's C. tools/tic_prep.py runs both to turn a MoonScript cart into
  Lua; neither is built into the core.
TIC-80's Lua demos and its Fennel and MoonScript ones go to tests/carts.
- tests/carts: TIC-80's own Lua demos (MIT, as the engine), the carts
  `make test` runs; tools/tic_prep.py reads them as they are (text projects).

Two files the upstream CMake build generates are written here instead:
runtime_versions.h (only Lua's) and the demo carts lua.c embeds
(build/assets/*.tic.dat) -- one zero byte each, so the core carries no demo
carts in its RAM.

third_party/UPSTREAM records the commits copied. Then patches/*.patch are
applied, in name order: what the console needs changed in the engine, each
change behind a define that is off by default, so that a build without the
defines (make FULL=1) is upstream's engine -- the reference the console's
build is checked against frame by frame. patches/tic80-console.patch:

- TIC_CART_BANKS / TIC_CART_CODE_SIZE / TIC_CART_BINARY_SIZE: how much of
  a cart is kept in memory (upstream: 8 banks, 512 KB of code, 256 KB of
  WASM -- 1.4 MB); chunks of banks not kept are skipped as the cart loads,
  sync() with such a bank does nothing.
- TIC_CORE_NO_PAUSE_RAM: no second copy of the RAM (96 KB) nor of the
  engine's state (20 KB) for the studio's pause.
- LUA_CODE_IN_PLACE (third_party/lua): a binary chunk of format 1
  (tools/tic_prep.py: each function's code at a multiple of 4, no array
  across two chunk pieces) loaded while luaU_codeinplace is set (the
  cart's bytecode, which the flash keeps for as long as the core runs)
  has its code arrays used where they are instead of copied into the
  heap; luaF_freeproto leaves them. Format 0 chunks load as before.
- LUA_JUMPTABLE (third_party/lua/lvm.c): the VM jumps to the next
  instruction's code from the end of each one through a table of label
  addresses (GCC's labels as values, as Lua 5.4's ljumptab.h) instead of
  the switch at the loop's head.
- TIC_INPUT_USAGE (api/luaapi.c): tic_input_used, what a cart has asked
  for -- 1 buttons (btn, btnp), 2 the mouse, 4 keys -- from which the port
  turns its mouse pointer on and off (a mouse cart that never names the
  mouse in its metadata).
- LUA_WDOG (third_party/lua/lvm.c, lgc.c): lua_wdog_hook called every 4096
  jumps back, loop turns and calls, and at each step of a full
  collection: the port refreshes the console's watchdog there, so a frame
  that runs long (a level built in the first) is slow, not a reset.
- LUA_VALUE_ALIGN4 (third_party/lua/lobject.h): Lua's Value packed at 4
  bytes. The ARM aligns a double and a 64-bit integer to 8 in a structure,
  so a TValue took 16 bytes there (12 on a 32-bit PC); a Cortex-M7 loads
  both at any multiple of 4, so it takes 12: a quarter off every table's
  array part and the stack, an eighth off every node. LD39 kept 114 KB less.
- LUA_GC_ROOM (third_party/lua/lgc.c): lua_gc_room, set by the port to what
  its heap can still give, makes the collector start a cycle early enough
  and run it faster (twice, four times its step) when the heap is short of
  room for what the cycle lets be allocated: the garbage piled up at
  stepmul 200 was what filled the console's heap (Deadly Skeltons, 659 KB
  peak; 549 with it).
- LUA_NUM_COMPARE (third_party/lua/lvm.c): OP_LT and OP_LE compare two
  numbers in the VM (LTnum/LEnum in line), OP_EQ two values of one simple
  type, as Lua 5.4 does, instead of a call to luaV_lessthan, luaV_lessequal
  or luaV_equalobj; tables, userdata and mixed numbers still go there.
  The VM's table reads and writes send a short string key (a field, a
  global: each call of the API reads its function so) or an integer one to
  its own lookup at once, not through luaH_get's switch.
- LUA_INT32_DIV (third_party/lua/lvm.c): integer // and % of two values that
  fit in 32 bits with a 32-bit divide (the ARM's SDIV), not libgcc's 64-bit
  routine; the same results (-1 and 0 are handled before).
- LUA_TIC_FAST (api/luaapi.c, third_party/lua/lmathlib.c): the API's number
  arguments read in place (argS32: an integer that fits in 32 bits is
  itself, a float cut as C cuts it, anything else as lua_tonumber), the
  core's pointer read from the closure's upvalue (argCore), math.floor's
  argument floored in place. On the PC: Mario Bros 10 %, Wolf 80 13 %,
  Raycast Racer 15 % fewer instructions, the same frames in 155 carts.
  mget(x, y) with two numbers answered in lua_mget itself, the map read
  as tic_api_mget reads it: Miko Blade calls it some 47,000 times a
  frame; on the console, in play, 15.0 -> 16.9 fps, load 325 -> 291 %.
- TIC_TILE32 (core/draw.c): a 4bpp tile drawn whole at scale 1, not
  rotated (flipped or not), with the usual palette -- the identity, some
  colors transparent -- goes a row at a time: one 32-bit load of its 8
  pixels, the transparent colors' nibbles found 8 at a time, one masked
  32-bit store, at any x: the row shifted by 4 * (x % 8) bits lands in
  two aligned screen words, each written under its mask (aligned accesses
  only: the console builds with -mno-unaligned-access, where an unaligned
  memcpy is a byte loop). Pacman 80 calls spr() some 800 times a frame; drawTile's own
  time there fell by 43 % on the PC. The same frames in 112 carts and in
  tests/carts/tiles.lua, which draws tiles every way spr() and map() can.
  getPalette() finds what this path needs of its table (the transparent
  colors' mask, whether the rest is the identity) when it makes the table,
  not once a tile: map() draws up to 510 tiles with one table, and that
  scan was 40 % of drawTile's time in Bokdown on the console (in play
  33 -> 60 fps, load 101-109 % -> 91-96 %).
- TIC_TRI_UNROLL (core/draw.c): the triangles' loops over their three
  vertices unrolled (#pragma GCC unroll 3), so the barycentric weights stay
  in registers instead of being loaded, added and stored for every pixel of
  the bounding box. ttri() with depth was 51 % of Car's console time.
- TIC_BLIT_WORDS (core/core.c): the row blit's 8-byte loads and stores
  (a pair of pixels, a word of the screen) as two aligned 32-bit words. The
  console builds with -mno-unaligned-access, so memcpy() to a pointer of
  unknown alignment was a call: 16,000 calls a frame, memcpy 12.7 % of the
  console's time in Pacman 80.
- TIC_LAZY_ZBUFFER / TIC_ZBUFFER_FLOAT: ttri()'s depth buffer (261 KB of
  doubles) allocated when a cart first draws with depth, and in floats.
- TIC_BLIT_ROWS: the picture composed a row at a time, each row handed to
  tic_blit_row_hook, instead of a 256x144 ARGB buffer (147 KB).
- TIC_CART_CODE_EXTERNAL: the code read where the loaded cart has it (the
  console's flash) when it is one chunk ending in a zero, as
  tools/tic_prep.py writes it; copied otherwise (64 KB of RAM).
- TIC_BLIP_DIVISOR: the sound buffers' size, a fraction of a second (35 KB
  at upstream's tenth).
- TIC_CART_BANK_EXTERNAL: bank 0 read where the loaded cart has it, as
  tools/tic_prep.py writes it (two chunks of type 30, the bank as it is in
  memory); a cart without them, or one sync() writes to, gets a copy (82 KB).
  A PRO cart's banks 1-7 so too (chunks 29 and 28, the chunk's bank field
  the bank's): sync() reads them in place, copies one it writes to, and
  reads a bank the cart has nothing in as zeros, as TIC-80 does.
- Lua bytecode in chunks of type 31, loaded with lua_load a piece at a time
  (tools/tic_prep.py compiles the cart's Lua on the PC); a piece's size has
  24 bits, the chunk header's fourth byte the high 8, so that a cart with a
  function longer than 64 KB (Dunkman) has its bytecode in one piece and
  every code array in place.
- Lua's cast_num and lua_numbertointeger only defined if not already: with
  TIC_FAST_I2D src/glue.h defines them to go through the FPU's 32-bit VCVT
  when the value fits (the ARM has no 64-bit conversion; libgcc's software
  one was 4.6 % of a heavy cart's time). The same values come out.

To change one: edit third_party/, then write the patch again from the
pristine copy (git diff <the vendoring commit> -- third_party/tic80
third_party/lua third_party/blip-buf: not third_party/tlsf, which is not vendored
here).
"""
import argparse
import os
import re
import shutil
import subprocess
import sys

TIC80_SRC = [
    "tic.c", "tic.h", "api.h", "cart.c", "cart.h", "script.c", "script.h",
    "tools.c", "tools.h", "tilesheet.c", "tilesheet.h", "fontmap.c", "fontmap.h",
    "defines.h", "tic_assert.h", "fftdata.c", "fftdata.h", "vqtdata.c", "vqtdata.h",
    "core/core.c", "core/core.h", "core/draw.c", "core/draw_dep.c", "core/io.c",
    "core/sound.c", "core/font.inl", "core/altfont.inl", "core/draw_cache.h",
    "api/lua.c", "api/luaapi.c", "api/luaapi.h", "api/parse_note.c",
    "ext/fft.h", "ext/vqt.h", "ext/png.h", "ext/gif.h",
]
TIC80_INCLUDE = ["retro_endianness.h", "retro_inline.h", "tic80.h", "tic80_config.h", "tic80_types.h"]
LUA_SKIP = {"lua.c", "luac.c", "onelua.c", "ltests.c", "ltests.h"}
BLIP = ["blip_buf.c", "blip_buf.h", "license.txt", "readme.txt"]

RUNTIME_VERSIONS = """#pragma once
/* written by tools/vendor_tic80.py: only Lua is built */
#define TIC_RUNTIME_VERSION_LUA "5.3"
"""


def git_head(path):
    try:
        return subprocess.check_output(["git", "-C", path, "rev-parse", "HEAD"], text=True).strip()
    except (OSError, subprocess.CalledProcessError):
        return "unknown"


def copy(src, dst):
    os.makedirs(os.path.dirname(dst), exist_ok=True)
    shutil.copyfile(src, dst)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--src", required=True, help="a TIC-80 checkout with vendor/lua, vendor/blip-buf and vendor/moonscript")
    ap.add_argument("--lulpeg", required=True, help="a LuLPeg checkout (github.com/pygy/LuLPeg)")
    ap.add_argument("--dest", default=os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "third_party"))
    a = ap.parse_args()
    src, dest = os.path.abspath(a.src), os.path.abspath(a.dest)
    lulpeg = os.path.abspath(a.lulpeg)
    for need in ("src/tic.c", "vendor/lua/lua.h", "vendor/blip-buf/blip_buf.c", "vendor/moonscript/moonscript.h"):
        if not os.path.exists(os.path.join(src, need)):
            sys.exit(f"{src}: no {need} (are the vendor/lua, vendor/blip-buf and vendor/moonscript submodules "
                     "checked out?)")
    if not os.path.exists(os.path.join(lulpeg, "lulpeg.lua")):
        sys.exit(f"{lulpeg}: not a LuLPeg checkout")

    for sub in ("tic80", "lua", "blip-buf", "fennel", "moonscript", "lulpeg"):
        shutil.rmtree(os.path.join(dest, sub), ignore_errors=True)

    t = os.path.join(dest, "tic80")
    for f in TIC80_SRC:
        copy(os.path.join(src, "src", f), os.path.join(t, "src", f))
    for f in TIC80_INCLUDE:
        copy(os.path.join(src, "include", f), os.path.join(t, "include", f))
    copy(os.path.join(src, "LICENSE"), os.path.join(t, "LICENSE"))
    with open(os.path.join(t, "src", "runtime_versions.h"), "w") as f:
        f.write(RUNTIME_VERSIONS)
    with open(os.path.join(t, "src", "api", "lua.c")) as f:
        dats = sorted(set(re.findall(r'"\.\./build/assets/([\w.-]+\.tic\.dat)"', f.read())))
    for d in dats:
        p = os.path.join(t, "build", "assets", d)
        os.makedirs(os.path.dirname(p), exist_ok=True)
        with open(p, "w") as f:
            f.write("0\n")

    l = os.path.join(dest, "lua")
    lua_src = os.path.join(src, "vendor", "lua")
    for f in sorted(os.listdir(lua_src)):
        if f.endswith((".c", ".h")) and f not in LUA_SKIP:
            copy(os.path.join(lua_src, f), os.path.join(l, f))

    # Fennel's compiler (one Lua file, MIT, in TIC-80's own tree): not built
    # into the core, but run by tools/tic_prep.py on the PC to turn a Fennel
    # cart into Lua
    copy(os.path.join(src, "vendor", "fennel", "fennel.lua"), os.path.join(dest, "fennel", "fennel.lua"))

    # MoonScript's compiler, out of the C array TIC-80 builds it in from, and
    # LuLPeg for the LPeg it needs
    with open(os.path.join(src, "vendor", "moonscript", "moonscript.h")) as f:
        h = f.read()
    moon = bytes(int(x, 16) for x in re.findall(r"0x([0-9a-fA-F]{2})", h[h.index("{") + 1:h.rindex("}")]))
    os.makedirs(os.path.join(dest, "moonscript"), exist_ok=True)
    with open(os.path.join(dest, "moonscript", "moonscript.lua"), "wb") as f:
        f.write(moon)
    copy(os.path.join(src, "vendor", "moonscript", "LICENSE"), os.path.join(dest, "moonscript", "LICENSE"))
    copy(os.path.join(lulpeg, "lulpeg.lua"), os.path.join(dest, "lulpeg", "lulpeg.lua"))
    copy(os.path.join(lulpeg, "LICENSE"), os.path.join(dest, "lulpeg", "LICENSE"))

    tc = os.path.join(dest, "..", "tests", "carts")
    shutil.rmtree(tc, ignore_errors=True)
    os.makedirs(tc)
    demos = os.path.join(src, "demos")
    for f in sorted(os.listdir(demos)):
        if f.endswith((".lua", ".fnl", ".moon")):
            copy(os.path.join(demos, f), os.path.join(tc, f))
    copy(os.path.join(src, "LICENSE"), os.path.join(tc, "LICENSE"))

    b = os.path.join(dest, "blip-buf")
    for f in BLIP:
        copy(os.path.join(src, "vendor", "blip-buf", f), os.path.join(b, f))

    root = os.path.abspath(os.path.join(dest, ".."))
    pdir = os.path.join(root, "patches")
    for p in sorted(os.listdir(pdir)) if os.path.isdir(pdir) else []:
        if p.endswith(".patch"):
            subprocess.check_call(["patch", "-p1", "-s", "-d", root, "-i", os.path.join(pdir, p)])
            print(f"applied {p}")

    with open(os.path.join(dest, "UPSTREAM"), "w") as f:
        f.write("# written by tools/vendor_tic80.py\n")
        f.write(f"tic80    https://github.com/nesbox/TIC-80 {git_head(src)}\n")
        f.write(f"lua      https://github.com/lua/lua {git_head(lua_src)}\n")
        f.write(f"blip-buf https://github.com/nesbox/blip-buf {git_head(os.path.join(src, 'vendor', 'blip-buf'))}\n")
        f.write(f"moonscript https://github.com/nesbox/moonscript "
                f"{git_head(os.path.join(src, 'vendor', 'moonscript'))}\n")
        f.write(f"lulpeg   https://github.com/pygy/LuLPeg {git_head(lulpeg)}\n")
    print(f"vendored into {dest}")


if __name__ == "__main__":
    main()
