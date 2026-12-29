# TIC-80 para Game & Watch (Retro-Go SD)

[English](README.md) | **Español**

La consola de fantasía [TIC-80](https://tic80.com) como núcleo para la Game & Watch de Nintendo
con el firmware **Retro-Go SD** de sylverb. Es el propio motor de TIC-80 (dibujo, chip de
sonido, Lua), recortado para caber en la memoria de la consola y comprobado imagen a imagen
contra el original en un PC.

No trae cartuchos: son de sus autores. En tic80.com e itch.io hay miles, la mayoría gratis.

**Contenido:** [Qué hace falta](#qué-hace-falta) · [Instalación](#instalación) ·
[Controles](#controles) · [Guardar partida](#guardar-partida) ·
[Compatibilidad](#compatibilidad) · [Limitaciones conocidas](#limitaciones-conocidas) ·
[Guías](#guías) · [Licencia](#licencia)

## Qué hace falta

- Una Game & Watch (Mario o Zelda) con el **firmware Retro-Go SD v2.0.0-rc1 o posterior**.
  Las versiones anteriores no cargan núcleos desde `/cores/`.
- De la [última versión](https://github.com/julenvitoria/tic80-retro-go-sd/releases/latest):
  `tic80.bin`, y `tic80-tools-vX.Y.Z.zip` para preparar tus cartuchos en el PC.

## Instalación

1. Copia `tic80.bin` en `/cores/` de la SD (al actualizar, sobrescribe el anterior).
2. Prepara cada cartucho en el PC con `tic_prep.py` (va en el zip de herramientas; hace falta
   Python 3 y `pip install lupa pillow`) y pon el `.tic` que escribe en `/roms/tic80/`:

   ```
   python3 tic_prep.py mijuego.png tetris.lua --out-dir SD/roms/tic80
   ```

   ```
   /cores/tic80.bin              <- el núcleo
   /roms/tic80/tetris.tic        <- cada cartucho, ya preparado
   /covers/tic80/tetris.img      <- su carátula (la escribe tic_prep.py)
   /data/tic80/                  <- las partidas de los cartuchos (las escribe el núcleo)
   ```

3. En el menú, los cartuchos están en la pestaña **TIC-80**.

Un cartucho copiado tal como viene de internet puede no abrirse: `tic_prep.py` lo convierte a lo
que lee el núcleo y compila su código, lo que deja mucha más memoria al juego. Formatos,
lenguajes, cartuchos PRO y carátulas: [docs/preparar.md](docs/preparar.md).

## Controles

| Game & Watch | TIC-80 |
|---|---|
| Cruceta | Cruceta |
| A, B | A, B |
| GAME, TIME (y START, SELECT en la consola de Zelda) | X, Y |
| PAUSE/SET | Menú de Retro-Go |

Los cartuchos que se juegan con ratón tienen un puntero que se mueve con la cruceta: A es el
botón izquierdo y B el derecho. Aparece solo; la opción **Mouse** del menú de pausa lo fuerza a
encendido o apagado. Detalles: [docs/raton.md](docs/raton.md).

## Guardar partida

Lo que guarda cada cartucho (su memoria persistente) se queda en `/data/tic80/` y se conserva
al apagar. Los estados de guardado de Retro-Go (guardar en cualquier momento desde el menú de
pausa) aún no funcionan.

## Compatibilidad

Probado en la consola, cartucho a cartucho: de los 122 cartuchos de nuestra tarjeta de pruebas
arrancan todos y 121 se juegan con normalidad. Las velocidades se midieron con la v0.2.1; con la
v0.2.2, la versión actual, van igual:

| Velocidad | Cartuchos |
|---|---|
| 60 imágenes por segundo (velocidad completa) | 85 |
| de 30 a 59 | 21 |
| menos de 30 | 15 |

La lista completa, con la velocidad de cada uno: [docs/cartuchos.md](docs/cartuchos.md).

## Limitaciones conocidas

- **Cartuchos lentos.** 15 cartuchos van a menos de 30 imágenes por segundo. La mayoría son
  juegos en 3D (pasillos, paisajes, circuitos) cuyo propio código Lua hace las cuentas del
  dibujo. El procesador de la consola es mucho más lento que el de un PC, y todo el coste está
  en ese código. Cuáles son y por qué:
  [docs/cartuchos.md](docs/cartuchos.md#cartuchos-lentos).
- **Cartuchos que no caben en memoria.** El juego tiene unos 700 KB. Doom80, FPS80, Nibiruman
  2080 y A Spell of Snow necesitan más y se paran con «not enough memory» (A Spell of Snow a
  los dos minutos, más o menos).
- **Palette** se cierra al pulsar B: lo hace su propio código, y en la consola el cartucho
  vuelve a empezar.
- **Solo cartuchos de Lua**, y de Fennel y MoonScript (`tic_prep.py` los traduce a Lua).
  JavaScript, Wren, Python y los demás no cabrían junto a Lua.
- **Sin teclado ni estudio**: los cartuchos en los que hay que escribir no se pueden jugar.
  `fft()` y `vqt()` leen silencio.
- **Sin estados de guardado** por ahora (ver [Guardar partida](#guardar-partida)).

¿Has encontrado un fallo? Abre un issue en GitHub con el nombre del cartucho, de dónde lo has
sacado y una foto.

## Guías

| Página | Qué trae |
|---|---|
| [Preparar cartuchos](docs/preparar.md) | `tic_prep.py`, formatos, lenguajes, cartuchos PRO, carátulas |
| [Cartuchos con ratón](docs/raton.md) | El puntero, cuándo aparece, la opción **Mouse** |
| [Cartuchos probados](docs/cartuchos.md) | La lista completa con la velocidad de cada uno, y los lentos |
| [Detalles técnicos y compilación](docs/tecnico.md) | Memoria, imagen, sonido, cómo se compila y se prueba |

## Licencia

GPL v2, como Retro-Go ([COPYING](COPYING)). TIC-80 y Lua son MIT, blip-buf LGPL 2.1, TLSF BSD:
sus licencias están en `third_party/`.
