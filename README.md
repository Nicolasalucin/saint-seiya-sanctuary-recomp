# Saint Seiya: The Sanctuary — port nativo para PC (v0.6.0, versión preliminar, Windows x64)

> **Avance de la decompilación a C++20:** [saint-seiya-sanctuary-decomp](https://github.com/Nicolasalucin/saint-seiya-sanctuary-decomp)

Recompilación estática de la versión europea (PAL) de *Saint Seiya: The Sanctuary* (PlayStation 2, `SLES-53201`) a un programa nativo
de Windows, construida sobre [`ps2-native-recomp`](https://github.com/exoteric33/ps2-native-recomp).

Código fuente y descargas: <https://github.com/Nicolasalucin/saint-seiya-sanctuary-recomp>

**Es una versión preliminar: falta bastante.** Ver el [roadmap](#roadmap).

## Aviso legal

- Este repositorio y sus paquetes **no incluyen ni distribuyen el juego**: ni la imagen del disco, ni su ejecutable, ni módulos, texturas,
  audio, video o capturas.
- **Tampoco se distribuye el programa que corre el juego (`ps2run.exe`)**: contiene el código del juego traducido a tu procesador. Se
  genera en tu PC, a partir de tu propia copia original, y no se debe compartir.
- Necesitás tu propio disco original y la imagen que saques de él.
- *Saint Seiya: The Sanctuary* pertenece a sus titulares. Este proyecto no está afiliado a ellos ni respaldado por ellos.

## La imagen que hace falta

| Dato | Valor |
|---|---|
| Versión | Europa (En, Fr, De, Es, It), `SLES-53201` |
| Tamaño | 1 743 847 424 bytes |
| CRC32 de la imagen | `fbd339fb` |
| SHA-1 de la imagen | `919baf4e53ed2838181d1ee9de88be9ef51ee8e7` |
| CRC del juego que muestra PCSX2 | `BE2213F9` |

Los valores de referencia están en `config/reference.json`. Otras versiones del juego no sirven.

## Requisitos

- Windows 10 u 11 de 64 bits y un procesador con SSE4.2. Si tu procesador tiene AVX2, la compilación lo usa sola (probado así; la
  compilación en una PC sin AVX2 no se probó).
- Cuatro herramientas, que podés instalar con `winget` desde PowerShell (después cerrá y abrí la terminal y el launcher):

  ```powershell
  winget install --id Git.Git
  winget install --id Python.Python.3.13
  winget install --id Kitware.CMake
  winget install --id Ninja-build.Ninja
  winget install --id MartinStorsjo.LLVM-MinGW.UCRT
  ```

  Son Git para Windows (trae Git Bash), Python 3, CMake, Ninja y llvm-mingw (`clang++`). No se probó una instalación en una PC limpia.
  El script `tools/setup/install-deps-windows.ps1` es para desarrollo: **no instala llvm-mingw ni Python**.
- Conexión a internet para la primera preparación (se descargan `ps2-native-recomp` y sus bibliotecas).
- Al menos 5 GB libres (la carpeta de trabajo ocupa unos 2 GB, más una copia de tu imagen si está en otra unidad) y paciencia: la
  primera preparación tardó unos 19 minutos en la PC de pruebas.

La preparación solo se probó en la PC de desarrollo (i7-7500U, GeForce 940MX, Windows 10).

## Cómo jugar con el launcher

1. Descomprimí el paquete en una carpeta de ruta corta y con permisos de escritura (por ejemplo `D:\SaintSeiya`).
2. Abrí `launcher.exe`.
3. Pestaña **Jugar**: elegí tu imagen `.iso`, verificala y extraé el ejecutable.
4. Pestaña **Preparación**: «Preparar el juego». El launcher descarga el runtime, aplica los parches, traduce el ejecutable de tu disco y
   compila `ps2run.exe` en tu PC. La carpeta de trabajo por defecto es `C:\ss-port\ps2-native-recomp`. Si ahí quedó la de una versión
   anterior, la preparación se detiene y lo avisa: elegí otra carpeta o renombrá esa.
5. Pestaña **Jugar**: elegí un perfil y las opciones, y lanzá el juego.

### Español Latino (v0.6)

El botón «Crear archivos de Latino» del launcher agrega una cuarta opción **Latino** a la pantalla de idiomas, armada en tu PC desde tu
imagen. Cambia textos en español (sin una planilla propia, solo «Atenea» por «Athena»). **No es un doblaje**: las voces no cambian.
Detalles en [`docs/formats/latino.md`](docs/formats/latino.md).

### Voces (francés o japonés)

El disco europeo trae las voces en francés y en **japonés**; en la prueba (memory card nueva, textos en inglés) venían en **francés**.
Para quitar las voces en francés, dentro del juego: `Options -> Sound -> Voice Selection -> Japanese`. No comprobamos todavía si la
elección queda guardada al volver a abrir el juego (guardá la partida desde **Options → Save/Load**).
**El disco original no trae doblaje oficial en español.**

### Voces y música propias (`--custom-audio`)

Podés reemplazar audios del juego por archivos tuyos, por ejemplo un doblaje casero en español latino o tu propia música. La ISO no se
modifica y este proyecto no distribuye ningún audio.

1. Sacá la lista de audios de **tu** disco (necesita Python): `python tools/re/audio_map.py --iso <tu-imagen.iso>`. Escribe
   `build/audio_map.csv` con el número (`id`), el idioma según la carpeta, canales, duración y ruta de cada audio.
2. Poné tus archivos en una carpeta `audio` junto a la memory card, con el **id como nombre**: `3312.wav`, `61.ogg` (también `.adx`).
3. En el launcher marcá «Audio propio» (o `ps2run ... --custom-audio <carpeta>`).

Lo que no tenga archivo suena como en el disco. Los `.wav` y `.ogg` se convierten al arrancar a los canales y la frecuencia del
original. La voz francesa y la japonesa de una misma escena tienen id distintos: reemplazá la del idioma que tengas elegido en el juego. Detalles y
límites en [`docs/OPCIONES-DE-JUEGO.md`](docs/OPCIONES-DE-JUEGO.md).

### Controles

La pestaña **Controles** reasigna el teclado (se guarda en `keys.ini`, junto a la memory card) y el mando (formato de SDL). Los mandos
físicos se probaron poco: contá con tener que ajustar la asignación.

### Opciones principales

| Opción | Qué hace |
|---|---|
| Modo `normal` | Imagen idéntica bit a bit a la referencia del port. Es el valor por defecto. |
| Modo `fast` | Perfil rápido: **no es exacto** (texturas sin mipmaps ni filtro, entre otras cosas). |
| Audio HD | Mezcla en coma flotante con mejor interpolación y limitador. No es idéntico a la PS2. |
| Pantalla ancha 16:9 | El propio juego dibuja en ancho. |
| Resolución interna 2x–4x | Para GPU potentes; ver limitaciones. |
| Volcar / cargar texturas | `--dump-textures` y `--load-textures`: guarda las texturas como PNG y carga las que edites (2x, 4x u 8x). Se pueden agrandar con herramientas como Upscayl o chaiNNer (no probadas con este port). No sirven los packs de PCSX2. |
| FPS suavizados (`--smooth-fps`) | Con `--fps 60` o más, el juego, los QTE y el audio siguen a la velocidad original (50 fotogramas por segundo en PAL). Sin esta opción, esos topes **aceleran el juego**; el launcher la marca solo al elegirlos. No agrega cuadros en pantalla. |
| Contador de FPS | El launcher lo trae encendido; se dibuja encima de la imagen. |

En un monitor de 120 Hz o más se puede intentar combinar `--smooth-fps` con la generación de cuadros de una herramienta externa (por
ejemplo *Lossless Scaling*). Es software de terceros y **no lo probamos**.

Guía completa: [`docs/OPCIONES-DE-JUEGO.md`](docs/OPCIONES-DE-JUEGO.md).

## Equipos de gama baja / Intel HD

La casilla «Partículas livianas» (`--light-particles`) viene apagada y no es exacta. En tandas con muchas partículas translúcidas sueltas (el polvo de una ruptura, y también la transición previa a la pelea) dibuja una de
cada dos. La mejora es chica. Medido solo en una i7-7500U, en ventana y con entrada automática, en el mapa de Tauro: una ruptura de pilar pasó
de 31 a 34 cuadros por segundo en la GeForce 940MX (dos corridas) y de 12,5 a 14 en la Intel HD 620 (una corrida); en otra ruptura no mejoró.
En la HD 620 los menús 3D siguen en unos 17. Detalle en [docs/OPCIONES-DE-JUEGO.md](docs/OPCIONES-DE-JUEGO.md).

## Alcance y limitaciones de la v0.6.0

- **Las pruebas manuales de la 0.6 (`docs/PRUEBAS-MANUALES.md`) todavía no se hicieron**: es una versión preliminar.

- Solo **Windows x64**.
- Probado casi siempre con entrada automática (guiones). Hay muy poco juego de una persona registrado (dos corridas, unos 15 minutos en total). No está probado el
  juego completo.
- La preparación se probó desde el paquete descomprimido ejecutando su script; el botón «Preparar el juego» de ese paquete no se pulsó.
  Guardar partida desde el launcher no se probó a mano.
- El registro del juego muestra `Ssd-IOP: Function error -19`, de causa desconocida. El audio y las voces no se compararon con la consola.
- **Resolución interna 2x y 3x:** en la GeForce 940MX de pruebas se perdió el dispositivo gráfico durante las peleas y la imagen quedó
  negra. La causa no se investigó y no se probó en otra GPU. 4x tampoco está probado en una pelea.
- **Bajones en la PC de pruebas** (también a velocidad nativa): al romperse un pilar, unos 27–35 f/s; menús 3D y selección de personaje,
  unos 35–42; título, unos 36–38. Al romperse el pilar hay además cuadros sueltos de hasta unos 100 ms. En el tramo de pelea medido antes del
  pilar el juego va a 50 fotogramas por segundo, aunque en pantalla cambia la imagen menos veces (unas 32 de media).
  **Con una placa de entrada como la 940MX**, si al romperse un pilar con mucho polvo bajan los cuadros, probá el modo `fast`: mejora
  la fluidez a cambio de menor precisión visual. Medido solo en la 940MX, con entrada automática en Tauro y una corrida: el peor tramo
  pasó de 31 a 39 cuadros por segundo (no llega a 50). En otras placas no se midió.
- `--smooth-fps` en pantallas de más de 60 Hz no se pudo medir.
- La comparación con PCSX2 es parcial.
- **Linux, macOS y Android: todavía no hay versión.** Hoy solo existe la de Windows x64.

## Roadmap

El orden puede cambiar y no hay fechas comprometidas.

**Hecho (v0.5.0)**
- [x] El juego corre en Windows x64 desde tu propia copia, con launcher y preparación desde la ISO.
- [x] Modo `normal` comparado bit a bit contra la referencia del propio port, y modo `fast`.
- [x] Audio HD, 16:9, remapeo de controles, volcado y carga de texturas, `--smooth-fps`.

**Antes de una 1.0: estabilidad en Windows**
- [ ] Probar el juego completo con personas, no solo con entrada automática.
- [ ] Probar la preparación en una PC limpia y en otros equipos.
- [ ] Mejorar los bajones al romperse un pilar, en menús 3D y en la selección de personaje.
- [ ] Investigar la pérdida del dispositivo gráfico con resolución interna 2x y 3x.
- [ ] Probar mandos físicos y el guardado de partidas.
- [ ] Ampliar la comparación con PCSX2 (imagen, audio y voces) y revisar el aviso `Ssd-IOP: Function error -19`.
- [x] La compilación automática de GitHub (CI: launcher y pruebas, sin datos del juego) pasa.

**Después**
- [ ] Soporte de la versión NTSC a 60 Hz.
- [x] Voces y música propias (`--custom-audio`).
- [x] Opción de idioma «Latino» (textos).
- [ ] Linux.
- [ ] macOS.
- [ ] Android.
- [ ] Juego en línea (al final).

## Código fuente, compilar y probar (desarrollo)

El paquete incluye el código fuente del launcher (`launcher/`, `scripts/build-windows.ps1`, `tools/launcher/fetch_imgui.py`) y los parches
del runtime. El proyecto completo, con pruebas, `docs/STATUS.md` y los hallazgos de ingeniería inversa (`docs/re/FINDINGS.md`), está en el
repositorio <https://github.com/Nicolasalucin/saint-seiya-sanctuary-recomp>. En el repositorio (el script de compilación
corre las pruebas, que no van en el paquete; desde el paquete agregá `-SkipPython`):

```powershell
python tools/launcher/fetch_imgui.py
powershell -ExecutionPolicy Bypass -File scripts/build-windows.ps1 -Sdl2 <carpeta de SDL2>
python -m unittest discover -s tests -p "test_*.py"
```

## Licencias

- Este repositorio: **GPL-3.0** (ver `LICENSE` y `NOTICE`).
- Base del runtime: **`ps2-native-recomp`**, licencia **MIT** (exoteric33; copyright original de Samir Nuri). Los parches de
  `patches/` se aplican sobre ese proyecto.
- El launcher usa **Dear ImGui** (MIT) y **SDL2** (zlib), y el paquete lleva `libc++`/`libunwind` (LLVM) y el runtime MinGW-w64. Los
  textos de esas licencias van en `THIRD-PARTY-LICENSES.txt` del paquete. Créditos en `docs/CONTRIBUTORS.md`.

---

## English summary

Native Windows x64 port of the European (PAL) release of *Saint Seiya: The Sanctuary* (PS2, `SLES-53201`) by static recompilation, built on
`ps2-native-recomp` (MIT). **No game files are included or distributed.** The game executable (`ps2run.exe`) is not shipped either, because
it contains translated game code: the launcher builds it on your own machine from your own disc image (PCSX2 CRC `BE2213F9`). Features: a
graphical launcher (setup from ISO, keyboard and gamepad remapping), a `normal` mode that is bit-exact against this port's own reference captures (comparison with PCSX2 is only partial) and a non-exact `fast` mode, HD audio,
16:9, texture dump/replacement, custom audio, an optional Latin American Spanish text option, and `--smooth-fps`, which keeps gameplay and audio at original speed with frame caps of 60 or higher
(it does not add displayed frames). v0.6.0 is a preliminary release: Windows only (no Linux, macOS or Android builds yet) and lightly tested; known slowdowns on low-end GPUs. See the roadmap above. Licensed under GPL-3.0.
The documentation is written in Spanish.
