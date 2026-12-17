#!/usr/bin/env python3
"""Turn a TIC-80 cart into the plain .tic the console core reads.

    python3 tools/tic_prep.py CART [CART ...] --out-dir DIR
    python3 tools/tic_prep.py CART --info

CART is any of the forms TIC-80 itself opens:

- a .tic file;
- a .png cart (the cart in its "caRt" chunk, or -- older carts -- hidden
  in the picture's low bits, which needs Pillow);
- a text project (.lua, .moon, .fnl, .js, ...: the code, then the data as
  "-- <TILES>" sections), as the studio saves and as TIC-80's own demos are.

What comes out is a .tic the core loads without zlib, PNG or GIF -- those
are not built into it -- and with as little of the console's memory as it
can:

- Lua is compiled here (with lupa: pip install lupa) into bytecode without
  its debug information, as the console's Lua reads it (Lua 5.3, 4-byte
  size_t: to_console() re-writes the PC's). The console then needs neither
  the parser nor the source: 100 KB and more of memory a large cart. The
  code chunk keeps the header comments and the tags the engine reads
  (script, input, saveid); the bytecode goes in chunks of type 31, which
  TIC-80 itself skips. Without lupa, or with --text, the code stays text.
- Text code is stored uncompressed (a CHUNK_CODE_ZIP is inflated here) as
  one chunk ending in a zero byte, which the core reads in place, from the
  flash, instead of copying it.
- The deprecated GIF cover is dropped (it is only the picture the studio
  shows); everything else is copied as it was.

The name is the input's, with .tic.

--info prints what the cart holds instead: its language, the banks it
uses and its size, and why the console may not run it (a language the core
does not have, code over 64 KB, banks other than 0).
"""
import argparse
import os
import re
import struct
import sys
import zlib

# ChunkType (src/cart.c)
CHUNK = dict(DUMMY=0, TILES=1, SPRITES=2, COVER_DEP=3, MAP=4, CODE=5, FLAGS=6, SAMPLES=9,
             WAVEFORM=10, PALETTE=12, PATTERNS_DEP=13, MUSIC=14, PATTERNS=15, CODE_ZIP=16,
             DEFAULT=17, SCREEN=18, BINARY=19, LANG=20)
CHUNK_NAME = {v: k for k, v in CHUNK.items()}
LUA_BYTECODE = 31          # not TIC-80's: the core's (third_party/tic80/src/cart.c)
PIECE = 65535              # bytes of bytecode a chunk
BANK_SIZE = 65536

# The project format's sections (src/studio/project.c, BinarySections): tag,
# chunk, rows, bytes a row, nibbles swapped in the text. The rows lie one
# after the other in the chunk; sizes from the headers (tic.h).
SECTIONS = [
    ("TILES", "TILES", 256, 32, True),
    ("SPRITES", "SPRITES", 256, 32, True),
    ("MAP", "MAP", 136, 240, True),
    ("WAVES", "WAVEFORM", 16, 16, True),
    ("SFX", "SAMPLES", 64, 66, True),
    ("PATTERNS", "PATTERNS", 60, 192, True),
    ("TRACKS", "MUSIC", 8, 51, True),
    ("FLAGS", "FLAGS", 2, 256, True),
    ("SCREEN", "SCREEN", 136, 120, True),
    ("PALETTE", "PALETTE", 2, 48, False),
]

# Languages (src/api/*.c): id, name, the comment a project's sections use, extension
LANGS = [
    (10, "lua", "--", ".lua"), (11, "ruby", "#", ".rb"), (12, "js", "//", ".js"),
    (13, "moon", "--", ".moon"), (14, "fennel", ";;", ".fnl"), (15, "squirrel", "//", ".nut"),
    (16, "wren", "//", ".wren"), (17, "wasm", "--", ".wasmp"), (18, "janet", "#", ".janet"),
    (19, "scheme", ";;", ".scm"), (20, "python", "#", ".py"), (22, "forth", "\\", ".fth"),
]
CORE_LANGS = {"lua"}           # what the console core is built with


class CartError(Exception):
    pass


# ------------------------------------------------------------------ chunks

def read_chunks(data):
    """[(type, bank, payload)] of a .tic image"""
    out, p = [], 0
    while p + 4 <= len(data):
        b0, size, _temp = data[p], struct.unpack_from("<H", data, p + 1)[0], data[p + 3]
        ctype, bank = b0 & 31, b0 >> 5
        p += 4
        if size == 0 and ctype in (CHUNK["CODE"], CHUNK["BINARY"]):
            size = BANK_SIZE
        out.append((ctype, bank, data[p:p + size]))
        p += size
    return out


