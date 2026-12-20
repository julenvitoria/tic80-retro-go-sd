# Preparing carts

[Back to the README](../README.md) · [Español](preparar.md)

The core reads one kind of file: a `.tic` written by `tic_prep.py`. Carts come in other forms,
and most `.tic` files from the web keep their code compressed, which the core cannot read, so
every cart goes through `tic_prep.py` once, on a PC.

## What you need

- Python 3.
- `pip install lupa pillow`: lupa compiles each cart's Lua code on the PC (see below); Pillow
  writes the covers and reads old `.png` carts. Without lupa the cart still works, but it uses
  more of the console's memory.
- `tic_prep.py`, from the release's `tic80-tools-vX.Y.Z.zip`. For Fennel and MoonScript carts,
  use the one in a copy of this repository instead: it needs those languages' compilers, which
  are in `third_party/`.

## Use

```
python3 tic_prep.py mygame.png tetris.lua snake.tic --out-dir SD/roms/tic80
python3 tic_prep.py mygame.tic --info
```

- It takes the forms TIC-80 itself opens: `.tic`, `.png` carts, and text projects (`.lua`,
  `.fnl`, `.moon`: the code, then the data as `-- <TILES>` sections, as the studio saves them
  and as TIC-80's own demos come). The output keeps the input's name, with `.tic`.
- `--info` writes nothing: it says what the cart holds (its language, its banks, its size) and
  why the console may not run it.
- `--text` leaves the code as text instead of compiling it: what TIC-80 itself reads. The core
  runs it too, with more of its memory.

## What it does

- **Compiles the Lua code** on the PC (with lupa). The console then needs neither Lua's parser
  nor the source text, which leaves 100 KB and more to the game: some large carts fit only
  so. The compiled code is run where the flash has it, not copied into memory.
- **Writes the cart's graphics, map and sound** as the engine has them in memory, and the
  core reads them from the flash.
- **Fennel and MoonScript carts** are turned into Lua first, by each language's own compiler,
  the way TIC-80 runs them; then they are Lua carts like the others. Other languages
  (JavaScript, Wren, Python, Squirrel, Janet...) are not built into the core: `--info` says so.
- **PRO carts** (eight banks of graphics, map and sound, and code over 64 KB) work: their banks
  are read from the flash too. What still limits a cart is the memory its Lua takes.
- **Covers.** When `--out-dir` is a card's `roms/tic80`, each cart's cover (its own screen) goes
  to `covers/tic80` beside it, 128 pixels wide, for the menu. `--covers DIR` puts them
  elsewhere; `--no-covers` writes none.

## Updating

Carts prepared by an older `tic_prep.py` keep working, but prepare them again with the latest
one when its release notes say so: v0.2.0 moved the compiled code into the flash, which gives
the game more memory. Running it again on a `.tic` it wrote before is fine. Your saves are
kept.
