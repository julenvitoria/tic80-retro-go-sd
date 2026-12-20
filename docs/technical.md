# Technical details and building

[Back to the README](../README.md) · [Español](tecnico.md)

## What a cart can count on

- **Picture:** TIC-80's 240x136 scaled to 320x181, the border's colour above and below.
- **Sound:** the four channels at 44100 Hz, mono.
- **Saves:** the cart's persistent memory (`pmem`) in `/data/tic80/<cart>.pmem`. Retro-Go's save
  states are not supported yet.
- **Memory:** about 715 KB (what the firmware leaves free varies a little) for the engine
  (135 KB of it) and the cart's Lua data. Lua's values take 12 bytes, not the ARM's usual 16,
  and its garbage collector works harder when the heap runs short. A cart that keeps more data
  stops with "not enough memory" (TIC-80's big `quest` demo, 1.2 MB, does).
- **Not available:** the keyboard (the mouse is the D-pad's pointer), the studio, `fft()` and
  `vqt()` (they read silence), languages other than Lua, Fennel and MoonScript.

## How it is made

It is TIC-80's own engine (drawing, sound chip, Lua API), not a rewrite: the same C code,
with Lua 5.3 and blip-buf, compiled for the console. What changed is how it uses memory, so
that it fits in the console's, and a few hot paths made faster; each change is behind a define
that is off by default, so the same sources build the original engine on a PC.

- [`third_party/`](../third_party): TIC-80's engine, Lua 5.3 and blip-buf as upstream has them
  ([`tools/vendor_tic80.py`](../tools/vendor_tic80.py), whose docstring lists every define),
  plus [`patches/tic80-console.patch`](../patches/tic80-console.patch): the changes, in one
  file.
- [`src/`](../src): what both builds share -- `snprintf` (the console's C library writes neither
  `%lld` nor floats), Lua's random numbers, stubs.
- [`port/`](../port): the console side -- screen, sound, buttons, mouse, the heap.
- [`host/ticrun.c`](../host/ticrun.c): the PC runner (frame hashes, PPM pictures, WAV, a heap
  capped as the console's).
- [`tools/tic_prep.py`](../tools/tic_prep.py): prepares carts ([preparing.md](preparing.md)).
- [`tests/carts`](../tests/carts): TIC-80's own demos.

## Building

```
make            # build/ticrun: the engine on the PC, without a window
make test       # the engine against upstream's, frame by frame, and printf
make -C port    # port/tic80.bin, with Arm's toolchain (GCC_PATH=...)
```

Build the console core with Arm GNU Toolchain 15.2: a core built with GCC 10.2 crashes on the
console. Every push is built by GitHub Actions; a `v*` tag makes a draft release with
`tic80.bin` and the tools zip.

## How it is tested

- **On a PC:** `make test` runs TIC-80's demos through this engine and upstream's and compares
  every frame. A change to the drawing code is also run on about 110 carts, 900 frames each,
  with the same button presses, and every frame compared with the previous build's.
- **Under gwemu** (a Game & Watch emulator): the core starts a cart and draws it.
- **On the console:** each release is tried on the 122 carts of the test card, cart by cart,
  and its speed measured ([carts.md](carts.md)).