def write_chunk(ctype, bank, payload):
    n = len(payload)
    if n > BANK_SIZE or (n == BANK_SIZE and ctype not in (CHUNK["CODE"], CHUNK["BINARY"])):
        raise CartError(f"chunk {CHUNK_NAME.get(ctype, ctype)} of {n} bytes")
    return bytes([ctype | (bank << 5)]) + struct.pack("<H", n & 0xFFFF) + b"\0" + payload


def trim(b):
    return b.rstrip(b"\0")


# ---------------------------------------------------------------- readers

def from_png(data):
    """the raw .tic inside a PNG cart"""
    if data[:8] != b"\x89PNG\r\n\x1a\n":
        raise CartError("not a PNG")
    p = 8
    while p + 8 <= len(data):
        n, kind = struct.unpack_from(">I4s", data, p)
        if kind == b"caRt":
            return zlib.decompress(data[p + 8:p + 8 + n])
        p += 12 + n
    # the older carts: in the low bits of the picture's bytes (src/ext/png.c)
    try:
        from PIL import Image
    except ImportError:
        raise CartError("the cart is hidden in the picture's pixels: that needs Pillow (pip install pillow)")
    import io
    px = Image.open(io.BytesIO(data)).convert("RGBA").tobytes()

    def bits(src, start_bit, count):
        v = 0
        for i in range(count):
            v |= ((src[(start_bit + i) >> 3] >> ((start_bit + i) & 7)) & 1) << i
        return v
    header = bytearray(4)
    for i in range(8):                       # 8 pixel bytes, 4 bits each
        nib = px[i] & 15
        header[i >> 1] |= nib << (4 * (i & 1))
    nbits, size = header[0], header[1] | header[2] << 8 | header[3] << 16
    if not (1 <= nbits <= 8) or size <= 0:
        raise CartError("a PNG with no cart in it")
    out = bytearray(size)
    for i in range((size * 8 + nbits - 1) // nbits):
        v = px[8 + i] & ((1 << nbits) - 1)
        for k in range(nbits):
            bit = i * nbits + k
            if bit >= size * 8:
                break
            if v >> k & 1:
                out[bit >> 3] |= 1 << (bit & 7)
    return zlib.decompress(bytes(out))


def from_project(text, ext):
    """chunks of a text project, as tic_project_load reads it"""
    lang = next((l for l in LANGS if l[3] == ext), None)
    if not lang:
        raise CartError(f"no TIC-80 language has projects ending {ext}")
    comment = lang[2]
    text = text.replace("\r", "")
    tags = [s[0] for s in SECTIONS] + ["LANG"]
    first = text.split("\n", 1)[0]
    code_only_data = any(first.startswith(f"{comment} <{t}") for t in tags)
    m = text.find(f"\n{comment} <")
    code = "" if code_only_data else (text[:m] if m >= 0 else text.rstrip("\n"))
    chunks = []
    for tag, chunk, rows, size, flip in SECTIONS:
        for bank in range(8):
            t = tag + (str(bank) if bank else "")
            sec = re.search(rf"^{re.escape(comment)} <{t}>\n(.*?)^{re.escape(comment)} </{t}>", text, re.S | re.M)
            if not sec:
                continue
            buf = bytearray(rows * size)
            for line in sec.group(1).split("\n"):
                mm = re.match(rf"{re.escape(comment)} (\d\d\d):([0-9a-fA-F]+)", line)
                if not mm:
                    continue
                row, hexs = int(mm.group(1)), mm.group(2)[:size * 2]
                if row >= rows:
                    continue
                for i in range(len(hexs) // 2):
                    pair = hexs[2 * i:2 * i + 2]
                    if flip:
                        pair = pair[::-1]
                    buf[row * size + i] = int(pair, 16)
            chunks.append((CHUNK[chunk], bank, trim(bytes(buf)) if chunk != "PALETTE" else bytes(buf)))
    lang_sec = re.search(rf"^{re.escape(comment)} <LANG>\n{re.escape(comment)} 000:([0-9a-fA-F]{{2}})", text, re.M)
    if lang_sec:
        chunks.append((CHUNK["LANG"], 0, bytes([int(lang_sec.group(1), 16)])))
    else:
        chunks.append((CHUNK["LANG"], 0, bytes([lang[0]])))
    code_b = code.encode("utf-8")
    return chunks, code_b


# --------------------------------------------------------------- bytecode

LUA_HEADER = b"\x1bLua\x53\x00\x19\x93\r\n\x1a\n"


def lua_bytecode(code):
    """the cart's Lua compiled with its debug information stripped, in the
    console's format (Lua 5.3, size_t of 4 bytes), or None without lupa"""
    try:
        from lupa import lua53
    except ImportError:
        return None
    rt = lua53.LuaRuntime(encoding=None)
    compile_ = rt.eval(b"function(src) local f, e = load(src, '=cart') "
                       b"if not f then return false, e end return string.dump(f, true), false end")
    bc, err = compile_(code)
    if not bc:
        raise CartError(f"the code does not compile: {err.decode('utf-8', 'replace') if err else '?'}")
    return to_console(bytes(bc))


def to_console(bc):
    """a Lua 5.3 binary chunk re-written with 4-byte size_t (the console's):
    only the header's sizeof(size_t) and the long strings' lengths change"""
    if not bc.startswith(LUA_HEADER):
        raise CartError("not Lua 5.3 bytecode")
    p = len(LUA_HEADER)
    sint, ssize, sins, sinteger, snum = bc[p:p + 5]
    if (sint, sins, sinteger, snum) != (4, 4, 8, 8):
        raise CartError("Lua bytecode of another build")
    out = bytearray(bc[:p]) + bytes([sint, 4, sins, sinteger, snum])
    p += 5
    out += bc[p:p + 16]                          # LUAC_INT, LUAC_NUM
    p += 16

    def take(n):
        nonlocal p
        b = bc[p:p + n]
        p += n
        return b

    def copy(n):
        out.extend(take(n))

    def int_():
        b = take(4)
        out.extend(b)
        return struct.unpack("<i", b)[0]

    def string():
        n = take(1)[0]
        if n == 0xFF:
            n = struct.unpack("<Q" if ssize == 8 else "<I", take(ssize))[0]
            if n >= 1 << 32:
                raise CartError("a string over 4 GB")
            out.append(0xFF)
            out.extend(struct.pack("<I", n))
        else:
            out.append(n)
        if n:
            copy(n - 1)

    def function():
        string()                                 # source
        copy(4 + 4 + 3)                          # lines, params, vararg, stack
        copy(4 * int_())                         # code
        for _ in range(int_()):                  # constants
            t = take(1)[0]
            out.append(t)
            if t == 1:
                copy(1)
            elif t in (3, 19):
                copy(8)
            elif t in (4, 20):
                string()
            elif t != 0:
                raise CartError(f"a constant of type {t}")
        copy(2 * int_())                         # upvalues
        for _ in range(int_()):                  # nested functions
            function()
        copy(4 * int_())                         # lineinfo
        for _ in range(int_()):                  # local names
            string()
            copy(8)
        for _ in range(int_()):                  # upvalue names
            string()

    copy(1)                                      # sizeupvalues of the main closure
    function()
    if p != len(bc):
        raise CartError("trailing bytes after the bytecode")
    return bytes(out)


# --------------------------------------------------------------- the cart

def load(path):
    """(chunks without code, the code bytes) of any cart form"""
    with open(path, "rb") as f:
        data = f.read()
    ext = os.path.splitext(path)[1].lower()
    if ext == ".png":
        data = from_png(data)
        ext = ".tic"
    if ext != ".tic":
        return from_project(data.decode("utf-8", "replace"), ext)
    chunks, code_banks, zipped = [], {}, None
    for ctype, bank, payload in read_chunks(data):
        if ctype == CHUNK["CODE"]:
            code_banks[bank] = payload
        elif ctype == CHUNK["CODE_ZIP"]:
            zipped = zlib.decompress(payload)
        elif ctype == CHUNK["COVER_DEP"]:
            continue
        else:
            chunks.append((ctype, bank, payload))
    if zipped is not None:
        code = zipped
    else:   # banks joined last first, as cart.c does (RFOR)
        code = b"".join(code_banks[b] for b in sorted(code_banks, reverse=True))
    return chunks, code.split(b"\0", 1)[0]


def language(chunks, code):
    for ctype, bank, payload in chunks:
        if ctype == CHUNK["LANG"] and payload and payload[0]:
            for l in LANGS:
                if l[0] == payload[0]:
                    return l[1]
    text = code[:4096].decode("utf-8", "replace")
    for l in LANGS:
        if re.search(rf"^\s*{re.escape(l[2])}\s*script:\s*{l[1]}\b", text, re.M):
            return l[1]
    return "lua"


def problems(chunks, code):
    out = []
    lang = language(chunks, code)
    if lang not in CORE_LANGS:
        out.append(f"written in {lang}: the core runs {', '.join(sorted(CORE_LANGS))}")
    if len(code) > BANK_SIZE:
        out.append(f"{len(code)} bytes of code: over one 64 KB bank (a PRO cart): it fits only compiled (lupa)")
    banks = sorted({b for t, b, p in chunks if b and t not in (CHUNK["LANG"],)})
    if banks:
        out.append(f"data in bank{'s' if len(banks) > 1 else ''} {', '.join(map(str, banks))} (a PRO cart): "
                   "the core keeps bank 0")
    if any(t == CHUNK["BINARY"] for t, b, p in chunks):
        out.append("a WASM binary: the core has no WASM")
    inp = metatag(code, "input", "--")
    if inp in (b"mouse", b"keyboard"):
        out.append(f"played with the {inp.decode()} (-- input: {inp.decode()}): the console has only buttons")
    return lang, out


def metatag(code, tag, comment):
    """tic_tool_metatag (src/tools.c): the value after the first "-- tag:"
    (or "tag:") in the code, to its line's end, trimmed"""
    key = (f"{comment} {tag}:" if comment else f"{tag}:").encode()
    i = code.find(key)
    if i < 0:
        return None
    start = i + len(key)
    end = code.find(b"\n", start)
    if end < 0:
        return None
    return code[start:end].strip()[:127]


def header_of(code):
    """the code's first comment lines (title, author...) and every tag the
    engine reads from the code (script, input, saveid), as the engine would
    find them in the full code: what stays of the text beside the bytecode"""
    lines = []
    for line in code.split(b"\n"):
        if not line.startswith(b"--"):
            break
        lines.append(line)
    text = b"\n".join(lines) + b"\n"
    for tag, comment in (("script", "--"), ("input", "--"), ("saveid", None)):
        v = metatag(code, tag, comment)
        if v is not None and metatag(text, tag, comment) != v:
            text += b"-- " + tag.encode() + b": " + v + b"\n"
    return text


def save(chunks, code, path, bytecode=None):
    out = bytearray()
    for ctype, bank, payload in chunks:
        out += write_chunk(ctype, bank, payload)
    if bytecode:
        # the header comments as the code, the bytecode in pieces after it
        pieces = [bytecode[k:k + PIECE] for k in range(0, len(bytecode), PIECE)]
        if len(pieces) > 8:
            raise CartError(f"{len(bytecode)} bytes of bytecode: more than 8 chunks")
        out += write_chunk(CHUNK["CODE"], 0, header_of(code) + b"\0")
        for k, piece in enumerate(pieces):
            out += write_chunk(LUA_BYTECODE, k, piece)
        with open(path, "wb") as f:
            f.write(out)
        return len(out)
    if len(code) >= BANK_SIZE:
        raise CartError(f"{len(code)} bytes of code: more than the 64 KB the core reads")
    if code:
        # ended by its string's end, inside the chunk: the core then reads the
        # code where the flash has it instead of copying it into RAM (TIC-80
        # itself reads the same chunk, its last byte a zero, as before)
        out += write_chunk(CHUNK["CODE"], 0, code + b"\0")
    with open(path, "wb") as f:
        f.write(out)
    return len(out)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("carts", nargs="+")
    ap.add_argument("--out-dir", help="where the .tic files go")
    ap.add_argument("--info", action="store_true", help="only say what each cart holds")
    ap.add_argument("--text", action="store_true",
                    help="keep the Lua code as text instead of compiling it (needs more of the console's memory)")
    a = ap.parse_args()
    if not a.info and not a.out_dir:
        ap.error("--out-dir or --info")
    bad = 0
    warned_lupa = False
    for path in a.carts:
        try:
            chunks, code = load(path)
            lang, why = problems(chunks, code)
            if a.info:
                kinds = sorted({CHUNK_NAME.get(t, str(t)) for t, b, p in chunks})
                print(f"{path}: {lang}, {len(code)} B of code, {', '.join(kinds)}")
                for w in why:
                    print(f"  ! {w}")
                continue
            os.makedirs(a.out_dir, exist_ok=True)
            out = os.path.join(a.out_dir, os.path.splitext(os.path.basename(path))[0] + ".tic")
            bc = None
            if lang == "lua" and not a.text:
                bc = lua_bytecode(code)
                if bc is None and not warned_lupa:
                    print("  ! no lupa (pip install lupa): the code stays as text, which needs more of the "
                          "console's memory", file=sys.stderr)
                    warned_lupa = True
                # a cart over 64 KB of code (a PRO cart) still fits as bytecode
                why = [w for w in why if not (bc and "bytes of code" in w)]
            n = save(chunks, code, out, bc)
            print(f"{out}: {n} B ({lang}{', compiled' if bc else ''})")
            for w in why:
                print(f"  ! {w}")
        except (CartError, OSError, zlib.error, ValueError) as e:
            print(f"{path}: {e}", file=sys.stderr)
            bad += 1
    sys.exit(1 if bad else 0)


if __name__ == "__main__":
    main()
