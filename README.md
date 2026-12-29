# TIC-80 for Game & Watch (Retro-Go SD)

**English** | [Español](README.es.md)

The [TIC-80](https://tic80.com) fantasy console as a core for the Nintendo Game & Watch running
sylverb's **Retro-Go SD** firmware. It is TIC-80's own engine (drawing, sound chip, Lua),
trimmed to fit the console's memory and checked frame by frame against the original on a PC.

No carts are included: carts belong to their authors. tic80.com and itch.io have thousands,
most of them free.

**Contents:** [What you need](#what-you-need) · [Installation](#installation) ·
[Controls](#controls) · [Saving](#saving) · [Compatibility](#compatibility) ·
[Known limitations](#known-limitations) · [Guides](#guides) · [Licence](#licence)

## What you need

- A Game & Watch (Mario or Zelda) with the **Retro-Go SD firmware v2.0.0-rc1 or later**.
  Older versions cannot load cores from `/cores/`.
- From the [latest release](https://github.com/julenvitoria/tic80-retro-go-sd/releases/latest):
  `tic80.bin`, and `tic80-tools-vX.Y.Z.zip` to prepare your carts on a PC.

## Installation

1. Copy `tic80.bin` to `/cores/` on the SD card (replace the old one when updating).
2. Prepare each cart on a PC with `tic_prep.py` (in the tools zip; Python 3 and
   `pip install lupa pillow`) and put the `.tic` it writes in `/roms/tic80/`:

   ```
   python3 tic_prep.py mygame.png tetris.lua --out-dir SD/roms/tic80
   ```

   ```
   /cores/tic80.bin              <- the core
   /roms/tic80/tetris.tic        <- each cart, prepared
   /covers/tic80/tetris.img      <- its cover (tic_prep.py writes it)
   /data/tic80/                  <- the carts' saves (the core writes them)
   ```

3. In the menu the carts are in the **TIC-80** tab.

A cart copied as it comes from the web may not open: `tic_prep.py` turns it into what the core
reads and compiles its code, which leaves far more memory to the game. Formats, languages,
PRO carts and covers: [docs/preparing.md](docs/preparing.md).

## Controls

| Game & Watch | TIC-80 |
|---|---|
| D-pad | D-pad |
| A, B | A, B |
| GAME, TIME (and START, SELECT on the Zelda console) | X, Y |
| PAUSE/SET | Retro-Go's menu |

Carts played with the mouse get a pointer moved with the D-pad, A being the left button and
B the right. It appears by itself; the pause menu's **Mouse** option forces it on or off.
Details: [docs/mouse.md](docs/mouse.md).

## Saving

A cart's own saves (its persistent memory) are kept in `/data/tic80/` and survive power-off.
Retro-Go's save states (saving anywhere from the pause menu) are not supported yet.

## Compatibility

Tried on the console, cart by cart: of the 122 carts on our test card all start, and 121 play
normally. The speeds were measured with v0.2.1; v0.2.2, the current version, runs them the same:

| Speed | Carts |
|---|---|
| 60 frames a second (full speed) | 85 |
| 30 to 59 | 21 |
| under 30 | 15 |

The full list, with each cart's speed: [docs/carts.md](docs/carts.md).

## Known limitations

- **Slow carts.** 15 carts run under 30 frames a second, most of them 3D games (raycasters,
  3D landscapes, 3D race tracks) whose own Lua code does the drawing maths. The console's
  processor is far slower than a PC's, and that code is the whole cost. Which ones, and why:
  [docs/carts.md](docs/carts.md#slow-carts).
- **Carts too big for the memory.** The game gets about 700 KB. Doom80, FPS80, Nibiruman 2080
  and A Spell of Snow need more and stop with "not enough memory" (A Spell of Snow after
  about two minutes).
- **Palette** quits when B is pressed: its own code does it, and on the console the cart then
  starts again.
- **Only Lua carts**, and Fennel and MoonScript ones (`tic_prep.py` turns them into Lua).
  JavaScript, Wren, Python and the rest would not fit next to Lua.
- **No keyboard and no studio**: carts that need typing cannot be played. `fft()` and `vqt()`
  read silence.
- **No save states** yet (see [Saving](#saving)).

Found a bug? Open an issue on GitHub with the cart's name, where you got it, and a photo.

## Guides

| Page | What is in it |
|---|---|
| [Preparing carts](docs/preparing.md) | `tic_prep.py`, formats, languages, PRO carts, covers |
| [Mouse carts](docs/mouse.md) | The pointer, when it appears, the **Mouse** option |
| [Tried carts](docs/carts.md) | The full list with each speed, and the slow ones |
| [Technical details and building](docs/technical.md) | Memory, picture, sound, how it is built and tested |

## Licence

GPL v2, like Retro-Go ([COPYING](COPYING)). TIC-80 and Lua are MIT, blip-buf LGPL 2.1,
TLSF BSD: their licences are in `third_party/`.
