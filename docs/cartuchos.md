# Cartuchos probados

[Volver al README](../README.es.md) · [English](carts.md)

Todos los cartuchos de nuestra tarjeta de pruebas, probados en la consola (una Game & Watch de
Zelda) el 19-12-2026 con la v0.2.1: cada uno arrancado, jugado por un programa que pulsa
botones, con su velocidad medida y su pantalla capturada. Arrancan los 122 y 121 se juegan con
normalidad (Palette: mira su nota).

**Cómo leer la velocidad.** Imágenes por segundo en los diez primeros segundos después de
arrancar el cartucho: su pantalla de título o su primer nivel. 60 es la velocidad completa de
la consola. Jugando, un cartucho puede ir más rápido o más lento que al arrancar: Miko Blade va
a 26 al arrancar y a 17 jugando, Fire a 44 y 30, JKRun a 22 y 12.

| Velocidad | Cartuchos |
|---|---|
| 60 | 85 |
| de 30 a 59 | 21 |
| menos de 30 | 15 |

## Cartuchos lentos

Los 15 cartuchos que van a menos de 30 imágenes por segundo. En TIC-80 el trabajo lo hace el
propio código Lua de cada cartucho; el procesador de la consola (280 MHz) es mucho más lento
que el de un PC, así que lo que a un PC le cuesta poco a ella le cuesta mucho. Lo que hace el
propio núcleo (dibujar sprites y mapas, el sonido) ya es rápido; estos cartuchos gastan el
tiempo en su propio código:

- **3D dibujado por el propio código Lua del cartucho** (pasillos en 3D, paisajes, circuitos):
  LD39, Raycast Racer, Wolf 80, Rayportal, 3D demo (P3D), Grab the Blue Spheres, Beyond the
  Underground, JKRun.
- **Mucho trabajo de Lua en cada imagen** (muchas lecturas del mapa, muchos objetos, efectos):
  Tiny Dungeon, Casino, Labyrinth, Miko Blade, Jimi Can Not Read.
- **Lentos en su pantalla de inicio**, que es donde se midieron: The Greedy Hero, Whitestone
  Survival.

## Fuera de la tarjeta de pruebas

- **No caben en memoria** (se paran con «not enough memory»): Doom80, FPS80, Nibiruman 2080,
  A Spell of Snow (a los dos minutos de juego, más o menos).
- **Probados solo en un PC**, con el límite de memoria de la consola, el 17-12-2026 (antes del
  ahorro de memoria de la v0.2.0, y no se han vuelto a probar): Sonic Mini, Turns of War, Super
  Meat Boy demake, Bad Apple, Shadow over the Twelve Lands y Portal TIC-80 se quedaban sin
  memoria. Komet está escrito en Wren, que el núcleo no ejecuta.

## La lista

| Cartucho | Velocidad | Notas |
|---|---|---|
| 3D demo | 20 | 3D dibujado por su propio código Lua |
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
| Beyond the UnderGround | 19 | 3D dibujado por su propio código Lua |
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
| Casino | 20 | mucho trabajo de Lua en cada imagen; ratón |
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
| Grab the Blue Spheres! | 16 | 3D dibujado por su propio código Lua |
| Grow quickly | 60 |  |
| I wonder if I had a younger sister | 60 |  |
| infinity-1 | 60 |  |
| ISEKI -Treasure hunt adventure- | 60 |  |
| Jab Runner | 45 |  |
| JETPAC | 60 |  |
| Jimi can not read | 27 | mucho trabajo de Lua en cada imagen |
| JKRun! | 22 | 3D dibujado por su propio código Lua |
| knotsnake | 60 |  |
| labyrinth | 23 | mucho trabajo de Lua en cada imagen |
| Last in Space | 60 |  |
| LD39 | 3 | 3D dibujado por su propio código Lua |
| Life of Tree | 60 |  |
| MadPhysicist | 53 |  |
| MainFighter | 60 |  |
| Mario Bros? | 60 |  |
| Master of Blocks 5-X: Devastation | 60 |  |
| Master of Blocks: Horror-Reflex | 60 |  |
| Master of Blocks: The Complete DX | 60 |  |
| mc80 | 60 |  |
| Memo game | 60 |  |
| Miko blade | 26 | mucho trabajo de Lua en cada imagen |
| Minesweeper | 60 |  |
| ModelRenderer | 41 |  |
| Music Demo | 60 |  |
| Nao vire nugget! [ENG] | 50 |  |
| NEWTOTOTONE | 60 |  |
| Oseo | 60 |  |
| PACMAN 80 | 58 | cartucho PRO |
| palette demo | — | B cierra el cartucho (lo hace su propio código) y vuelve a empezar |
| Patato Man | 60 |  |
| pattern | 60 |  |
| Pitchfall | 60 |  |
| potion curse | 30 |  |
| progressbar-80 | 60 |  |
| pslib | 60 |  |
| Racer-Z | 60 |  |
| Raid on Fort knox | 60 |  |
| Raycast Racer | 7 | 3D dibujado por su propio código Lua |
| RayPortal | 20 | 3D dibujado por su propio código Lua |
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
| The Bone Zone | 60 | ratón |
| The Greedy Hero | 4 | lento en su pantalla de inicio |
| The Master of Blocks | 60 |  |
| The Moon Pool | 60 |  |
| The Myths and Legends of Bone Knight | 60 |  |
| The Sky House | 60 |  |
| TIC!osu | 60 |  |
| TIC-80 plataformer template | 60 |  |
| TIC-Sweeper 0.9 | 60 |  |
| Ticris | 60 |  |
| Tiny Dungeon | 10 | mucho trabajo de Lua en cada imagen |
| TiXoNiX | 60 |  |
| Tube | 60 |  |
| Tumithak of the corridors | 60 |  |
| Ultimate tic-tac-toe: New Rules! | 60 |  |
| Warm Wheels | 60 |  |
| WCQ No.6 | 60 |  |
| Whitestone Survival | 6 | lento en su pantalla de inicio |
| Witchem up | 60 |  |
| Wolf-80 | 8 | 3D dibujado por su propio código Lua |
