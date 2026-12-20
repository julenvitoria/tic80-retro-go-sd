# Mouse carts

[Back to the README](../README.md) · [Español](raton.md)

Some carts are played with the mouse: MineTic, Powder Game, solitaires, minesweepers,
clickers. The console has no mouse, so the D-pad stands in for it:

| Game & Watch | Mouse |
|---|---|
| D-pad | moves the pointer: one pixel a frame at first, up to four after holding it a moment |
| A | left button |
| B | right button |
| GAME, TIME | stay TIC-80's X and Y |

The pointer is drawn over the picture: an arrow, or the cart's own pointer sprite if it has one.

## When it appears

The pause menu (PAUSE/SET) has a **Mouse** option, with three values:

- **Auto** (the default): the core watches what the cart reads. When it asks for the mouse and
  not for buttons, the pointer appears; when it asks for buttons and not for the mouse, the
  D-pad goes back to being the D-pad. At start, it follows what the cart says about itself
  (`-- input: mouse` in its code).
- **On**: always the pointer, for a cart that Auto gets wrong.
- **Off**: never the pointer.

The value is kept for each cart on its own (in `/data/tic80/<cart>.cfg`), so setting On for one
cart does not change the others.

## Limits

There is no keyboard: a cart that needs typing (a name, a text field) cannot be played. The
mouse's wheel is not there either.
