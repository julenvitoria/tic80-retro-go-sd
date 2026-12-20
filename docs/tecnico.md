# Detalles técnicos y compilación

[Volver al README](../README.es.md) · [English](technical.md)

## Con qué cuenta un cartucho

- **Imagen:** los 240x136 de TIC-80 escalados a 320x181, con el color del borde arriba y abajo.
- **Sonido:** los cuatro canales a 44100 Hz, mono.
- **Partidas:** la memoria persistente del cartucho (`pmem`) en `/data/tic80/<cartucho>.pmem`.
  Los estados de guardado de Retro-Go aún no funcionan.
- **Memoria:** unos 715 KB (lo que deja libre el firmware varía un poco) para el motor (135 KB
  de ellos) y los datos Lua del cartucho. Los valores de Lua ocupan 12 bytes, no los 16 de
  siempre en ARM, y su recolector de basura trabaja más cuando queda poca memoria. Un cartucho
  que guarde más datos se para con «not enough memory» (le pasa a la gran demo `quest` de
  TIC-80, de 1,2 MB).
- **No disponible:** el teclado (el ratón es el puntero de la cruceta), el estudio, `fft()` y
  `vqt()` (leen silencio), otros lenguajes que no sean Lua, Fennel y MoonScript.

## Cómo está hecho

Es el propio motor de TIC-80 (dibujo, chip de sonido, API de Lua), no una reescritura: el mismo
código C, con Lua 5.3 y blip-buf, compilado para la consola. Lo que cambia es cómo usa la
memoria, para caber en la de la consola, y algunas partes muy usadas hechas más rápidas; cada
cambio va detrás de un define apagado de serie, así que las mismas fuentes compilan el motor
original en un PC.

- [`third_party/`](../third_party): el motor de TIC-80, Lua 5.3 y blip-buf tal como los tiene
  el original ([`tools/vendor_tic80.py`](../tools/vendor_tic80.py), cuya documentación explica
  cada define), más [`patches/tic80-console.patch`](../patches/tic80-console.patch): los
  cambios, en un solo fichero.
- [`src/`](../src): lo que comparten las dos compilaciones -- `snprintf` (la biblioteca de C de
  la consola no escribe `%lld` ni decimales), los números aleatorios de Lua, funciones vacías.
- [`port/`](../port): la parte de la consola -- pantalla, sonido, botones, ratón, la memoria.
- [`host/ticrun.c`](../host/ticrun.c): el ejecutor del PC (huellas de cada imagen, imágenes PPM,
  WAV, una memoria limitada como la de la consola).
- [`tools/tic_prep.py`](../tools/tic_prep.py): prepara los cartuchos ([preparar.md](preparar.md)).
- [`tests/carts`](../tests/carts): las demos del propio TIC-80.

## Compilar

```
make            # build/ticrun: el motor en el PC, sin ventana
make test       # el motor contra el original, imagen a imagen, y printf
make -C port    # port/tic80.bin, con la toolchain de Arm (GCC_PATH=...)
```

Compila el núcleo de la consola con la Arm GNU Toolchain 15.2: un núcleo compilado con GCC
10.2 se cuelga en la consola. GitHub Actions compila cada subida; una etiqueta `v*` crea un
borrador de versión con `tic80.bin` y el zip de herramientas.

## Cómo se prueba

- **En el PC:** `make test` pasa las demos de TIC-80 por este motor y por el original y compara
  cada imagen. Un cambio en el dibujo se prueba además en unos 110 cartuchos, 900 imágenes cada
  uno, con las mismas pulsaciones, comparando cada imagen con la compilación anterior.
- **En gwemu** (un emulador de la Game & Watch): el núcleo arranca un cartucho y lo dibuja.
- **En la consola:** cada versión se prueba con los 122 cartuchos de la tarjeta de pruebas, uno
  a uno, midiendo su velocidad ([cartuchos.md](cartuchos.md)).
