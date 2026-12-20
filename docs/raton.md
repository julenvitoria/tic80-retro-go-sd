# Cartuchos con ratón

[Volver al README](../README.es.md) · [English](mouse.md)

Algunos cartuchos se juegan con ratón: MineTic, Powder Game, solitarios, buscaminas, clickers.
La consola no tiene ratón, así que la cruceta hace de ratón:

| Game & Watch | Ratón |
|---|---|
| Cruceta | mueve el puntero: un píxel por imagen al principio, hasta cuatro si se mantiene pulsada un momento |
| A | botón izquierdo |
| B | botón derecho |
| GAME, TIME | siguen siendo X e Y de TIC-80 |

El puntero se dibuja encima de la imagen: una flecha, o el puntero propio del cartucho si tiene.

## Cuándo aparece

El menú de pausa (PAUSE/SET) tiene la opción **Mouse**, con tres valores:

- **Auto** (el de serie): el núcleo mira qué lee el cartucho. Cuando pide el ratón y no los
  botones, aparece el puntero; cuando pide los botones y no el ratón, la cruceta vuelve a ser
  la cruceta. Al arrancar sigue lo que el cartucho dice de sí mismo (`-- input: mouse` en su
  código).
- **On**: siempre el puntero, para un cartucho en el que Auto se equivoque.
- **Off**: nunca el puntero.

El valor se guarda para cada cartucho por separado (en `/data/tic80/<cartucho>.cfg`): poner On en
uno no cambia los demás.

## Límites

No hay teclado: un cartucho en el que haya que escribir (un nombre, un campo de texto) no se
puede jugar. Tampoco hay rueda del ratón.
