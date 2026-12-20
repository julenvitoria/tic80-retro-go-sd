# Preparar cartuchos

[Volver al README](../README.es.md) · [English](preparing.md)

El núcleo lee un solo tipo de fichero: un `.tic` escrito por `tic_prep.py`. Los cartuchos vienen
en otros formatos, y la mayoría de los `.tic` de internet guardan su código comprimido, cosa que
el núcleo no lee; así que cada cartucho pasa una vez por `tic_prep.py`, en el PC.

## Qué hace falta

- Python 3.
- `pip install lupa pillow`: lupa compila en el PC el código Lua de cada cartucho (ver más
  abajo); Pillow escribe las carátulas y lee los cartuchos `.png` antiguos. Sin lupa el
  cartucho funciona igual, pero usa más memoria de la consola.
- `tic_prep.py`, del `tic80-tools-vX.Y.Z.zip` de la versión. Para cartuchos de Fennel y
  MoonScript usa el de una copia de este repositorio: necesita los compiladores de esos
  lenguajes, que están en `third_party/`.

## Uso

```
python3 tic_prep.py mijuego.png tetris.lua snake.tic --out-dir SD/roms/tic80
python3 tic_prep.py mijuego.tic --info
```

- Acepta lo que abre el propio TIC-80: `.tic`, cartuchos `.png` y proyectos de texto (`.lua`,
  `.fnl`, `.moon`: el código y después los datos en secciones `-- <TILES>`, como los guarda el
  estudio y como vienen las demos de TIC-80). La salida lleva el nombre de la entrada, con
  `.tic`.
- `--info` no escribe nada: dice qué tiene el cartucho (su lenguaje, sus bancos, su tamaño) y
  por qué la consola podría no ejecutarlo.
- `--text` deja el código como texto en vez de compilarlo: lo que lee el propio TIC-80. El
  núcleo también lo ejecuta, con más memoria.

## Qué hace

- **Compila el código Lua** en el PC (con lupa). Así la consola no necesita ni el analizador de
  Lua ni el texto del código, lo que deja 100 KB y más al juego: algunos cartuchos grandes solo
  caben así. El código compilado se ejecuta desde la flash, sin copiarlo a memoria.
- **Escribe los gráficos, el mapa y el sonido** del cartucho tal como los tiene el motor en
  memoria, y el núcleo los lee desde la flash.
- **Los cartuchos de Fennel y MoonScript** se traducen antes a Lua, con el compilador de cada
  lenguaje y como lo hace TIC-80; después son cartuchos de Lua como los demás. Los otros
  lenguajes (JavaScript, Wren, Python, Squirrel, Janet...) no van en el núcleo: `--info` lo dice.
- **Los cartuchos PRO** (ocho bancos de gráficos, mapa y sonido, y código de más de 64 KB)
  funcionan: sus bancos también se leen desde la flash. Lo que sigue limitando es la memoria
  que use su Lua.
- **Carátulas.** Cuando `--out-dir` es el `roms/tic80` de una tarjeta, la carátula de cada
  cartucho (su propia pantalla) va a `covers/tic80`, a su lado, con 128 píxeles de ancho, para
  el menú. `--covers CARPETA` las pone en otro sitio; `--no-covers` no escribe ninguna.

## Actualizar

Los cartuchos preparados con un `tic_prep.py` antiguo siguen funcionando, pero vuelve a
prepararlos con el último cuando lo digan las notas de la versión: la v0.2.0 llevó el código
compilado a la flash, lo que da más memoria al juego. Se puede volver a pasar por él un `.tic`
que escribió antes. Tus partidas se conservan.
