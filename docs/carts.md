# Tried carts

[Back to the README](../README.md) · [Español](cartuchos.md)

Every cart on our test card, tried on the console (a Zelda Game & Watch) on 2026-12-19 with
v0.2.1: each one started, played by a script pressing buttons, its speed measured and its
screen captured. All 122 start and 121 play normally (Palette: see its note).

**How to read the speed.** Frames a second over the first ten seconds after the cart starts:
its title screen or first level. 60 is the console's full speed. In play a cart can go faster
or slower than at its start: Miko Blade does 26 at its start and 17 in play, Fire 44 and 30,
JKRun 22 and 12.

| Speed | Carts |
|---|---|
| 60 | 85 |
| 30 to 59 | 21 |
| under 30 | 15 |

## Slow carts

The 15 carts under 30 frames a second. In TIC-80 a cart's own Lua code does its work; the
console's processor (280 MHz) is far slower than a PC's, so what costs a PC little costs it a
lot. What the core itself does (drawing sprites and maps, sound) is already fast; these carts
spend their time in their own code:

- **3D drawn by the cart's own Lua code** (raycasters, 3D landscapes, 3D tracks): LD39, Raycast
  Racer, Wolf 80, Rayportal, 3D demo (P3D), Grab the Blue Spheres, Beyond the Underground,
  JKRun.
- **A lot of Lua work every frame** (many map reads, many objects, effects): Tiny Dungeon,
  Casino, Labyrinth, Miko Blade, Jimi Can Not Read.
- **Slow on their start screen**, where they were measured: The Greedy Hero, Whitestone
  Survival.

## Not on the test card

- **Too big for the memory** (they stop with "not enough memory"): Doom80, FPS80, Nibiruman
  2080, A Spell of Snow (after about two minutes of play).
- **Tried only on a PC**, with the console's memory limit, on 2026-12-17 (before the memory
  savings of v0.2.0, not tried again since): Sonic Mini, Turns of War, Super Meat Boy demake,
  Bad Apple, Shadow over the Twelve Lands and Portal TIC-80 ran out of memory. Komet is written
  in Wren, which the core does not run.

## The list

| Cart | Speed | Notes |
|---|---|---|
| 3D demo | 20 | 3D drawn by its own Lua code |
| 8 Bit Panda | 58 |  |
| A clicker | 60 |  |
| a Dice Garden | 60 |  |
| Akumu maze | 60 |  |
| Amrogue | 60 |  |
| Anno | 37 |  |
| Ant racer | 60 |  |
| AntVania | 60 |  |
| Balmung | 60 |  |
| Bare Bones | 60 |  |
| Benchmark | 54 |  |
| Beyond the UnderGround | 19 | 3D drawn by its own Lua code |
| Birdhead | 60 |  |
| Blit segment demo cart | 60 |  |
| BlueyVANIA | 42 |  |
| BOKDOWN | 59 |  |
| BOXING | 60 |  |
| BrickGame | 60 |  |
| BUBBLENOID | 60 |  |
| BUBBLENOID DX | 60 |  |
| Building a Character | 60 |  |
| Bunnycake | 60 |  |
| C L A Y  P I G E O N | 57 |  |
| Casino | 20 | a lot of Lua work every frame; mouse |
| Cauliflower Power | 60 |  |
| Character Generator Shooting | 60 |  |
| Chibi Bear GUN MASSACRE! | 60 |  |
| Clownvaders | 60 |  |
| COLLAB16 I BASE | 60 |  |
| cPong | 60 |  |
| Crunch Boss | 60 |  |
| deadly skeltons | 45 |  |
| Doors of Doom | 60 |  |
| droptic | 60 |  |
| Dunkman | 60 |  |
| Fallspire | 50 |  |
| Fetch Quest | 50 |  |
| fire | 44 |  |
| font | 60 |  |
| Funky Stars | 60 |  |
| game title | 60 |  |
| GIAH! | 60 |  |
| Grab the Blue Spheres! | 16 | 3D drawn by its own Lua code |
| Grow quickly | 60 |  |
| I wonder if I had a younger sister | 60 |  |
| infinity-1 | 60 |  |
| ISEKI -Treasure hunt adventure- | 60 |  |
| Jab Runner | 45 |  |
| JETPAC | 60 |  |
| Jimi can not read | 27 | a lot of Lua work every frame |
| JKRun! | 22 | 3D drawn by its own Lua code |
| knotsnake | 60 |  |
| labyrinth | 23 | a lot of Lua work every frame |
| Last in Space | 60 |  |
| LD39 | 3 | 3D drawn by its own Lua code |
| Life of Tree | 60 |  |
| MadPhysicist | 53 |  |
| MainFighter | 60 |  |
| Mario Bros? | 60 |  |
| Master of Blocks 5-X: Devastation | 60 |  |
| Master of Blocks: Horror-Reflex | 60 |  |
| Master of Blocks: The Complete DX | 60 |  |
| mc80 | 60 |  |
| Memo game | 60 |  |
| Miko blade | 26 | a lot of Lua work every frame |
| Minesweeper | 60 |  |
| ModelRenderer | 41 |  |
| Music Demo | 60 |  |
| Nao vire nugget! [ENG] | 50 |  |
| NEWTOTOTONE | 60 |  |
| Oseo | 60 |  |
| PACMAN 80 | 58 | PRO cart |
| palette demo | — | B quits the cart (its own code); it then starts again |
| Patato Man | 60 |  |
| pattern | 60 |  |
| Pitchfall | 60 |  |
| potion curse | 30 |  |
| progressbar-80 | 60 |  |
| pslib | 60 |  |
| Racer-Z | 60 |  |
| Raid on Fort knox | 60 |  |
| Raycast Racer | 7 | 3D drawn by its own Lua code |
| RayPortal | 20 | 3D drawn by its own Lua code |
| Rebound 2.2: Revelations | 60 |  |
| Rebound 2: Electric Boogaloo | 60 |  |
| RETRO GUNNER (version 1.04) | 60 |  |
| robavoid | 60 |  |
| Runic Moon | 60 |  |
| Searching for Pixel | 60 |  |
| Secret Agents | 59 |  |
| sfx | 60 |  |
| Sheep Run | 60 |  |
| Skip Ahead | 60 |  |
| Solitaire | 60 |  |
| Soteria | 60 |  |
| STEEL WAR | 46 |  |
| Stele | 58 |  |
| Super Hexagon | 36 |  |
| Supernova | 54 |  |
| swordline | 60 |  |
| tetris | 60 |  |
| The Bone Zone | 60 | mouse |
| The Greedy Hero | 4 | slow on its start screen |
| The Master of Blocks | 60 |  |
| The Moon Pool | 60 |  |
| The Myths and Legends of Bone Knight | 60 |  |
| The Sky House | 60 |  |
| TIC!osu | 60 |  |
| TIC-80 plataformer template | 60 |  |
| TIC-Sweeper 0.9 | 60 |  |
| Ticris | 60 |  |
| Tiny Dungeon | 10 | a lot of Lua work every frame |
| TiXoNiX | 60 |  |
| Tube | 60 |  |
| Tumithak of the corridors | 60 |  |
| Ultimate tic-tac-toe: New Rules! | 60 |  |
| Warm Wheels | 60 |  |
| WCQ No.6 | 60 |  |
| Whitestone Survival | 6 | slow on its start screen |
| Witchem up | 60 |  |
| Wolf-80 | 8 | 3D drawn by its own Lua code |
