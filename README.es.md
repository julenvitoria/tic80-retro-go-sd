# TIC-80 para la Game & Watch (retro-go SD)

*[Read in English](README.md)*

La consola de fantasía [TIC-80](https://tic80.com) como núcleo externo del
firmware **retro-go SD**. Es el propio motor de TIC-80 (dibujo, chip de
sonido, API de Lua), recortado para caber en la memoria de la consola y
comprobado fotograma a fotograma contra el original en el PC.

- **Cartuchos de Lua, y de Fennel y MoonScript**: `tools/tic_prep.py`
  traduce esos dos a Lua en el PC, con sus propios compiladores, y la
  consola los ejecuta como Lua. Los demás lenguajes (JavaScript, Wren,
  Python...) no van incluidos: no cabrían junto a Lua.
- **También cartuchos PRO**: sus ocho bancos se leen desde la flash, tal
  como los escribe `tools/tic_prep.py`, y el código de más de 64 KB cabe una
  vez compilado. Lo que sigue limitando es la memoria que use su Lua.
- No trae juegos: los cartuchos son de sus autores. Las demos del propio
  TIC-80 están en [tests/carts](tests/carts).

**Estado:** funciona en la consola (una Game & Watch de Zelda): de 123
cartuchos probados en ella el 18-12-2026 van 121, 78 a 60 f/s, 28 entre 30 y
59 y 15 por debajo de 30. Palette se reinicia sola; algunos cartuchos grandes
se quedan sin memoria.

## En la tarjeta SD

Hace falta el firmware retro-go SD v2.0.0-rc1 o posterior.

```
/cores/tic80.bin              <- el núcleo
/roms/tic80/tetris.tic        <- cada cartucho, como .tic
```

En el menú de retro-go aparece como la pestaña **TIC-80**.

## Preparar cartuchos

Los cartuchos vienen como `.tic`, `.png` o proyectos de texto (`.lua`);
tic80.com e itch.io tienen miles, la mayoría gratis. El núcleo lee un `.tic`
simple; [`tools/tic_prep.py`](tools/tic_prep.py) (Python 3 y `pip install
lupa`) lo hace a partir de cualquiera de ellos:

```
python3 tools/tic_prep.py mijuego.png tetris.lua --out-dir sd/roms/tic80
python3 tools/tic_prep.py mijuego.tic --info     # qué tiene, y qué no puede ejecutar el núcleo
```

Con lupa compila el código Lua en el PC: la consola ya no necesita ni el
compilador de Lua ni el código fuente, y le quedan 100 KB o más al juego --
los cartuchos grandes solo caben así; y el propio código compilado se
ejecuta donde lo tiene la flash, sin copiarlo a memoria. Los gráficos, el
mapa y los sonidos
del cartucho se guardan tal como los tiene el motor en memoria, y se leen de
la flash. Y si `--out-dir` es el `roms/tic80` de una tarjeta, la portada de
cada cartucho va a `covers/tic80` para el menú.
[docs/cartuchos.md](docs/cartuchos.md): los 30 cartuchos más jugados de
tic80.com, probados.

## Controles

| Game & Watch | TIC-80 |
|---|---|
| Cruceta | Cruceta |
| A, B | A (Z), B (X) |
| GAME, TIME (y START, SELECT en la consola de Zelda) | X (A), Y (S) |
| PAUSE/SET | el menú de retro-go |

Un cartucho que se juega con ratón tiene un puntero: la cruceta lo mueve
(más rápido cuanto más rato se mantiene), A es el botón izquierdo y B el
derecho. Aparece solo cuando el cartucho pide el ratón y no los botones (o
dice `-- input: mouse`), y se va cuando pide los botones y no el ratón;
**Mouse** en el menú de pausa lo fuerza a sí o a no (se guarda para ese cartucho).

## Con qué puede contar un cartucho

- **Imagen:** 240x136 escalada a 320x181, con el color del borde arriba y
  abajo.
- **Sonido:** los cuatro canales a 44100 Hz, en mono.
- **Partidas:** la memoria persistente del cartucho (`pmem`) se guarda en
  `/data/tic80/<cartucho>.pmem`. Los save states de retro-go aún no están.
- **Memoria:** unos 715 KB (lo que deja libre el firmware varía un poco) para el motor (135 KB de ellos) y los datos de Lua del
  cartucho; los valores de Lua ocupan 12 bytes, no los 16 del ARM, y su
  recolector de basura trabaja más deprisa cuando el montón va justo. La
  mayoría caben; uno que guarde más datos se para con "not enough memory" (le
  pasa a la demo grande `quest` de TIC-80, de 1,2 MB). De los 30 más
  jugados de tic80.com van 22 y 7 se quedan sin memoria
  ([docs/cartuchos.md](docs/cartuchos.md)).
- No hay: teclado (el ratón es el puntero de la cruceta), el editor,
  `fft()`/`vqt()` (leen silencio).

## Compilar

```
make            # build/ticrun: el motor en el PC, sin ventana
make test       # el motor contra el original, fotograma a fotograma, y printf
make -C port    # port/tic80.bin, con el compilador de Arm (GCC_PATH=...)
```

- [`third_party/`](third_party): el motor de TIC-80, Lua 5.3 y blip-buf tal
  como vienen ([`tools/vendor_tic80.py`](tools/vendor_tic80.py)), más
  [`patches/tic80-console.patch`](patches/tic80-console.patch): cada ahorro
  de memoria tras un define que por defecto está apagado.
- [`src/`](src): lo que comparten las dos versiones -- `snprintf` (la
  biblioteca de C de la consola no escribe ni `%lld` ni decimales), los
  números aleatorios de Lua, funciones vacías.
- [`port/`](port): la parte de la consola -- pantalla, sonido, botones, la
  memoria.
- [`host/ticrun.c`](host/ticrun.c): el ejecutor de PC (huellas de cada
  fotograma, imágenes PPM, WAV, un límite de memoria como el de la consola).

## Licencia

GPL v2, como retro-go ([COPYING](COPYING)). TIC-80 y Lua son MIT, blip-buf
LGPL 2.1 y TLSF BSD: sus licencias están en `third_party/`.
