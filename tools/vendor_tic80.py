#!/usr/bin/env python3
"""Copy the part of TIC-80 the console core builds into third_party/.

    python3 tools/vendor_tic80.py --src PATH_TO_TIC80_CHECKOUT

PATH_TO_TIC80_CHECKOUT is a clone of github.com/nesbox/TIC-80 with the
vendor/lua and vendor/blip-buf submodules checked out
(git submodule update --init --depth 1 vendor/lua vendor/blip-buf).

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

Two files the upstream CMake build generates are written here instead:
runtime_versions.h (only Lua's) and the demo carts lua.c embeds
(build/assets/*.tic.dat) -- one zero byte each, so the core carries no demo
carts in its RAM.

third_party/UPSTREAM records the commits copied. The copied files are not
edited: anything the console needs changed is done from the build (defines)
or from src/.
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
    ap.add_argument("--src", required=True, help="a TIC-80 checkout with vendor/lua and vendor/blip-buf")
    ap.add_argument("--dest", default=os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "third_party"))
    a = ap.parse_args()
    src, dest = os.path.abspath(a.src), os.path.abspath(a.dest)
    for need in ("src/tic.c", "vendor/lua/lua.h", "vendor/blip-buf/blip_buf.c"):
        if not os.path.exists(os.path.join(src, need)):
            sys.exit(f"{src}: no {need} (are the vendor/lua and vendor/blip-buf submodules checked out?)")

    for sub in ("tic80", "lua", "blip-buf"):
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

    b = os.path.join(dest, "blip-buf")
    for f in BLIP:
        copy(os.path.join(src, "vendor", "blip-buf", f), os.path.join(b, f))

    with open(os.path.join(dest, "UPSTREAM"), "w") as f:
        f.write("# written by tools/vendor_tic80.py\n")
        f.write(f"tic80    https://github.com/nesbox/TIC-80 {git_head(src)}\n")
        f.write(f"lua      https://github.com/lua/lua {git_head(lua_src)}\n")
        f.write(f"blip-buf https://github.com/nesbox/blip-buf {git_head(os.path.join(src, 'vendor', 'blip-buf'))}\n")
    print(f"vendored into {dest}")


if __name__ == "__main__":
    main()
