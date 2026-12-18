# TIC-80 for the Game & Watch (retro-go SD)

*[Leer en español](README.es.md)*

The [TIC-80](https://tic80.com) fantasy console as an external core for the
**retro-go SD** firmware. It is TIC-80's own engine (drawing, sound chip,
Lua API), trimmed to fit the console's memory and checked frame by frame
against the original on the PC.

- **Lua carts, and Fennel and MoonScript ones**: `tools/tic_prep.py` turns
  those two into Lua on the PC, with their own compilers, so the console
  runs them as Lua. Other languages (JavaScript, Wren, Python...) are not
  built in: they would not fit next to Lua.
- **PRO carts too**: their eight banks are read from the flash, as
  `tools/tic_prep.py` writes them, and code over 64 KB fits once compiled.
  What still limits a cart is the memory its Lua takes.
- No game is included: carts are their authors'. TIC-80's own demos are
  in [tests/carts](tests/carts).

**State:** it runs on the console (a Zelda Game & Watch): of 123 carts tried
there on 2026-12-18, 121 run -- 75 at 60 fps, 30 between 30 and 59, 16
below 30. Palette restarts itself; a few large carts run out of memory.

## On the SD card

You need retro-go SD firmware v2.0.0-rc1 or later.

```
/cores/tic80.bin              <- the core
/roms/tic80/tetris.tic        <- each cart, as a .tic
```

In the launcher it is the **TIC-80** tab.

## Preparing carts

Carts come as `.tic`, `.png` or text projects (`.lua`); tic80.com and
itch.io have thousands, most of them free. The core reads a plain `.tic`;
[`tools/tic_prep.py`](tools/tic_prep.py) (Python 3 and `pip install lupa`)
makes one from any of them:

```
python3 tools/tic_prep.py mygame.png tetris.lua --out-dir sd/roms/tic80
python3 tools/tic_prep.py mygame.tic --info     # what it holds, and what the core cannot run
```

With lupa it compiles the Lua code on the PC: the console then needs
neither Lua's parser nor the source, which leaves 100 KB and more to the
game -- large carts fit only so; and the compiled code itself is run
where the flash has it, not copied into memory. The cart's sprites, map
and sound are
written as the engine has them in memory, and read from the flash. And
when `--out-dir` is a card's `roms/tic80`, each cart's own cover goes to
`covers/tic80` for the launcher. [docs/carts.md](docs/carts.md): the 30
most played carts of tic80.com, tried.

## Controls

| Game & Watch | TIC-80 |
|---|---|
| D-pad | D-pad |
| A, B | A (Z), B (X) |
| GAME, TIME (and START, SELECT on the Zelda console) | X (A), Y (S) |
| PAUSE/SET | retro-go's menu |

A cart played with the mouse gets a pointer: the D-pad moves it (faster
the longer it is held), A is the left button and B the right. It comes by
itself when the cart asks for the mouse and not for buttons (or says
`-- input: mouse`), and goes when it asks for buttons and not the mouse;
the pause menu's **Mouse** forces it on or off (kept for that cart).

## What a cart can count on

- **Picture:** 240x136 scaled to 320x181, the border's colour above and
  below.
- **Sound:** the four channels at 44100 Hz, mono.
- **Saves:** the cart's persistent memory (`pmem`) is kept in
  `/data/tic80/<cart>.pmem`. retro-go's save states are not supported yet.
- **Memory:** about 700 KB (what the firmware leaves free varies a little) for the engine (135 KB of it) and the cart's Lua data;
  Lua's values take 12 bytes, not the ARM's 16, and its garbage collector
  works faster when the heap runs short. Most carts fit; one that keeps more
  data stops with "not enough memory" (TIC-80's big `quest` demo, 1.2 MB,
  does). Of tic80.com's 30 most played,
  22 run and 7 run out of memory ([docs/carts.md](docs/carts.md)).
- Not available: the keyboard (the mouse is the D-pad's pointer), the
  studio, `fft()`/`vqt()` (they read silence).

## Building

```
make            # build/ticrun: the engine on the PC, without a window
make test       # the engine against upstream's, frame by frame, and printf
make -C port    # port/tic80.bin, with Arm's toolchain (GCC_PATH=...)
```

- [`third_party/`](third_party): TIC-80's engine, Lua 5.3 and blip-buf as
  upstream has them ([`tools/vendor_tic80.py`](tools/vendor_tic80.py)),
  plus [`patches/tic80-console.patch`](patches/tic80-console.patch): each
  memory saving behind a define that is off by default.
- [`src/`](src): what both builds share -- `snprintf` (the console's C
  library writes neither `%lld` nor floats), Lua's random numbers, stubs.
- [`port/`](port): the console side -- screen, sound, buttons, the heap.
- [`host/ticrun.c`](host/ticrun.c): the PC runner (frame hashes, PPM
  pictures, WAV, a heap cap like the console's).

## Licence

GPL v2, like retro-go ([COPYING](COPYING)). TIC-80 and Lua are MIT,
blip-buf LGPL 2.1, TLSF BSD: their licences are in `third_party/`.
