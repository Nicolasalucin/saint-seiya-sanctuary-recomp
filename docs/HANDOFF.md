# Traspaso: el estado ahora mismo

**Fases 8 y 9 (2026-12-08):**
- Lote (F-0133, commit `9aed45f`): 819 automaticas (678 limpias) + 75 a mano. Comparador 894/0. Puertas con todas encendidas: combate 450/450, ciclos EE Shun `53084172997` / Hyoga `53084172376`, VU1 Shun `11169551` / Hyoga `13496502`; menu OK. Abierto: Shun con PS2_FORCE_YIELD 260/450.
- Rendimiento Shun 5601-7000: 93 f/s con las 819 contra 96 solo con enganches a mano. El binario con enganches automaticos APAGADOS da 35 f/s: no usarlo de base.
- 43 parches en `patches/ps2-native-recomp/SERIES`, todos activos, ninguno comentado.
- Fase 9: paquete `D:/SaintSeiya-TheSanctuary-PC-v0.6.0-win64.zip` (se esta probando desde cero). Falta: renombrar el repo a `saint-seiya-sanctuary-recomp`, publicar rama `public` (identidad noreply, sin force), release v0.6.0 preliminar, repo `saint-seiya-sanctuary-decomp` (`tools/release/public_tree.py decomp <carpeta>`).
- Nunca publicar `overrides_auto.inc` ni la historia de `main`/`agents/runner`.

**Fase 7, primer lote (2026-12-08; F-0130):** 75 escritas a mano + 133 automáticas (pasaje mecánico, no limpio). Triaje 3455/1408/4922/1001; traza: 2644 funciones en la pelea; quedan 1774-150 = 1624 candidatas sin intentar. Verificado: comparador 208/0, combate 450/450 apagado, encendido y yield, menú OK. Binario de prueba en `D:/ss-p111/rt`. Próximo: soportar los saltos de las 17 rechazadas o seguir con `python tools/re/batch_recomp.py --count N`. Sin push; 43 parches activos, ninguno comentado.

**Fase 6 (2026-12-08) (cerrada y commiteada, sin push):** idiomas 41/41; 75 de 10786 escritas; Lote 3 F-0129 (solo 315100 y 315240 corren en el juego); libc/libgcc F-0128; puerta de menú `tools/run/menu-gate.sh` exige capturas y ciclos (F-0127). Comparador 75/0, 393/393; combate 450/450 on y yield. Siguiente fase: la define el usuario; sugerido elegir el próximo lote por traza (funciones que sí se ejecuten).

## Fase 5 (2026-12-08)
- Bloque 1 cerrado (`6e4f3b6`): launcher con «Latino»; instalación limpia `D:/ss-p5/rt` (puerta 450/450 apagado y encendido, ciclos y capturas de siempre); `launcher.ini` del usuario apunta ahí, copia en `saves/launcher.ini.antes-latino`; archivos en `saves/latino`; F-0122.
- Bloque 2: libc/libm (F-0123) y 19 funciones en C++ limpio (F-0124): 47 escritas, idiomas 31/41 (faltan 353AD0, 353E70, 354530, 354740, 354C10, 3553A0, 355C80, 356880, 356B40, 356F10). Comparador 47/0.
- 43 parches activos, ninguno comentado. Sin `git push`.

> Lo reescribo (no lo acumulo) en cada hito. Si retomás en una sesión nueva, leé esto primero y después `docs/STATUS.md`.
> El hook `checkpoint.py` agrega aparte `.claude/checkpoint.auto.md` con hechos objetivos (commits, procesos, logs).

**Fase 4 (2026-12-07):** «Latino» hecho: `ps2run --latino <carpeta de tools/latino/build.py>` (parche #43 `latino.patch`; formato en `docs/formats/latino.md`; F-0119). 28 funciones escritas (lote 1 en F-0120: 11 de sus 13 no se ejecutan en las corridas de prueba, solo pasaron el comparador). Bibliotecas en `docs/re/LIBRARIES.csv` (F-0121). Árbol de prueba `D:/ss-p111/rt`. **Disco D: casi lleno**: mirar `df -h /d` antes de cada puerta.
**Fase 2 de reemplazos CERRADA (2026-12-07):** `SERIES` = 42 parches (`custom-scn.patch` nuevo). Verificado (binario del clon limpio de la Fase 1, con `custom-scn.patch` y el `overrides.cpp` nuevo aplicados encima y recompilado; no se preparó otra vez desde cero): apagado, encendido y con `PS2_FORCE_YIELD=1`, Hyoga y Shun 450/450, ciclos 53084172376 / 53084172997, VU1 13496502 / 11169551; encendido, se reanuda sin forzar en 1 punto de retorno (forzado, en los 3; el aviso sale una vez por punto). `--custom-scn` con los 23 textos: `23 entries replaced`, 9000 fotogramas, sin mirar la imagen. Comparador 14/0. C++ limpio: corrutina en `src/overrides/overrides.cpp`; cada retorno va en `config/overrides.txt`; no tocar s0-s7. Siguiente: Fase 3 (solo análisis y plan de 355780/355C80, «Latino»).
**Fase 1 de reemplazos CERRADA (2026-12-07; verifier aprobado, commiteado):** `SERIES` = 41 parches (nuevo `function-overrides.patch`). 54 enganches, 14 reescritas y probadas (`PS2_OVERRIDES=1`); clon limpio 450/450. Herramientas: `tools/re/{progress,override_check,skeleton}.py`. Entonces seguía: Fase 2, cambio de hilo en C++ limpio; Fase 3, solo análisis de 355780/355C80. No tocar la pantalla de idiomas todavía. 
**ThrottleStop activado (2026-12-07, aviso del usuario):** las cifras de rendimiento anteriores (f/s, tiempos de cuadro) ya no sirven de referencia; volver a medir la base antes de comparar. La exactitud (capturas, ciclos, VU1) no depende de la velocidad.
**Reemplazo de funciones (2026-12-07; antecedente: hoy está en SERIES, ver Fase 1):** el usuario decidió decompilar a C++ por tandas y publicar ese código (riesgo informado: Bandai bajó un recomp de Tekken 6). Mecanismo probado en la copia `C:/ss-exp/override-work` (parche `function-overrides.patch` ahí): `eerecomp --overrides <archivo>` + `runtime/src/overrides.cpp`, apagado salvo `PS2_OVERRIDES=1`. Sin la opción el código EE generado es idéntico; Shun 450/450 contra `sfX`, ciclos 53084172997, VU1 11169551, apagado y encendido (reemplazo de `FUN_002b5720`, llamado 1 vez). Hyoga sin correr. Límite: el reemplazo engancha la etiqueta de entrada, así que no sirve tal cual si la función salta a su propia entrada. Código decompilado aparte en `Desktop/saint-seiya-decomp` (sin git). Siguiente: integrar a SERIES (verifier antes) y seguir con la pantalla de idiomas para «Latino».
**Tamaño de los menús (2026-12-07; script suelto, no versionado):** tabla de desenrollado del ELF (ternas función/instrucciones/dato, desde ~0x4DA000) = 5488 funciones con tamaño (media). Destinos de `jal` + punteros: 9339. Pantalla de idiomas, rango 0x353000-0x357000: 41 funciones (`tools/re/progress.py`); menús de inicio, rango 0x350000-0x363000: 185 funciones, 291 KB (límites del rango elegidos a ojo: confianza baja). 159 vtables con la forma de pantalla/tarea, 112 con actualización propia (incluye cosas que no son menús).
**Ahora (2026-12-04; leer esto primero):** candidata final: F-0109 arreglado (sin probar a mano en la ventana; sin preparación completa desde este paquete), `D:/ss-candidata.zip` regenerado (sin `ps2run`), 8 clips latinos en `saves/audio`; el usuario corre `docs/PRUEBAS-MANUALES.md`. Antes, `--light-particles` cerrado (F-0110, commit `f13582c`): ganancia chica (940MX pilar 31→34, Intel 12,5→14, segunda ruptura de Tauro sin cambio). `SERIES` = **40 parches, todos activos** (nuevo `light-particles.patch`; base `C:/ss-exp/patchbase/light_pre`; clon limpio = árbol). Puerta apagada 450/450 Hyoga y Shun, ciclos 53084172376 / 53084172997, VU1 13496502 / 11169551. Cuello de botella: raster de la GPU (940MX; HD 620 mucho peor). Pendiente del usuario: `docs/PRUEBAS-MANUALES.md`. Audio latino propio: suena (confirmado por el usuario en la grabación `D:/ss-tmp/audver/escena_grabada_del_juego.wav`); sus 31 clips son de `comic/main/10` en adelante. Sin push.
**Idioma «Latino», investigación en curso (2026-12-07; pedido del usuario: 6.ª bandera mexicana en la pantalla de inicio, ranura propia sin pisar francés ni japonés).** Solo lectura; sin cambios de runtime. La pantalla de inicio tiene 5 banderas (captura). `TITLE\SELECTLANGUAGE.TPL` = id AFS 8288 (posición en la lista de rutas del ELF). `FUN_00357ec0` la precarga junto con `OPTION.TPL` (8286): parece el menú principal, NO la pantalla de banderas (media-baja). `FUN_002cb760` usa 0x2060 por coincidencia (CRI `adxt_Create`). `FUN_00355c80` pide 0x2061 pero se lee la entrada 8288 (F-0116; 29 sprites). Salida en `C:/ss-exp/decomp_lang`. **Falta:** el código de la pantalla de banderas, la variable de idioma y cómo se eligen las voces `fr/`. Siguiente: buscar en RAM (volcados con cada idioma elegido) la variable y seguir sus lectores. Los 32 clips del usuario usan ids japoneses.
**Latino, investigación RESUELTA (2026-12-07; reemplaza el «Falta» del bloque anterior; sin verifier, sin pasar aún a FINDINGS).** Idioma = u16 en `0x4EE0D0` (UK 2, IT 3, DE 4, FR 5, SP 6; medido con 5 corridas y volcados, `D:/ss-captures/lang`; confianza alta). Voz = u16 en `0x4EE0CC` (por defecto 1; 1 = francés y 0 = japonés es inferencia, media). Setters: idioma `FUN_002b5720`, voz `FUN_002b5730`. Pantalla de banderas = `FUN_00353e70` (estado 0x14 confirma; `uVar10` = idioma 0..6), armado `FUN_00355c80`, disposición `FUN_00355780`: máscara de 7 filas en `+0x48`, **las filas 0 (JP) y 1 (US) existen y se ocultan** (bits 0 y 1 apagados), el espaciado se calcula solo según las filas visibles. Imágenes: `selectlanguage.tpl` (AFS 8288). **Propuesta (sin aprobar):** reusar la fila 1 como «Latino» (bandera mexicana; saldría arriba de English), al confirmar guardar idioma 6 + voz francesa + marca latino del port, y servir las entradas `fr/` latinas solo con la marca (decidir en lectura, con tamaños rellenados al máximo; sin probar).
**Dibujo por hardware en el pilar (2026-12-07; una corrida por caso, sin intercalar, sin mirar imagen; confianza baja-media):** Tauro, tramo 7900–8200, ventana, 940MX: normal 45,5 f/s (p90 36,1 ms, máx 74) contra `PS2_GPU_HW=1 PS2_GPU_BACKEND=vulkan` 39,4 f/s (p90 41,7, máx 49). No se adopta. En esa corrida 106254 lotes cayeron al camino de compute (`fallbacks`). Registros en `D:/ss-captures/hwtry`.
**Antes (2026-12-03):** tarea 5 de v0.6: guía `docs/PRUEBAS-MANUALES.md` y paquete `D:/ss-candidata.zip` (desde `c423d6f`, sin `--light-particles`).
**F-0108 (2026-12-03):** v0.6 tarea 4 perfilada: limita el raster de la 940MX; sin cambios de runtime (39 parches, todos activos); pilar de Tauro 31 f/s (39 con `--mode fast`, no exacto). Aviso de `--mode fast` en launcher, guía y README. Archivos: FINDINGS F-0108, STATUS, HANDOFF, ERRORES, `tools/perf/frame_windows.py`, su prueba y `tools/run/stage-run.sh`. El usuario decidió no tocar `gs.wgsl` y pasar a la tarea 5. Observación del usuario (2026-12-03, sin medir): el bajón pasa con los destructibles de cada mapa. `PS2_GPU_SKIP=raster` lleva título, menú, selección y rupturas a ~50 f/s; Vulkan, `PS2_TILE=16/4` e hilos extra no mejoran. Guiones: `C:/ss-exp/patchbase/perf107.sh`, `perf107b.sh`, `stageperf107.sh`, `stagefast107.sh`; salidas `D:/ss-captures/perf107`. Detalle: FINDINGS F-0108.
**F-0107 (2026-12-03):** pedido del usuario fuera del plan: `D:/saint seiya/guion_es.csv` tiene una fila por voz japonesa (903; 813 con `id_afs` + texto; la versión anterior, `guion_es_v1.csv`). Generador `C:/ss-exp/patchbase/guion_es_v2.py`; formatos y cifras con `tools/re/scene_script.py` (Python 176, 1 omitida). Runtime y parches sin cambios (39, todos activos). El usuario adapta su script de audio en otra sesión. Detalle: FINDINGS F-0107. Commit de F-0107: `1965e9a` (local). La tarea 4 quedó perfilada en F-0108.
**F-0106 (2026-12-03):** v0.6, tareas 1, 2 y 3 hechas. `--custom-audio` (carpeta `audio` junto a la memory card, `<id>.wav|.ogg|.adx`; `PS2_AFS_LOG` anota ids). `SERIES` = **39 parches, todos activos** (nuevo `custom-audio.patch`; base `C:/ss-exp/patchbase/custom_pre`; clon limpio = árbol). Puerta apagada con `build-sse42` y con el `ps2run` preparado desde cero (`D:/ss-final106/rt`, 1834 s): 450/450 Hyoga (`hyD`) y Shun (`sfX`), ciclos 53084172376 / 53084172997, VU1 13496502 / 11169551 (`bash C:/ss-exp/patchbase/gate106.sh <ps2run> <sufijo> [SS_ROOT]`). Pruebas: `ctest` 3/3, Python 170 (1 omitida), `ninja ps2audiofilestest` en el runtime. `CLAUDE.md` sigue diciendo 167 (no se tocó). Falta: tareas 4 (rendimiento: pilar, menús, selección) y 5 (lista de pruebas manuales). Pendiente del usuario: si la voz japonesa queda guardada; escuchar un reemplazo. Todo local, sin push; `public` en el commit de F-0104 (v0.5.0 publicado no tiene esto). Detalle: FINDINGS F-0106.
**F-0105 (2026-12-03):** v0.6 en curso (plan de 5 tareas en STATUS). Tarea 1 hecha. Voces: `Options > Sound > Voice Selection` (French/Japanese); mapa ADX con `tools/re/audio_map.py` (FINDINGS F-0105, diseño de `--custom-audio` sin implementar). Receta hasta Sound (un `--press` por entrada): la del título, `2100:start:12`, `right:10` en 2750, 3050, 3350 y 3650, `3950:cross:10`, `down:6` en 4600, 4700 y 4800, `4950:cross:10`; cuatro `down` más y `right` cambian la voz (`C:/ss-exp` build-sse42, capturas en `D:/ss-captures/voces`). Sin push: lo de F-0105 es local; `public` sigue en el commit de F-0104. Parches: 38 activos, sin cambios.
**F-0104 (2026-12-03):** publicado `v0.5.0` preliminar (https://github.com/Nicolasalucin/saint-seiya-sanctuary-pc, Release con el .zip; `v1.0.0` borrado). CI de GitHub en verde (`process.h` renombrado a `child_process.h`, orden de SDL2main, UTF-8). `gh` instalado y con sesión del usuario. Para publicar: probar en `ci-fix` con `C:/ss-exp/patchbase/ci_try.sh`, verifier, commit en `agents/runner`, commit encima de `public` con identidad noreply y `git push origin public:main`. Sin force push; nunca subir `main` ni `agents/runner`. Parches: 38 activos (`SERIES`), sin cambios.
**F-0103 (2026-12-03):** la publicación es **v0.5.0** (preliminar), roadmap en `README.md`. Linux/macOS/Android no existen. CI de GitHub falla en «Compilar» con MSYS2 GCC (sin causa). `public` se actualiza con un commit encima (identidad noreply) y `git push origin public:main`.
**F-0102 (2026-12-03):** se publica la v1.0.0 en https://github.com/Nicolasalucin/saint-seiya-sanctuary-pc desde la rama local `public` (un commit, autor noreply). El historial de `agents/runner`/`main` **no se sube nunca** (datos personales): para publicar cambios, hacer un commit nuevo encima de `public` con la identidad noreply y `git push origin public:main`.
**F-0101 (2026-12-03): v1.0.0 preparada, SIN publicar.** Paquete `D:/SaintSeiya-TheSanctuary-PC-v1.0.0-win64.zip` (se rearma con `tools/release/package.py`; **sin `ps2run`**, que lleva el código del juego traducido y no se distribuye). `README.md` público. Preparación desde el .zip probada (1146 s, 450/450 Hyoga; registros en `D:/ss-pkgtest`). El .zip actual (77 archivos) suma fuente del launcher y licencias. `ctest` 3/3, Python 161. **Push bloqueado:** el historial expone la carpeta de usuario de Windows y el correo; no hay remoto `origin`; sin merge a `main` ni tag. Pendiente del usuario: cómo publicar (recomendado: rama pública de un solo commit con correo noreply; nunca `git push --all` ni el historial actual sin decidirlo).
**F-0100 CERRADO (2026-12-03):** solo `--smooth-fps` (`PS2_SMOOTH_FPS=1`), apagada por defecto; `--smooth-blend` se retiró por decisión del usuario. `SERIES` = **38 parches, todos activos** (el último, `smooth-fps.patch`; clon limpio = árbol; base `C:/ss-exp/patchbase/smooth_pre`). Puerta con smooth apagado: 450/450 MD5 Hyoga (`hyD`) y Shun (`sfX`), ciclos 53084172376 / 53084172997, VU1 13496502 / 11169551; `PS2_BLIT_CHECK` 0 distintos; `ctest` 3/3; Python 144. Prueba de paridad 1x: `python tools/run/smooth_parity.py` (abre ventana, ~1 min). **Mejora para v1.1 o posterior (no se ataca antes de v1.0.0):** bajones nativos en la GeForce 940MX: pilar destruido 27-35 f/s con cuadros de hasta ~80-100 ms, menú 35-42, selección 40-42, título 36-38; la pelea va a 50,0 fuera de esos momentos. `--custom-bgm` queda para después de v1.0.0. No verificado: 120+ Hz en pantalla, smooth con `--res-scale`. Siguiente paso: lo define el usuario (rumbo a v1.0.0). Sin `git push`; no commitear `.claude/agents/runner.md`. Detalle: FINDINGS F-0100.
**Actualizado (base):** 2026-12-02, cierre de la fase de rendimiento y compatibilidad (F-0001 a F-0089; rama `agents/runner`; todo commiteado salvo `.claude/agents/runner.md`, del usuario; F-0098 se commiteó después en `02c27a8`).
**Fase:** rendimiento y compatibilidad CERRADA; la siguiente fase no está definida (pedirla al usuario). Lo de abajo del bloque consolidado es historia de noches anteriores y puede estar desactualizado.
**Fase 5, primer bloque (F-0098, 2026-12-02):** `SERIES` = **36 parches, todos activos** (nuevos: `audio-hd.patch`, `res-scale-fps-counter.patch`; clon limpio con `setup-runtime.sh` = árbol de `C:\ss-exp`). Opciones nuevas de `ps2run`, apagadas por defecto: `--audio-hd`, `--res-scale 1|2|3|4` (`PS2_SCALE`, ya existía), `--fps-counter`; `--widescreen` ya existía (el juego dibuja en ancho, no se tocó la proyección). Cifras vigentes con todo apagado (binario nuevo `build-sse42`): Hyoga 450/450 vs `hyD`, ciclos `53084172376`, VU1 `13496502`; Shun 450/450 vs `sfX`, `53084172997`, `11169551`; también 450/450 con todo tomado de `D:/ss-fresh2` (preparado desde la ventana, 1338 s). Audio HD: recortes 7991 → 0, apagado = MD5 de host `60a572d6...` igual al base. **2x y 3x pierden el dispositivo gráfico en la GeForce 940MX (fotogramas ~6380 y ~6840)**; 1x 72,4 s por 9000 fotogramas. Ver FINDINGS F-0098 y ERRORES #68. Pendiente: que `prepare-game.sh`/`ss-run.sh` dejen `games/saintseiya/disc.iso` en la carpeta preparada; investigar la causa de la pérdida del dispositivo; escuchar el audio HD; 16:9 en toda una pelea. Almacenamiento: temporales y capturas en `D:\ss-tmp`, `D:\ss-captures`; `C:\ss-fresh2` viejo puede borrarse a mano.
**Fase 4, segundo bloque (F-0097, 2026-12-02, solo PC; Android/arm64 quedan para el final, no se tocó x86 ni MXCSR):** launcher con pestañas Jugar/Controles/Preparación y perfiles; teclado = `keys.ini` JUNTO A LA MEMORY CARD (no en `--game-dir`, error #67), mando = `SDL_GAMECONTROLLERCONFIG`; sin parches nuevos del runtime. Preparación automática: `tools/run/setup-runtime.sh` + `tools/run/prepare-game.sh` (+ `config/explore_presses.txt`), 1470 s en carpeta limpia (`C:/ss-fresh2`), y ese `ps2run` da Hyoga 450/450 MD5 contra `hyD`, ciclos `53084172376`, VU1 `13496502`. Build y pruebas: `scripts/build-windows.ps1`; CI `.github/workflows/ci.yml` (nunca corrió en GitHub). `ctest` 3/3, 124 pruebas de Python. Detalle y lo NO probado en `docs/re/FINDINGS.md` F-0097. Siguiente: probar «Preparar el juego» desde la ventana, jugar con la carpeta del juego generada desde cero, mando físico, Linux/macOS al final. El usuario debe borrar a mano `C:\ss-fresh` (la protección no deja a Claude).
**Fase 4 en curso (F-0096, 2026-12-02):** primer bloque del launcher hecho en `launcher/` (compilar: `cmake -S launcher -B build/launcher -G Ninja -DCMAKE_CXX_COMPILER=<clang++ de llvm-mingw> -DCMAKE_PREFIX_PATH=C:/ss-exp/ps2-native-recomp/third_party/sdl2` tras `python tools/launcher/fetch_imgui.py`; probar: `ctest --test-dir build/launcher`). Falta compilar `ps2run` desde el launcher, scripts por plataforma, CI, SIMDe/NEON, build en Docker (no hay Docker ni WSL2). Lo más delicado para arm64: la exactitud de los denormales (MXCSR/DAZ de `vu_ops.hpp`), inventario en F-0096.
**Verificación de la Fase 3 (F-0090 a F-0095, 2026-12-02; rama `agents/runner`, solo commits locales, nunca `git push`):** auditoría de audio, IPU/Sofdec, mando y memory card; Historia hasta el Capítulo 1 y la primera pelea (Aldebaran); guardado y carga con contenido restaurado; audio abre en ventana; primera comparación con PCSX2 v2.8.2 por PINE (F-0095: el ELF en RAM coincide 99,76-99,78 % de las palabras (todo el PT_LOAD), título y pelea se ven iguales; audio, VRAM y RAM fuera del ELF en pelea sin comparar). Herramientas nuevas: `tools/perf/pine_dump.py`, `tools/perf/ram_compare.py` (9 pruebas). `SERIES` sin cambios (34 parches, todos activos). Abiertos: causa de `Ssd-IOP: Function error -19`, ~2300 muestras saturadas, responder «Sí» al formateo de la tarjeta, fin de una pelea de Historia y su guardado, tutorial, sincronía de audio y video de la intro, audio de PCSX2 sin grabar. Las ranuras de PCSX2: 1 = título (no el menú principal), 2 y 3 = pelea Hyoga contra Seiya. La corrida de referencia de ESTA ventana: Shun/Hyoga siguen en las líneas base de `CLAUDE.md`.

## ESTADO CONSOLIDADO (2026-12-02, cierre de la fase de rendimiento y compatibilidad, F-0001 a F-0089): leer solo esto tras `/clear`

- **Árbol.** Repo en la rama `agents/runner`; último commit: F-0089 (`git log -1`). Todo commiteado salvo `.claude/agents/runner.md` (del usuario, nunca se commitea). **Nunca se hizo `git push`**; no hay nada pendiente de push. `CLAUDE.md` solo se toca con permiso explícito.
- **Runtime** (fuera del repo): `C:\ss-exp\ps2-native-recomp`, base `998cbc1` con `patches\ps2-native-recomp\SERIES` completo, **34 parches, todos activos**; los últimos, en este orden: `vif-ring-parts.patch`, `submit-early-batch-aware.patch` (activo por defecto, `PS2_GPU_SUBMIT_EVERY=2000`, `0` lo apaga), `fast-gfx.patch`, `fast-skip8x8.patch`, `play-options.patch` (`main.cpp`, `window.cpp`, `gpu.cpp`). El árbol equivale a aplicar la serie sobre un clon limpio (comprobado con `diff -rq --strip-trailing-cr`; la serie aplica sobre un checkout con `core.autocrlf=true`, la configuración de esta PC: sobre un árbol solo LF, `pgo-flush.patch` falla por 16 líneas con CRLF).
- **Binarios** (carpetas de build en `C:\ss-exp\ps2-native-recomp`; correr siempre desde su carpeta, el `.exe` suelto no arranca por las DLL): `build-sse42\ps2run` = el binario para cualquier PC x86-64 de desarrollo, **NO redistribuible** (lleva el código del juego, F-0101) (`-O3 -msse4.2 -ffp-contract=off -flto=thin`, sin `-mavx2`); `build-thinlto\ps2run` = AVX2, solo local; `build-off\ps2run` = de `47df7a2`, línea base de comparación.
- **Exactitud por defecto (modo normal, verificada):** 450/450 capturas MD5 en Hyoga contra `hyD` (ciclos EE `53084172376`, VU1 `13496502`) y en Shun contra `sfX` (ciclos `53084172997`, VU1 `11169551`), con `build-off` (F-0086), `build-thinlto` (F-0087) y `build-sse42` (F-0088 y, recompilado con los cambios de `--fps`, F-0089); los dos primeros no se volvieron a verificar con los parches de F-0088 y F-0089. 105 tests, OK.
- **Velocidad final** (ABBA, ventana 5601–7000 ponderada, sin ventana, `PS2_THREADS=1 SS_THREADS=1 PS2_WAIT_STATS=1`; cifras de varias tandas, son tendencia):
  - Binario AVX2 en modo exacto (4+4, F-0087): Shun 99,73 → 101,34 f/s, Hyoga 127,48 → 137,02 (de `47df7a2` al final).
  - **Binario `-msse4.2` (2+2, F-0088), `normal` → `fast`:** Shun **101,49 → 127,78**, Seiya–Shiryu **107,01 → 133,58**, Hyoga **135,44 → 134,06** (−1,0 %, ruido; **135,44 es el valor de `normal`**, no de `fast`). Con 2 procesadores lógicos (`affinity-run.sh 0x5`): Shun 92,37 → 117,63.
  - La omisión del 8×8 sola: +5,6 % (Shun) y +3,1 % (Seiya); **no quita la espera restante** (~0,8–1,1 ms, origen sin medir).
- **Opciones de lanzamiento:** `--mode normal|fast` (por defecto `normal`, exacto) y `--fps native|50|60|120|180|240|unlimited` (por defecto `native`; `unlocked` se acepta como `unlimited`); `--help` las explica; el log abre con `[play] Modo: ... | FPS: ...`; la opción manda sobre el entorno y `switches.txt`; valor desconocido → uso, código 2. Guía en `docs\OPCIONES-DE-JUEGO.md`. **`--fps` solo actúa en ventana.**
- **Variables de entorno:** `PS2_FAST_GFX=1` (perfil rápido: `lvl0` + `nowrap` + tap más cercano + omisión del 8×8; piezas sueltas `PS2_FAST_LVL0`, `PS2_FAST_NOWRAP`, `PS2_FAST_NEAREST` 0/1/2, `PS2_FAST_SKIP8X8`), `PS2_NO_LIMIT=1` (sin límite), `PS2_FPS_CAP=<n>` (tope fijo, 1–1000), `PS2_THREADS=1` (esquema de tres hilos sin ventana: emulación, unidades vectoriales, dibujo; en ventana ya es así), `PS2_GPU_SUBMIT_EVERY`, `PS2_SUBMIT_EARLY_INFLIGHT` (8), `PS2_SUBMIT_EARLY_WINDOW` (4). Hilos auxiliares (`PS2_TILE_THREAD`, `PS2_GPU_SUBMIT_THREAD`, `hwdraw` con `PS2_GPU_HW=1`) **apagados por defecto** en Windows (F-0069).
- **Niveles de `--fps` (F-0089), lo medido en esta PC (ventana; WMI informó 60 Hz de refresco, sin registro en los `run.log`):** `native` 50,0; `50` 50,0 (= nativo PAL); `60` 60,0 (tope aplicado); `120`, `180`, `240` y `unlimited` dan 60,0 en régimen (techo con ventana; causa sin comprobar: ¿presentación a 60 Hz?, ¿límite de la GPU?): **los topes 120/180/240 no se pudieron verificar** sin un monitor de más Hz.
- **Lo que NO está probado:** una PC antigua real (2 núcleos, Intel HD 4000); una CPU sin AVX2 (las instrucciones AVX/FMA que quedan en el `-msse4.2` están en dos bibliotecas de Rust que, por su diseño, las eligen en ejecución: lectura, no prueba); los topes de más de 60 f/s; la imagen del modo rápido con la omisión del 8×8 y el sol tapado; Hyoga con el modo rápido (no gana).
- **Higiene aprendida (errores #53, #54, #59–#63 en `docs\ERRORES.md`):** tras escribir un archivo, comprobar con Python en modo binario que **no hay bytes de control 0–31 salvo el 10** (no solo `\r` y `\x0B`); **escribir rutas de Windows con `chr(92)`** o con la herramienta de escritura (`\b`, `\a`, `\n` se convierten en bytes de control dentro de scripts por heredoc); pasar los scripts largos como archivo del scratchpad; recontar MD5 con `md5sum` y `comm`; recalcular las medias yo mismo; un solo comando por llamada al `runner`, con ruta absoluta; no ejecutar nada durante una tanda de medición; `verifier` antes de cada commit.
- **Receta de medición:** `C:\ss-exp\patchbase\abba_args.sh` (A y B difieren en argumentos de línea de comandos), `abba_bins.sh` (difieren en binario o entorno); recetas de escena `shun_x.sh`, `hyoga_x.sh`, `seiya_run.sh`; referencias de exactitud `C:\ss-exp\runs\sfX` y `hyD`.
- **Siguiente:** no hay tarea pendiente. La siguiente fase del proyecto no está definida en esta sesión: pedírsela al usuario. Opcionales sueltos: probar en una PC antigua real, un monitor de más de 60 Hz para los topes, medir de dónde viene la espera restante, mirar capturas del modo rápido con el sol tapado.

## Dónde quedó (lo esencial)
- **Rendimiento de la pelea pesada (Shun contra Shiryu, fase pesada 5601–7000, ponderado, exacto, 450/450 capturas):** ~88 f/s
  (F-0055; F-0053 +5,4 %, F-0055 +3,2 % esta noche). Las cifras de ~100–140 f/s que figuraban acá venían de ventanas con fases
  ligeras de ~210 f/s, de un parser que descartaba líneas (error #40) y de la caché 5 (no exacta, F-0043); no se comparan con las de
  ahora. El límite está en el equilibrio VU / emulación y en la espera de la lectura 8×8. Lo que queda: drawing thread (~72 % ocupado),
  `gen::unit_000D`, submit-early (+4,9 % pero roto en Hyoga, F-0054).
- **Variables de rendimiento** (todas en los parches de `patches/ps2-native-recomp/`; desde F-0042 `MASKED_FAST`, `SPLIT` y `EFU_MEMO` están activas por defecto y `=0` las apaga):
  | Variable | Efecto | Estado |
  |---|---|---|
  | `PS2_CACHE_FRAMES=5` (opt-in) | caché de las lecturas 8×8 del GS (el juego recibe un dato de hasta 4 vblanks): ×1,8 | **NO exacto (F-0043):** ~80 % de los datos servidos difieren y 10 de 450 capturas densas cambian (destello de lente). No va por defecto |
  | `PS2_VIF_MASKED_FAST` (por defecto) | UNPACK enmascarado/de relleno vectorial: +7,5 % | exacto (UNPACK byte a byte con `PS2_VIF_CHECK=1` en 3 escenas, 0 distintos) |
  | `PS2_VIF_SPLIT` (por defecto) | el hilo de emulación decodifica el VIF1 y el de VU solo aplica acciones: +9,6 % | idéntico en 3 escenas |
  | `PS2_DEFER_8X8` + `PS2_DEFER_NONBLOCK` (por defecto desde el parche 18) | lectura 8×8 diferida hasta que el juego la lee, sin bloquear el dibujo: Shun ~45 → ~74 f/s (F-0046, ponderado) | exacto (F-0046, F-0049: ciclos y 450/450 capturas en Shun y Hyoga) |
  | `PS2_EFU_MEMO` (por defecto) | memo exacta del EFU (74 % de aciertos): ~+4 % | idéntico en 3 escenas y sin hilos |
  | (por defecto) | EFU sin `vldmxcsr`, `efu_squares` en doble, `role()` inline, MPG por bloque | exacto (prueba sobre 2^32 valores) |
  | `PS2_VIF_ZERO_COPY=1`, `PS2_PICTURES_AHEAD=n`, `PS2_GPU_HW=1`, afinidad | sin ganancia o peor | descartados (F-0032, F-0035, F-0036) |
- **Modo autónomo de la noche 12 TERMINADO (04:45 del 2026-11-30).** Resumen y pasos siguientes:
  - **Pelea de Shun: ~82 → ~88 f/s en la noche** (ponderado 5601–7000): settle-fast (F-0053, +5,4 %, por defecto, parche 21) y el programa de VU1 `0x2388` compilado (F-0055, +3,2 %; lo generado vive en `C:\ss-exp`, no en el repo). Rechazados: submit-early por defecto (F-0054: Hyoga 448/450 y caída por memoria de GPU) y el IOP como palanca (F-0052).
  - **F-0055 está sin verifier** (por la hora); el resto de la noche sí pasó el verifier. Primer paso al retomar: verifier sobre F-0055 y estos dos últimos cambios de HANDOFF y STATUS.
  - **Siguiente palanca (sin empezar):** el envío temprano rinde (+4,9 % en Shun), pero hay que saber qué recurso de GPU crece por `submit` (probables buffers por envío reciclados recién en `post::drain`) y por qué cambian 2 capturas de Hyoga (¿`++g_serial` a mitad de cuadro y desalojo de las cachés de texturas/CLUT?). Si se arregla: N=2000 sin caída en las dos escenas + 450/450, y recién después por defecto (error #42). Otras: CPU del hilo de dibujo (que settle-fast llevó a ~72 %), juego (`gen::unit_000D`), grabar VU1 en otros modos.
  - El binario instalado en `C:\ss-exp` es `patchbase\vu77\ps2run.exe` (cadena de 21 parches + 77 programas de VU1).
- **Sesión 2026-11-30 (tarde y noche) — RETOMAR ACÁ (estado vigente; los bloques de abajo de esta fecha son historia).**
  - **Único cambio por defecto:** el parche 26 `setup-lazy` (`gs.wgsl`, setup leído en dos pasos): Shun 5601–7000, ABBA 4+4, **91,74 contra 88,89 f/s (+3,2 %)**, 450/450 capturas md5 en Shun e Hyoga, ciclos y VU1 iguales (F-0059). Hoy el port va a **~92 f/s** en la pelea de Shun; la meta del usuario es >120 f/s sin cambiar la imagen por defecto; **no está alcanzada**.
  - **Parches 22 `entry-heat`, 23 `entry-heat-wait`, 24 `download-lat`, 25 `skip-groups`, 27 `batch-dump`: solo diagnóstico, apagados por defecto** (variables `PS2_ENTRY_HEAT*`, `PS2_DOWNLOAD_LAT`, `PS2_GPU_SKIP_GROUPS`, `PS2_BATCH_DUMP`); cada uno pasó la puerta de exactitud con la variable apagada. El binario actual en `C:\ss-exp\ps2-native-recomp\build\native-saintseiya\ps2run.exe` incluye hasta el 27 (copias previas en `C:\ss-exp\patchbase\pre19`…`pre26`).
  - **Qué se midió y concluyó (detalle y cifras en `docs/re/FINDINGS.md`, F-0056 a F-0070):** la rasterización de la GPU (940MX) limita la velocidad en la pelea (raster apagado: ~88,5 → ~126 f/s); el costo del raster es ~91 % por entrada primitiva×tile; cinco pases de grilla completa suman ~10 ms por imagen; las ablaciones de `sample()` dan cotas altas de +8,7 % (`comb2`) y +17,0 % (`comb3`, no exacto); **no hay camino exacto probado a 120 f/s por la GPU**. Sin explicar: el +2 % de F-0052 y ~15 puntos entre `comb3` y `sample()` constante entero.
  - **Decisiones del usuario:** **1B (acumulación en registros) y 1A (camino rápido de `sample()`) DESCARTADOS**; `gs.wgsl` se queda en el parche 26; `nearest` (`comb3`, +17,0 %) queda registrado como candidato a opción explícita **no exacta** apagada por defecto; las ablaciones de `sample()` están cerradas. Un limitador de cuadros con dos modos (50 Hz del juego / liberado) queda para más adelante.
  - **Estado de verificación al escribir esto:** parches 22–27 con código aprobado; F-0056 a F-0067 pasaron un verifier de pre-commit que **rechazó** F-0068 (errores míos, corregidos: ver `docs/ERRORES.md` #46), HANDOFF (este bloque) y cifras sueltas, **ya corregidos y aprobados por una segunda pasada corta del verifier (sin reparos bloqueantes)**. **Commit aprobado por el usuario, hecho en dos commits atómicos:** el 1 es `4386c87` (parches 22–27); el 2 es el que contiene este texto. Plan de los dos: (1) `patches/ps2-native-recomp/` (parches 22–27 y `SERIES`); (2) `config/symbols/render.csv`, `docs/perf/METODO.md`, `docs/ERRORES.md`, `docs/STATUS.md`, `docs/HANDOFF.md`, `docs/re/FINDINGS.md`; **agregar los archivos por nombre, nunca `git add -A`**; **`.claude/agents/runner.md` queda fuera** (pedido del usuario).
  - **Plan aprobado por el usuario, en este orden:** (1) commit de resguardo; (2) **Paso 1**, mediciones con variables que ya existen, Shun 5601–7000, `PS2_THREADS=1 SS_THREADS=1 PS2_WAIT_STATS=1`, ABBA en serie con horas, mostrando la media con todas las corridas y sin las anómalas: `PS2_TILE_THREAD=1`; `PS2_GPU_SUBMIT_THREAD=1`; las dos; y `PS2_GPU_SUBMIT_THREAD=1` con `PS2_GPU_SUBMIT_EVERY=2000` (esos hilos están apagados por defecto en Windows y encendidos en Linux; si alguna gana: puerta 450/450 y un informe previo antes de activarla por defecto); (3) **Paso 2**, ThinLTO en un directorio aparte (`build-thinlto`), con `-O3 -mavx2 -ffp-contract=off -flto=thin` y `ld.lld`; el runtime de perfilado de PGO existe (`libclang_rt.profile-x86_64.a`) pero no se intentó; (4) Paso 3: leer el C++ generado de `0x0031EBF0` (`FUN_0031E630`) y `0x00135BE0`; (5) Paso 4: limitador de cuadros de dos modos y `nearest` como opción no exacta.
  - **Estado del plan (actualizado al cerrar F-0070):** el Paso 1 está medido dos veces. F-0069 salió en una base degradada (un `find` huérfano ocupaba un hilo lógico: error #47); F-0070, con la PC en reposo, da referencia 92,04 f/s, `TS` (`PS2_TILE_THREAD=1 PS2_GPU_SUBMIT_THREAD=1`) 94,74 (+2,9 %) y `SE` (`PS2_GPU_SUBMIT_THREAD=1 PS2_GPU_SUBMIT_EVERY=2000`) 100,12 (+8,8 %); **ninguna pasó la puerta de exactitud**. **Siguiente, con el visto bueno ya dado por el usuario:** (1) puerta 450/450 de `TS` y de `SE` en Shun e Hyoga (sin `SS_THREADS=1`) con pico de memoria; si `SE` vuelve a dar 448/450 o `device lost` en Hyoga (como F-0054), se rechaza `SE` por defecto y se evalúa `TS` solo; cualquier cambio por defecto lleva informe previo; (2) Paso 2A ThinLTO en `build-thinlto` y 2B PGO + ThinLTO en `build-pgo` (el runtime de perfilado existe), ABBA 4+4 contra el binario actual y puerta si ganan; (3) Paso 3: leer el C++ generado de `0x0031EBF0`/`0x00135BE0`. **Antes y después de cada tanda de velocidad: comprobar la PC** (`docs/perf/METODO.md`).
  - **Puerta de exactitud de `TS` y `SE`: HECHA (F-0071).** `TS` pasa 450/450 en Shun e Hyoga y su memoria no difiere de la referencia (±0,7 % en working set y privada; GPU dedicada de Hyoga +1,2 %; una corrida por caso); `SE` falla en Hyoga (448/450, fotogramas 8380 y 8400, como F-0054) y queda rechazado. **El informe completo está en `docs/perf/INFORME-PASO1.md` (leerlo primero).** **Siguiente:** (1) informe previo al usuario y su visto bueno para activar `TS` por defecto en Windows (ganancia medida +2,9 %, una tanda de dos corridas; conviene repetir con más corridas); (2) Paso 2A ThinLTO y 2B PGO en directorios aparte; (3) Paso 3.
  - **Paso 2 y Paso 3 (2026-11-30 noche / 2026-12-01), commit `88c14d7` (F-0072, F-0073):** ThinLTO (`C:\ss-exp\ps2-native-recomp\build-thinlto`, `-flto=thin`, se corre con `SS_BIN=…/build-thinlto/ps2run`) **+1,3 %** en Shun (92,19 contra 93,41 f/s, ABBA 4+4) y **pasa la puerta 450/450 en Shun e Hyoga** (ciclos y VU1 iguales), sin medir velocidad en Hyoga ni memoria; **sin adoptar por defecto: decision del usuario pendiente**. PGO+ThinLTO **+0,6 %**, descartado por el usuario (queda `pgo-flush.patch`, solo con `PS2_PGO_GEN`; el proceso termina con `_Exit` y sin ese parche no escribe el perfil). Paso 3 (solo lectura): `tools/re/static_calltree.py` (con prueba); bajo `0x0031EBF0` (thunk entrado por llamada indirecta) y `0x00135BE0` el codigo del juego por llamadas directas es chico (94 y 96 funciones); **cuanto de esos 3,33 ms/fotograma es juego y cuanto runtime NO esta medido**. **Siguiente, con visto bueno del usuario (informe previo antes de tocar codigo):** (1) adoptar o no ThinLTO por defecto; (2) parche de diagnostico apagado por defecto que acumule ticks por entrada dentro de `preempt()` por categoria (IOP, VIF, DMA, vblank); (3) escalado adaptable de hilos auxiliares por nucleos (mitad pendiente del Paso 3); (4) Paso 4 (limitador de cuadros, `nearest`). Error #51: no afirmar que es una «entrada» sin leer el codigo que la produce.
  - **Bloque 2026-12-01 (F-0074, F-0075, F-0076; el usuario aprobo el parche de diagnostico y las mediciones de hilos):** (1) `PS2_IOP_LOAD=1` ya existia: IOP 1,69 ms/fot. (Shun) y 1,79 (Hyoga), ~24 % de la CPU propia; Hyoga es CPU-bound, Shun espera la descarga. (2) `cost-diag.patch` (`-DPS2_COST_DIAG`, `build-diag`; cero costo apagado, comprobado con objetos identicos y 450/450 con `build-off`): **todo el VIF y el DMAC del hilo de emulacion ocurren dentro de la entrada `0x0031EBF0`** (2,2–2,6 ms/fot., 21–30 % del fotograma; 87–88 % VIF, 12 % DMAC); el IOP esta en las esperas del juego. Siguiente palanca con mayor ganancia posible: decodificacion de VIF (`vif::execute`, `transfer_words`, `run`, `data_words`) y copias de vectores/cola GS en `vif::transfer_words`. (3) Matriz de `TS` con afinidad (`tools/run/affinity-run.sh`): sin senal consistente, **no se hizo modo `auto`**. Dispersion entre corridas iguales hasta 14 %: ABBA 4+4 y nada en la PC durante una tanda (ERRORES #52). `std::thread::hardware_concurrency()` no cambia con la afinidad. Binarios fuera del repo: `build-diag` (macro encendida), `build-off` (macro apagada, igual al actual), `build-thinlto`, `build-pgo`, `build-pgo-gen`.
  - **Paso 3A, VIF en el hilo de emulacion (2026-12-01, F-0077 a F-0079):** el usuario aprobo el Paso 0 y el aislamiento. Contadores (`cost-diag.patch` regenerado): cada comando con datos pasa por la ruta lenta de `pending` una vez (~4 000 a 4 900 por fotograma) y `act_cmd` rellena con ceros ~1 MB por fotograma. Candidato `patches/ps2-native-recomp/vif-ring-parts.patch` (C3 `Ctx::split`/`need` + C1 `Ring::post_parts` + prueba `ps2queuepartstest`; **comentado en `SERIES`, NO es el binario por defecto**): exacto (450/450, ciclos y VU1 iguales), Hyoga +2,1 %, Shun -0,8 %, CPU propia del hilo de emulacion -4 % en Shun y -6 % en Hyoga. C2' (camino directo) descartado (Shun -0,5 %; codigo en `C:\ss-exp\patchbase\vifopt_c2prime`). **Pendiente del usuario:** aceptar el compromiso o pedir la tanda que separa la causa del -0,8 % (binario nuevo con `PS2_VIF_POST_PARTS=0` contra la base). **Ojo:** el arbol `C:\ss-exp\ps2-native-recomp` tiene el candidato aplicado y el binario por defecto no. Siguiente: Paso 3B, solo lectura (IOP `sync_iop` y VU1 AOT).
  - **Bloque F-0080/F-0081 (2026-12-01):** (a) solo C3 contra la base en Shun -0,7 %: `vif-ring-parts.patch` queda como candidato (comentado en `SERIES`) y el arbol de `C:\ss-exp` se revirtio a `SERIES`. (b) IOP Paso 0 (F-0080): I1, I2 e I4 refutados; queda I3 (revalidacion de bloques) con techo sin medir; `PS2_PROFILE` muestra que casi todo el IOP esta en `iop::execute`. (c) Cuatro escenas (F-0081, `C:\ss-exp\scenes\summary.txt`): misma geometria, pero Shun y Seiya esperan ~4 ms la descarga y dibujan 8 a 9 ms contra 4,3 de Hyoga; la CPU del hilo de emulacion ya no es lo que limita esas escenas. Herramientas nuevas: `tools/perf/scene_geometry.py`, recetas `C:\ss-exp\patchbase\{shun_x,hyoga_x,seiya_run,scenes_pass,abba_vs_env}.sh`. **Siguiente, a elegir por el usuario:** ablacion del techo del IOP; lectura 8x8 y costo de dibujo por primitiva; aceptar o no `vif-ring-parts.patch`.
  - **Bloque F-0082/F-0083 (2026-12-02):** (a) IOP abandonado: ablación `PS2_IOP_NO_REVAL=1` en Hyoga +0,18 % y -0,13 ms/fot, 450/450 en las dos escenas (F-0082; el código de la ablación no se conservó). (b) Descarga y dibujo (F-0083): 700 descargas 8×8 en 1 400 fotogramas en s1/s3/s4, 0 en s2; fotograma compatible con crecer con las entradas prim×tile (media-baja); la espera apunta a ser síntoma del raster y no una palanca aparte (hipótesis, causalidad no medida); `PS2_CACHE_FRAMES=5` no rindió más en una medición con base anterior al parche 26. **Decisiones pendientes del usuario:** (1) investigar por qué `submit-early` daba 448/450 en Hyoga (fotogramas 8380 y 8400) y la caída por memoria (F-0054; Shun +4,9 %); (2) aceptar `vif-ring-parts.patch` + ThinLTO como paquete de CPU; (3) Paso 4: perfil rápido con `nearest` (+17,0 %) y limitador de cuadros. Antes de tocar código, informe previo.
  - **Informe previo submit-early + Paso 4 (2026-12-02, solo lectura; **APROBADO por el usuario el 2026-12-02**: contador diagnóstico bajo `PS2_COST_DIAG` y `submit-early` solo en límites naturales de lote, con memoria revisada sin `PS2_VU_RECORD`; `PS2_FAST_GFX=1` maestro apagado por defecto con `PS2_FAST_LVL0`/`PS2_FAST_NOWRAP`/`PS2_FAST_NEAREST`, midiendo antes tap más cercano contra primer tap en Shun; sin limitador nuevo; sin plugins de contexto; `rtk` solo en `.claude/settings.local.json`):** (1) hipótesis de los 448/450 de Hyoga: un corte a mitad de lote parte un lote cuyas formas leen su propio cuadro desde el snapshot previo al lote (`snapshot_batch`, `gpu.cpp:2719`; el batcher los deja juntos a propósito, `gpu.cpp:5440-5466`); la forma que sigue al corte ve lo escrito por la primera mitad. Propuesta: cortar solo donde el batcher cierra un lote (`emit_all` dentro de `draw()`), no en cualquier `draw()`. Falta un contador que lo confirme. (2) La caída por memoria no tiene mecanismo verificado (una sola corrida con `PS2_VU_RECORD`); `hwdraw.cpp:22-40` documenta un problema parecido (una `wgpuQueueWriteBuffer` con staging por escritura). (3) **El limitador de cuadros de dos modos ya existe** (`host/window.cpp:1399-1500`: reloj a 50/60 Hz por defecto y `PS2_NO_LIMIT=1`). (4) **La cifra de +17,0 % es de `comb3` = `lvl0` + `nowrap` + primer tap juntos; `nearest` solo dio +7,46 %** (F-0064/F-0065).
  - **Reglas de trabajo vigentes (memoria del asistente):** informe completo y sin sesgo **antes de cada cambio** y al cerrar mediciones, esperando el visto bueno; toda cifra agrupada se recalcula con un segundo agrupado independiente; las corridas de velocidad son estrictamente en serie y con horas; `SS_THREADS=1` quita las capturas; **`PS2_THREADS=1` es el esquema de tres hilos, no un hilo**; una afirmación de ausencia se comprueba con `ls`/`find` sin `head`.
  - **Pendiente del usuario:** `CLAUDE.md` dice «17 casos hoy» y hoy hay 91 tests (ya estaba así); no lo toqué.
- **(Histórico) Sesión 2026-11-30 (día, después de la noche 12).** Plan aprobado por el usuario: **decompilar con Ghidra el renderizador
  del juego (EE) para subir los f/s**, anotando cada error (`docs/ERRORES.md`) y cada mejora del método de prueba (`docs/perf/METODO.md`,
  archivo nuevo). Plan completo en la carpeta de planes local de Claude (`%USERPROFILE%\.claude\plans`)
  (Fase A mapa, B palancas, C probar más rápido). Las otras fases del port quedan para después.
  - **Medido hoy:** `PS2_CACHE_FRAMES=5` ya **no rinde más** que el valor por defecto (ABBA Shun, ponderado 5601–7000: cA1 78,40 [primera
    corrida, atípica], cB1 89,01, cB2 88,54, cA2 89,03; ciclos y VU1 iguales; el diferido sin bloqueo quitó la espera que la caché ahorraba;
    sin anotar todavía en FINDINGS). PCSX2 ~82–84 f/s en otra pelea: igualdad. La cifra de ~140 f/s vieja venía de un parser roto (#40),
    ventanas con fases ligeras y la caché 5; la línea 10 de este archivo ya se reescribió (~88 f/s exacto).
  - **Hecho en Fase A:** `tools/ghidra/FindRenderFunctions.java` ya se había corrido: `C:\ss-exp\decomp3\candidates.tsv` (276 filas: 103 de
    nivel 0, 173 de nivel 1). Cada `unit_XXXX` del código generado es un bloque de **16 KiB de guest** (`unit_000D` = `0x134000–0x138000`,
    `unit_0088` = `0x320000–0x324000`; ver `generated/saintseiya/table.cpp`). En esas dos unidades solo cae un candidato de render
    (`FUN_00134590`, llama a `FUN_0031E9A0`).
  - **(Superado por el bloque «RETOMAR ACÁ» de arriba) PLAN de 2026-11-30: llegar a más de 120 f/s quitando la espera del hilo de emulación en `0x00344370` (3,17 ms/fotograma) y `0x003136F0` (0,60 ms/fotograma), F-0057.** Techo teórico ~126 f/s con la primera sola y ~136 con las dos (cuentas, no medido). Orden, una palanca por vez, cada una con las puertas de siempre (450/450 en Shun y Hyoga, ciclos `53084172997`/`11169551` y `53084172376`/`13496502`, hash del 8×8, una corrida sin caídas de cada una; error #42):
    1. **HECHO (F-0058, confianza media):** la espera del 8×8 es consecuencia de la rasterización de la GPU (apagar `raster`: ~88,5 → ~126 f/s, ABBA). La palanca es **gastar menos GPU en los despachos de `raster` de la grilla completa** (5 pases por imagen, ~10 ms por imagen según el perfil), sin cambiar un píxel. `PS2_TILE=16` y `PS2_TILE=4` ya se midieron y empeoran (−15 % y −35 %, F-0058). Pendiente en este orden: cambios de `gs.wgsl` con `PS2_GS_SHADER`, identificar qué dibujan esos pases (`PS2_BATCH_LOG`), todo con la puerta 450/450.
    2. **Mover el trabajo del hilo de dibujo** (si es latencia de dibujo: acelerarlo, asentar antes; el hilo de ventana ya está ~70 % ocupado).
    3. **Lectura con un fotograma de retraso** (idea del usuario): cambia el dato que ve el juego, así que **solo opt-in** y con su propia prueba; no puede ir por defecto si cambia ciclos o capturas.
    4. **Calcular solo el píxel que usa el juego / consulta de oclusión** (idea del usuario): el juego usa 1 píxel (F-0045), pero una consulta de oclusión no devuelve el mismo dato (el juego compara el valor leído con otro guardado); solo valdría si se reproduce el mismo valor.
    5. **Desacoplar mejor el hilo de dibujo** (idea del usuario): ya existe el diferido sin bloqueo (parches 18 y 21); hay que ver dónde sigue bloqueando.
    **Más adelante (pedido del usuario):** un limitador de cuadros con dos modos, a la velocidad del juego (50 Hz en esta versión PAL) y con f/s liberados. La cifra de f/s de acá es la del modo liberado.
    Si ninguna da la exactitud, se le dice al usuario que 120 f/s no sale sin cambiar lo que ve el juego, y se deja opt-in lo que sí sirva. **Ni los 120 f/s ni "ya estaríamos" están garantizados.**
  - **Actualización (mediodía):** parche 22 `entry-heat` **hecho y medido** (F-0056, `entry-heat.patch`; el verifier rechazó dos veces solo por texto, corregido, sin 3.ª pasada). Las primeras 4 entradas calientes ya están decompiladas y anotadas; Hyoga y el parche apagado (450/450) ya están hechos; el parche 23 (espera por entrada) también está hecho, medido y aprobado (F-0057). Meta del usuario: más de 120 f/s. Texto previo del plan:
  - **Siguiente paso (historia):** parche 22 `entry-heat` en `dispatch.cpp` de `C:\ss-exp\ps2-native-recomp`:
    `PS2_ENTRY_HEAT=<archivo>` con `PS2_ENTRY_HEAT_FROM/TO` (ventana de fotogramas); en cada `dispatch()` cuenta entradas por `pc` y atribuye el
    tiempo (rdtsc) desde el `dispatch` anterior al `pc` anterior; informa el top 60 por tiempo y por conteo. Incluye las esperas
    (`queue::wait`), que se verán como el sitio llamador del 8×8. Después: decompilar con `DecompileFunctions.java` las direcciones calientes
    (`analyzeHeadless ghidra_project SaintSeiya -process SLES_532.01 -noanalysis -readOnly -scriptPath tools/ghidra -postScript
    DecompileFunctions.java C:/ss-exp/decomp7 <hex>...`, con rutas relativas) y anotar en FINDINGS + `config/symbols/render.csv`.
  - **Pendiente del usuario / hooks:** `CLAUDE.md` tiene la regla 1 reescrita (publicar la decompilación queda a decisión del usuario),
    **sin commitear**. Los hooks siguen bloqueando commits de `generated/` (`guard_bash.py`, `BLOCKED_DIRS`) y `.gitignore` ignora `/generated/`.
    El plan para quitar solo ese bloqueo (guard_bash + .gitignore, dejando `protect_paths.py`) se redactó y el usuario lo rechazó al
    pedir aprobación; no se tocó nada. Preguntar antes de retomarlo.
  - **Trampas ya pagadas:** la salida de Ghidra va fuera del repo (`C:\ss-exp\decomp*`); rutas relativas con `analyzeHeadless` (el
    lanzador se lleva mal con espacios); el parche nuevo se agrega al final de `patches/ps2-native-recomp/SERIES`; toda corrida lleva
    `PS2_THREADS=1`; defaults solo con 450/450 en Shun y Hyoga más una corrida sin caída de cada una (#42).
- **(Anterior) Sesión 2026-11-30 (noche 12).** Commits `1fda832` (parche 19, F-0050/51, hooks) y `3cc6650` (F-0052);
  sin commitear al escribir esto: parches 20 y 21, F-0053 y estos documentos (verifier: código y cifras aprobados, reparos de texto corregidos).
  - **Hecho y medido** (detalle y cifras en FINDINGS):
    - F-0050: parche 19 `submit-early` (`PS2_GPU_SUBMIT_EVERY=N`, opt-in, apagado). Exacto con N=2000, sin ganancia; N=500 se cae.
    - F-0051: perfiles. Emulación 43 % esperando el 8×8, juego 20 %, IOP 11 %, VIF 11 %. Hilo de VU: VU1 compilado 43 %, `vu::run_fast`
      (intérprete) 17 %, ocioso 13,5 %.
    - F-0052: el IOP cuesta ~1,7 ms/frame, no es la palanca. Con `PS2_GPU_SKIP=raster` la pelea apenas sube (83,9 → 85,7 f/s): la GPU no es el techo.
    - **F-0053:** el parche 20 `defer-depth` (registro, `PS2_DEFER_DEPTH=1`) mostró ~1,5 MiB pendientes en el anillo de VU delante del
      `kDownloadSettle`. El parche 21 `settle-fast` va **por defecto** (`PS2_DEFER_SETTLE_FAST=0` lo apaga): bandera atómica + `Ring::poke()`,
      el dibujo asienta al empezar `render_pending` o entre mensajes. ABBA 81,31 / 86,08 / 85,62 / 81,62 f/s (medias +5,4 %). Hash de los bytes
      entregados idéntico en `hA`/`hB`/`hX`/`hD` (`1f655a1ea605c730`), mismos ciclos, 450/450 en Shun (`sfX`) y Hyoga (`hyD`). Cadena de 21 probada.
      Costo anotado: el hilo de dibujo pasa de ~40 % a ~72 % ocupado (probable espera activa en `pump()` dentro de `settle_parked(2)`).
  - **Herramientas nuevas:** `tools/perf/profile_groups.py` (agrupa perfiles de `PS2_PROFILE*`). `PS2_DEFER_HASH=1` (parche 21) imprime
    `[defer-hash]`: es la prueba de igualdad de los bytes del 8×8 entre dos corridas, aunque no haya capturas. Scripts de parches en
    `C:\ss-exp\patchbase\edit19.py`, `edit20.py`, `edit21.py`, `edit21b.py`; copias previas en `pre19`, `pre20`, `pre21`, `pre22`.
  - **Hecho después de las 02:55** (antes rotulado "en curso"):
    - Runner: ABBA de `PS2_GPU_SUBMIT_EVERY` 0 contra 2000 encima de settle-fast (`ssA1 ssB1 ssB2 ssA2`). Hipótesis: ahora que el dibujo asienta
      enseguida, la copia del 8×8 queda detrás del cuadro entero en la GPU, y enviar antes podría servir. **Resultado:** ssA1 78,17 (contaminada:
      corrió junto con el verifier), ssB1 85,86, ssB2 88,41, ssA2 85,32 f/s. **La descarga baja casi a la mitad** (4,18 / 4,66 → 2,43 / 2,46 ms),
      mismos ciclos. **ABBA limpio (F-0054): N=0 85,30/85,04, N=2000 89,40/89,22, N=1000 88,10/87,70; hash igual.** Parche 22 `submit-early-default.patch` (**retirado**; llegó a ir por defecto con la cadena de 22 probada). **RECHAZADO (F-0054, error #42):** Shun 450/450, pero Hyoga **448/450** (fotogramas 8380 y 8400), y `recH` se cayó con "device lost" (falta de memoria de GPU). Revertido: `gpu.cpp` desde `patchbase\pre22src`, recompilado, parche 22 borrado de `SERIES` (quedan 21). Binario revertido confirmado: `rvH` 450/450 en Hyoga, `rvR` (grabación en Hyoga) sin caída; Hyoga no sumó programas de VU1 (quedan 53).
    - **Grabación de VU1:** `recS` (Shun, `PS2_VU_RECORD`) sumó **1** programa (52 → 53, `36956763E3D41C39_2388.bin`). Casi todo lo de la pelea ya estaba grabado, así que **el 17 % de `vu::run_fast` no se explica por programas sin grabar** (hipótesis refutada). (Pendiente al escribirse, ya resuelto abajo) averiguar con `PS2_VU_COUNT=1` qué entradas se interpretan y por qué (¿clave de programa distinta por código cambiado? ¿`live::ready()`?). **Medido (`vuc`, `PS2_VU_COUNT=1`): la ÚNICA entrada interpretada es `0x2388`** (50 000 llamadas contra 39 M compiladas), justo el programa que grabó `recS`. Compilado con `build/tools/vurecomp.exe games/saintseiya/vu1 generated/saintseiya --vu0-dir games/saintseiya/vu0` (77 programas, 24 destinos) + `ninja -C build/native-saintseiya ps2run` (12 s). Binarios: `patchbase\pre22\ps2run.exe` (75) y `patchbase\vu77\ps2run.exe` (77). **Resultado (F-0055):** ABBA 85,60 / 88,32 / 87,92 / 85,16 f/s (+3,2 %), hash igual y 450/450 en Shun y Hyoga; B queda instalado. Lo generado no se versiona: es un paso de grabación + `vurecomp`, y el `.bin` grabado vive en `games/saintseiya/vu1` (fuera del repo). **Texto anterior del plan (sin número de hallazgo asignado):** programas de VU1 sin compilar: `vu::run_fast` es el intérprete de los programas de VU1 no compilados
      (`vu_micro.cpp:1338`). Los 75 compilados salen de 52 grabaciones en `games/saintseiya/vu1` (copia en `patchbase\pre22\vu1`), hechas
      explorando menús y escenas, no esta pelea. Plan: (1) correr la receta de Shun (y la de Hyoga) con `PS2_VU_RECORD=$SS_ROOT/games/saintseiya/vu1`
      (las variables pasan por `ss-run.sh`); (2) `build/tools/vurecomp games/saintseiya/vu1 generated/saintseiya --vu0-dir games/saintseiya/vu0`
      (paso 5/6 de `scripts/port.sh`); (3) `ninja -C build/native-saintseiya ps2run`; (4) comprobar `compiled in: N VU1 programs`, ABBA, ciclos,
      VU1, 450/450, hash. `PS2_VU_CHECK` compara compilado contra intérprete. Lo generado no se versiona: anotar el procedimiento, no los archivos.
  - **Después:** bajar la CPU del hilo de dibujo (`write_packed_run`, `tiles::Builder`) o la del juego (`gen::unit_000D`). Si no queda nada que
    rinda sin romper exactitud: Fase 2 (comparación con PCSX2, más modos).
- **Sesión 2026-11-30 (noche 11) — texto anterior (sus pasos c1 y c2 se siguen en la noche 12).**
  - Hecho (a)+(b): verifier sobre noches 9–10 (rechazo por 6 reparos menores de documentos, corregidos; código, pruebas —86 OK— y cadena de
    18 parches aprobados) y **commit `6a8c7c6`** (sin `.claude/agents/runner.md`). Queda sin corregir `CLAUDE.md` "(17 casos hoy)" (son 86): es del usuario.
  - (c1) **Latencia GPU→dato del 8×8, leído de los logs `[defer-8x8]` ya existentes** (`C:\ss-exp\runs\nbB2`, `nbA2`; diferencias entre las líneas
    de los fotogramas 5660 y 6660, 500 lecturas): nonblock (nbB2) la emulación **ya no espera al hilo de dibujo** (`waited` no crece) pero pide
    los bytes en 475 de 500 (`asked` 2717 → 8430 ms: **5,7 ms/fotograma, ~12 ms por lectura**); sin nonblock (nbA2) espera en 500 de 500, 6,7 ms/fotograma.
    En `d18def` (capturas cada 20, emulación más lenta) casi no pide (29 → 52): la espera es latencia de GPU, no del juego.
  - **Causa leída en el código (sin medir):** `gpu.cpp` solo envía a la GPU (`submit()`) en puntos de sincronización (descargas, presentación,
    ring de caché lleno); `draw()` acumula en `g_commands` todo el cuadro. `download_source` (TRXDIR=1) hace `flush_all()`+`submit()` y la copia
    queda detrás del cuadro entero: la GPU arranca a rasterizarlo recién ahí (~16–18 ms de `raster` por cuadro, STATUS paso 1) mientras estuvo ociosa.
  - **Experimento siguiente (parche 19 `submit-early`, opt-in):** `PS2_GPU_SUBMIT_EVERY=N`: al empezar `gpu::draw()` (`gpu.cpp:5134`), si ya
    hubo N dibujos desde el último `submit`, `flush_all(); submit();` (el contador se pone a 0 donde `submit` hace `++g_serial`, líneas ~3589 y ~3805).
    Copias previas: `C:\ss-exp\patchbase\pre19\gpu.cpp` y `ps2run.exe`. Compilar runtime (`ninja -C build/runtime-native-411970388`) y
    `ninja -C build/native-saintseiya ps2run`. Imprimir cuántos dibujos hay por cuadro para elegir N (p. ej. 4–8 envíos por cuadro).
    Medir con el runner: ABBA ponderado Shun 5601–7000 (`--weighted`) contra N=0, mirando `asked` ms/fotograma; exactitud con la receta de
    F-0049 (`PS2_DEFER_8X8_CHECK=1`, capturas cada 20, 450/450 contra `n18s1`, mismos ciclos). Riesgo: costo fijo de cada `submit` (`post::drain`, `finish_tiles`).
- **Sesión 2026-11-30 (noche 10) — texto anterior. Commit `6a8c7c6`.**
  - Hecho: pasos (1) y (2) de la noche 9. `--weighted` + pruebas; parser arreglado para números negativos (error #40, F-0046 corregido).
    ABBA ponderado 5601–7000: nbA1 69,49, nbB1 71,84, nbB2 81,99, nbA2 73,22 f/s. `probe_hooks.cpp`: defer por defecto; runtime
    (`ninja -C build/runtime-native-411970388`, **no** solo `native-saintseiya`, que no ve el runtime) y `ps2run` compilados; parche regenerado
    desde `…19e89a6d…\scratchpad\pre18` (ahora incluye `probe_hooks.cpp`), cadena de 18 OK.
  - Hecho (3): runner `d18def` (Shun 9000, capturas cada 20, solo `PS2_THREADS=1`): `53084172997` / `11169551`, **450/450 iguales a `n18s1`**,
    29 líneas `[defer-8x8]`, `written meanwhile 0 (not checked)` (sin `CHECK` no prueba nada; las 0 escrituras salen de `n18s1`, con `CHECK=1`); `d18off` (`PS2_DEFER_8X8=0`): 0 líneas `[defer-8x8]`. (4) F-0049 escrito en FINDINGS, STATUS al día.
  - **Siguiente, en orden:** (a) `verifier` sobre: `tools/perf/wait_stats_summary.py` + `tests/test_wait_stats_summary.py`, error #40 (y #39),
    corrección de F-0046, F-0049, `defer-nonblock.patch` + `SERIES`, STATUS y este HANDOFF. (b) Corregir sus reparos; commit (sin
    `.claude/agents/runner.md`, que es del usuario). (c) **Decidido por el usuario (2026-11-30):** hacer **(1)** acortar la latencia
    GPU→dato del 8×8 (p. ej. encolar su copia antes del resto del cuadro; exactitud con la receta de F-0046/F-0049 y ABBA ponderado) **y (2)**
    atacar lo grande: programas de VU1 (~60 % del hilo de VU) e IOP interpretado (hilo de emulación); empezar por perfilar cuál rinde más.
    La vuelta a Fase 2 (PCSX2, más modos) **solo** si el rendimiento se vuelve imposible de mejorar sin romper exactitud.
  - Pendiente aparte: las cifras de `wait_stats_summary.py` en F-0039–F-0045 pudieron omitir líneas (sin revisar).
- **Sesión 2026-11-30 (noche 9) — texto anterior: parche 18 aplicado, compilado y versionado; exactitud PASA; velocidad sin leer bien todavía. Sin commit.**
  - Hecho: `edit18.py` aplicado en `C:\ss-exp\ps2-native-recomp` (copia previa de los 4 archivos y del `ps2run.exe` en el scratchpad de la sesión,
    `…\scratchpad\pre18`, puede no existir ya); runtime y `ps2run` compilados (`grep -c defer-nonblock ps2run.exe` = 1). Revisado: `render_read_image`
    no descarga, así que `settle_parked` no se llama a sí mismo.
  - `patches/ps2-native-recomp/defer-nonblock.patch` (LF, 0 `\r`, 15 bloques) agregado a `SERIES`. La cadena de 18 sobre `git archive 998cbc1`
    aplica con `patch -p1` y los 18 archivos (16 modificados + 2 nuevos) quedan iguales al árbol sin `\r` (`cmp`).
  - **Exactitud: PASA** (runner, `PS2_THREADS=1 PS2_DEFER_8X8=1 PS2_DEFER_8X8_CHECK=1`, capturas cada 20, código 0 en las tres):
    `n18s1` (nonblock) y `n18s0` (`PS2_DEFER_NONBLOCK=0`) `53084172997` ciclos / `11169551` VU1; `n18h1` `53084172376` / `13496502`.
    Capturas sha256: n18s1–def0u, n18s0–def0u, n18s1–n18s0 y n18h1–hdf0u **450/450 iguales**. 0 líneas mismatch/differ/discrep/assert.
    Últimas líneas: n18s1 `[defer-8x8] deferred 14501, finished 14500 (waited in 6335, 20433.2 ms), written meanwhile 0, forced 0, armed but another
    download 0, pending 2, nonblock on asked 42 (107.8 ms) (frame 7662)` y `[defer-nonblock] parked 1500, settled at a download 0, at a vblank 1500,
    asked 0, async gone 0` (3 líneas). n18h1: `… nonblock on asked 0 (0.0 ms) (frame 3239)`, **ninguna** línea `[defer-nonblock]` (sale cada 500
    estacionadas: o hubo < 500 o `park` no se dio; sin saber). n18s1 y n18s0 pudieron solaparse (el runner las mandó juntas): no afecta la igualdad.
  - **Velocidad, ABBA Shun** (`SS_THREADS=1 PS2_THREADS=1 PS2_WAIT_STATS=1 PS2_DEFER_8X8=1`; A con `PS2_DEFER_NONBLOCK=0`; orden nbA1 nbB1 nbB2 nbA2;
    ciclos iguales, código 0). Tiempo real: A 112,9 / 110,8 s, B 109,4 / 106,5 s. **Ojo:** `wait_stats_summary.py` 5000–7000 da cifras sin sentido
    (nbA2 "90 f/s" con "95 ms/frame") porque promedia líneas y la ventana trae la carga de la pelea (una línea de 1253 ms/frame) y menú a 330 f/s.
    Con un script suelto ponderado por fotogramas (`scratchpad\steady.py`, NO versionado: no citar como dato hasta versionarlo), pelea 5600–7000:
    A 69,5 / 73,2 f/s, B 71,8 / 82,0 f/s; espera por descarga 5,0 / 5,8 (A) y 5,6 / 5,3 (B) ms/frame: **no baja**. Hilo de ventana ocupado ~97 % (A)
    contra 39–50 % (B, del resumen; promedio de líneas). Lectura provisional: nonblock libera el hilo de dibujo pero la emulación sigue esperando lo
    mismo (el límite pasa a ser la latencia de la GPU hasta tener el dato); ganancia chica e incierta (B1 < A2).
  - **Siguiente, en orden:** (1) agregar `--weighted` a `tools/perf/wait_stats_summary.py` (cada línea pesa los fotogramas desde la línea anterior,
    aunque esa quede fuera del rango; f/s = 1000·fotogramas/Σ(fotogramas·ms)); el modo por defecto queda igual; prueba en
    `tests/test_wait_stats_summary.py` (caso con una línea de carga enorme). Recalcular el ABBA con él. (2) `PS2_DEFER_8X8` por defecto (la receta de
    exactitud pasó, decisión ya tomada): `runtime/src/probe_hooks.cpp:20` → `return !(e && e[0] == '0');`, dentro del parche 18; recompilar runtime y
    `ps2run`, regenerar `defer-nonblock.patch` (LF, copias previas en `scratchpad\pre18`; diff a/b con `tr -d '\r'`), reprobar la cadena de 18.
    Nonblock queda encendido (exacto, no más lento, libera el dibujo). (3) Corrida corta sin variables (`PS2_THREADS=1`) que muestre `[defer-8x8]`.
    (4) F-0049 en FINDINGS, STATUS, ERRORES #39 ya anotado; verifier; commit.
- **Sesión 2026-11-30 (noche 8) — texto anterior: F-0048 commiteado (`c428a6b`); parche 18 escrito como script, SIN aplicar ni compilar.**
  - Verifier sobre F-0048: aprobado con 4 reparos menores (bloques 18–27, STATUS alineado, "según el runner", verbo suavizado), corregidos; commit `c428a6b`.
  - **Parche 18 (`defer-nonblock`) diseñado y escrito en `C:\ss-exp\patchbase\edit18.py`** (ediciones con `assert` de una sola aparición; conserva CRLF;
    probado en seco sobre una copia: aplica). Toca `queue.hpp` (mensaje nuevo `kDownloadSettle`), `gpu.hpp/.cpp` (`download_pending`,
    `take_download`: copia el mapeo a un búfer propio sin escribir memoria; cuenta `line -2` si espera) y `gs.cpp`:
    - emulación: `defer::post` manda el ticket en `arg1`; `defer::finish` espera `g_downloads` y además `g_deferred_ready` (si falta, postea `kDownloadSettle`).
    - dibujo: en `kDownload` con `arg1` y `g_transfer_stale`, `nonblock::park` guarda registros (`bitbltbuf/trxpos/trxreg/trxdir`), `g_transfer`,
      `g_carry/g_carried`, y avanza la transferencia con un `render_read_image` descartado. `settle_parked` (en `download_source`, `render_reset`,
      cada vblank sin esperar, y `kDownloadSettle`) toma los bytes, los pone en `g_memory` un momento, decodifica con el estado guardado y **restaura** `g_memory`.
    - `PS2_DEFER_NONBLOCK=0` lo apaga (va encendido con `PS2_DEFER_8X8=1`). Registro: `[defer-nonblock] parked …` y `nonblock on asked …` en `[defer-8x8]`.
    - Supuesto a vigilar: en modo GPU todo lector de `g_memory` descarga antes (revisado: `transfer_pixel`/CLUT salen por `cpu_raster()`, estado y
      pantalla descargan). Copia previa de los 4 archivos y del `ps2run.exe`: scratchpad de esta sesión (puede no existir ya).
  - **Siguiente, en orden:** (1) `python -I C:\ss-exp\patchbase\edit18.py C:\ss-exp\ps2-native-recomp`, compilar (`ninja -C build/native-saintseiya ps2run`).
    (2) Generar `patches/ps2-native-recomp/defer-nonblock.patch` sin `\r` (error #38), agregarlo a `SERIES` y probar la cadena de 18 con `patch -p1`.
    (3) Runner: exactitud en Shun y Hyoga (ciclos, 450/450 capturas, `written meanwhile 0`, contadores de `defer-nonblock`), más ABBA de f/s en Shun
    contra `PS2_DEFER_NONBLOCK=0`. (4) Si pasa: `PS2_DEFER_8X8` por defecto (`=0` lo apaga), verifier, FINDINGS (F-0049), commit.
- **Sesión 2026-11-30 (noche 7) — texto anterior: F-0047 commiteado (`bac4971`); la espera es `finish_download` (F-0048).**
  - F-0047 commiteado tras un rechazo del verifier (el parche tenía `\r`, error #38) y su aprobación posterior. Nuevo `patches/ps2-native-recomp/SERIES`
    con el orden de los 17 parches: **todo parche nuevo se agrega ahí**.
  - **F-0048 (corrida `waitsites`, por el runner):** con defer, en la pelea el hilo de dibujo espera en **`gpu::finish_download`** (línea `-1`),
    a la que llega desde `exact_download()` al atender cada `kDownload`. Son ~19 ms por lectura, 0,5 por vblank, ~9,5 ms de ~14 por vblank.
    La síncrona (`line 5658`) no se usa en la pelea. Causa leída en el código: `download_source` → `download_async` encola la copia detrás de todo
    el cuadro, y el `kDownload` siguiente espera a que la GPU termine.
  - **Decidido (2026-11-30; el usuario delegó: "vos tomá las decisiones que nos den más rendimiento"):** (a) se hace la propuesta de F-0048;
    (b) `PS2_DEFER_8X8` pasa a ir por defecto (`=0` lo apaga) **solo si** el cambio nuevo pasa la receta de exactitud de F-0046 en Shun y Hyoga.
  - **Siguiente, en orden:** (1) verifier sobre F-0048 y estos documentos, después commit. (2) Implementar F-0048 en `C:\ss-exp` como parche
    18 (`defer-nonblock.patch`, agregarlo a `SERIES`): con defer, el `kDownload` del 8×8 no llama a `finish_download`; deja el mapeo pendiente,
    y la sonda de `0x00159AD0`/`0x00159D60` decodifica los 256 B desde ese búfer, no desde `g_memory`. Cuidar el estado de `g_transfer`.
    (3) Exactitud con el runner: ciclos, 450/450 capturas y `written meanwhile 0`, en Shun y Hyoga, más un ABBA de f/s en Shun.
    (4) Si pasa, ponerlo por defecto, pasar el verifier y commitear.
  - `.claude/agents/runner.md` sigue sin commitear (es del usuario).
- **Sesión 2026-11-29 (noche 6) — texto anterior: defer commiteado; hilo de dibujo perfilado (F-0047).**
  - **`PS2_DEFER_8X8` (F-0045/F-0046) commiteado en `9543bbe`**, verifier aprobado. Parche `defer-8x8.patch` (16.º de la cadena): sondas de
    `eerecomp --probes` (`config/probes.txt`, que `tools/run/ss-port.sh` copia a `games/saintseiya/probes.txt`) en `0x003136F0`,
    `0x00159AD0` y `0x00159D60`. Solo actúa con hilos: **toda corrida con `PS2_THREADS=1`**. Exactitud con el binario arreglado
    (`def0u`/`def1u`, `hdf0u`/`hdf1u`): mismos ciclos, 450/450 capturas iguales, `written meanwhile 0`. ABBA Shun ~47 → ~76 f/s en la pelea (cifra del parser roto; corregida a ~45 → ~74 en F-0046, error #40).
    Sigue opt-in. Recetas: `C:\ss-exp\patchbase\shun_run.sh` y `hyoga_run.sh <etiqueta> <cada-N>`. Binario:
    `C:\ss-exp\ps2-native-recomp\build\native-saintseiya\ps2run.exe` (se compila solo el host con `ninja -C build/native-saintseiya ps2run`).
  - **`PS2_PROFILE_DRAW` (F-0047), sin verifier ni commit:** `patches/ps2-native-recomp/profile-draw.patch` (17.º, `host/main.cpp` y
    `host/profile_win.cpp`; reproduce los dos con `patch -p1` desde que se le sacaron los `\r`, error #38; orden de la cadena en
    `patches/ps2-native-recomp/SERIES`), compilado. Corrida `profdraw` (pelea de Shun 5000–7000, con defer): el
    hilo de dibujo pasa **~79 % bloqueado en `wgpu` `Device::wait`** (espera a la GPU, un `wgpuDevicePoll(…, true)`), ~15 % de CPU propia
    (`write_packed_run` 5,5 %, `gpu::draw` 2,8 %, `tiles::Builder` 2,6 %). El "~99 % ocupado" es casi todo espera. Copia del binario anterior
    al parche 17: scratchpad de la sesión (puede no existir ya).
  - **Siguiente, en orden:** (1) verifier sobre `profile-draw.patch` + F-0047 + estos documentos (no `.claude/agents/runner.md`, del usuario)
    y commit. (2) Preguntar al usuario si `PS2_DEFER_8X8` va por defecto. (3) Saber **qué espera** de `gpu.cpp` es: candidatas `pump()` vía
    `wait_until` en `read_back` (ya recibe `caller_line`), `wait_gpu`, `wait_idle`, `profile_submit`, `blit_check`, y `finish_download`, más
    `trip_finish_map`. Opciones: más profundidad de pila en el perfilador para las muestras en `Device::wait`, o tiempo acumulado por sitio
    (contador barato, `PS2_WAIT_SITES=1`). Corrida igual a `profdraw` por el runner.
  - Queda abierto: otros lectores de los 256 B, otros modos, espera por tramo, el camino mixto (descarga normal con una diferida pendiente).
- **Sesión 2026-11-29 (noche 5) — texto anterior: defer arreglado tras el verifier; ver F-0046.**
- **Sesión 2026-11-29 (noche 3) — texto anterior: primer paso de (A) hecho, F-0045.**
  - Con Ghidra (`tools/ghidra/DecompileFunctions.java`, nueva, solo lectura; salida en `C:\ss-exp\decomp4`/`decomp5`): la lectura la pide
    `FUN_003136F0` (método `+0x10` de la tabla `0x004CBC50`; `sceGsExecStoreImage`), llamada desde `FUN_00159BD0` vía `FUN_00159B10`
    (doble búfer, índice en `obj+0x38`, búferes en `obj+0x80`/`obj+0x580`: coincide con las distancias medidas en F-0044). El consumidor es
    `FUN_00159AD0`: lee **un u32 enmascarado a 24 bits** (el píxel del punto) de la mitad pedida **en la llamada anterior**. Lo usan
    `FUN_001E1450` (resplandor) y `FUN_003433B0` (destello de 11 elementos) para subir o bajar en 0,1 una intensidad.
  - **Propuesta de override (sin hacer, para decidir con el usuario):** override de `FUN_003136F0` que encola la lectura sin esperar, y override
    de `FUN_00159AD0` que espera esa lectura y lee el píxel. No hace falta replicar la prueba Z. Antes: contar las llamadas a `FUN_003136F0`
    por fotograma contra las lecturas 8×8, buscar otros lectores de `obj+0x80`/`+0x580` y revisar los efectos de `sceGsSyncPath`/`CSR=2`/`D1_CHCR`.
  - Sin commit: `DecompileFunctions.java`, FINDINGS, HANDOFF y STATUS, más lo pendiente de la sesión anterior (abajo).
- **Sesión 2026-11-29 (noche 2) — texto anterior:**
  - **Paso (0) del replanteo hecho (F-0044, "Medido de qué es la espera que queda").** Parche de diagnóstico nuevo
    `patches/ps2-native-recomp/download-split.patch` (encima de la cadena de 12 + `trip-async`; reproduce `queue.hpp`, `queue.cpp` y `gs.cpp`
    actuales byte a byte, probado con `patch -p1`), compilado en el `ps2run.exe` actual. Sin verifier ni commit todavía.
  - Resultado: con el trip, **0 de 14 500 pedidos estaban listos al pedir**; el 90 % espera a que el hilo de dibujo termine el **mensaje GIF en curso**
    (4,5 ms de media) y el 8 % lo encuentra ocioso y espera ~13 ms (`decode` esperando el mapeo, sin separar). Despertar: 0,01–0,05 ms. Con la
    **config por defecto** el trip ni se usa (el 8×8 es de color): 30 ms por lectura, ~45 f/s en Shun.
  - **El usuario pidió revisar el método (2026-11-29): "te quedás trabado en lo mismo".** Lectura: llevo 8 parches afinando *cuándo* se entrega el
    8×8; el techo es bajo. Propuesta para elegir con el usuario, en orden:
    (A) **No leer** (lo más prometedor): encontrar la función que consume el 8×8 (se lee para el destello de lente, F-0043; origen probable cerca de
    `0x003136F0`, F-0040; quién toca la guarda: `0x00159B38`/`FUN_00159B10`) y ver qué calcula (p. ej. cuántos píxeles del sol pasan la prueba).
    Si es un conteo, un override puede pedirle a la GPU solo ese número (consulta de oclusión o un compute que lo sume) y dejarlo en el mismo lugar,
    exacto si se replica la regla.
    (B) Que el hilo emulación lea él mismo la copia mapeada y decodifique en un búfer propio (sin esperar al hilo de dibujo).
    (C) Atender pedidos dentro de `gif::render` entre primitivas.
  - **El usuario eligió (A) (2026-11-29).** Pros y contras discutidos:
    (A) único que puede quitar la espera entera (30 ms/lectura por defecto, ~9 ms con trip), sirve en cualquier GPU/API y para la Fase 5; contras:
    falta RE (qué calcula el juego, confianza media de que sea el destello), puede no ser replicable con una consulta de oclusión (haría falta un
    compute que sume), es específico del juego y la exactitud exige un modo `*_CHECK` contra la lectura real + capturas densas.
    (B) salta al hilo de dibujo (90 % de la espera), genérico; contras: solo con `PS2_COLOR_TRIP`, sigue limitado por la GPU (1–2 vblanks),
    riesgo de hilos en `gpu.cpp` y `decode` hay que reescribirlo con búfer propio. (C) barato y localizado; contras: gana ≤ ~4,5 ms, costo en
    el camino caliente, tampoco cubre la config por defecto. Plan B si (A) no es viable: (B).
  - **Primer paso de (A):** desde `0x00159B38`/`FUN_00159B10` (quién toca la guarda) y `0x003136F0` (F-0040), en Ghidra (skill `ghidra-headless`;
    pseudocódigo fuera del repo, en `C:\ss-exp\decomp*` carpeta nueva), encontrar quién pide la lectura 8×8 (el `BITBLTBUF`/`TRXDIR=1` del
    destino `obj+0x80`/`obj+0x580`) y quién lee esos bytes después, y qué calcula con ellos. Anotarlo en FINDINGS (skill `re-findings`) con
    confianza. Recién después decidir el override.
  - Pendientes que siguen: verifier sobre `trip-async.patch` + `download-split.patch` + documentos, y commit; segundo ABBA; Hyoga.
- **Sesión 2026-11-29 (madrugada) — texto anterior:**
  - F-0043 verificado y commiteado (`d162422`). El verifier frenó una frase sin medir sobre PCSX2 (error #35). Corrida nueva `cc2sh`
    (caché 2 + `PS2_CACHE_CHECK=1`, Shun): 0 aciertos distintos.
  - **Lectura sincrónica más barata, en curso (F-0044, sin medir todavía):** el runtime ya tiene el "depth trip" (`gs.cpp`, `namespace trip`).
    El hilo de dibujo copia en la GPU las páginas de la lectura en su lugar del orden de dibujo y deja la RAM del juego bajo página de
    guarda (4 KiB). El hilo de emulación no espera, y solo espera si algo toca esa memoria. Es exacto por construcción, pero hoy acepta
    solo profundidad en páginas enteras. **Hecho:** `PS2_COLOR_TRIP=1` (opt-in) lo extiende a rectángulos de color PSMCT32/16/16S
    (la copia es el rango de páginas que contiene el rectángulo; nunca se "restaura" por subida). Parche nuevo
    `patches/ps2-native-recomp/color-trip.patch`: va **encima** de `trace-download-details.patch`, mismo `gs.cpp`. Compilado
    (runtime + juego, `grep -c PS2_COLOR_TRIP ps2run.exe` = 1). **Sin correr.**
  - **Pasos 1 (correr `PS2_COLOR_TRIP=1` en Shun y comprobar la identidad) y 3 (ver quién toca la guarda) hechos (F-0044); el 2 son las capturas densas y la medición ABBA:** corridas `ctsh` y `ctwho`. Identidad igual (`53084172997`/`11169551`), pero
    **14 700 de 14 701 lecturas se tocan antes de que llegue el hilo de dibujo: no hay ganancia.** Quién toca: el `lbu` de
    `0x00159B38` lee `obj+0x38` (el índice de doble búfer de `FUN_00159B10`), en la misma página de 4 KiB que el destino (`obj+0x80` /
    `obj+0x580`), nunca dentro de los bytes leídos. Diagnóstico nuevo `PS2_TRIP_WHO=1` (parche `trip-who.patch`, encima de
    `queue-changes` y `color-trip`; compilado en el `ps2run.exe` actual).
  - **El usuario eligió (a) (2026-11-29).** Hecho: lectura del código para ver quién lee la RAM del juego (`g_ram`), sin medir. Los hilos de
    VU y de dibujo trabajan sobre **copias**: `queue::post` copia el contenido, `gif::out` publica copias y `dmac::deliver` pasa el dato al
    VIF en el hilo de emulación. El IOP y SIF corren en el hilo de emulación (`sync_iop`). Los estados guardados también. Sonido, registro
    y vigilancia no leen `g_ram`. LiveEe (`ee_live.cpp`) lee solo ventanas de código. Conclusión (media, lectura de código): solo el hilo de
    emulación lee los bytes de una lectura.
  - **Diseño de `PS2_TRIP_STEP=1` (diagnóstico opt-in), sin escribir:**
    - `queue.cpp`: el manejador devuelve 0/1/2 (no es mío / seguir / paso). Con 2 se pone `EFlags |= 0x100` y se guarda la página en un
      `thread_local`. En `EXCEPTION_SINGLE_STEP` con esa página se borra TF y se llama a un `on_guard_step` de `gs.cpp`.
    - `gs.cpp` `on_fault`: si el hilo es el de emulación y la dirección cae fuera de `[lo-32, hi+32)` de todas las lecturas armadas de la
      página (32 B de margen por accesos anchos), se abre solo esa página y se devuelve 2. Si no, se resuelve como hoy.
    - `on_guard_step`, con `g_mutex`: vuelve a cerrar la página solo si alguna lectura `kArmed` o `kResolving` todavía la cubre (quien
      resuelve la abre con `g_mutex`, así que no hay carrera).
    - Medición: guardar `frame_count()` en `Armed` al armar. Al resolver, histograma de fotogramas transcurridos (0/1/2/3/4+), si
      `g_slots[k].ready == id` ya antes de `fetch` (sin espera) y la causa (toque dentro, `touch()` por una descarga, conflicto en `arm`).
      Imprimirlo en `report()`. Comparar la espera con `PS2_WAIT_STATS`.
    - `gs.cpp` está en CRLF: editar con un ayudante que respete el fin de línea, y exportar el parche en LF.
  - **Hecho (2026-11-29):** implementado como `patches/ps2-native-recomp/trip-step.patch` (encima de `trip-who`; la cadena de 10 parches
    reproduce los archivos byte a byte), compilado (`grep -c PS2_TRIP_STEP ps2run.exe` = 1). Salida: líneas `[trip-step]` cada 1000
    resoluciones (acumuladas; edad en **vblanks**, no fotogramas del juego).
  - **Medido (F-0044, corridas `tsh` con paso y `ctws` sin él, ambas con `PS2_WAIT_STATS=1`):** identidad igual. De 14 000 resueltas,
    13 293 las resuelve el **conflicto al armar la lectura siguiente en la misma página** (0–1 vblank) y 707 el toque de los bytes,
    casi todas a **2 vblanks**. ~~En ninguna el hilo de dibujo ya tenía el dato~~ (inválido, error #36). Espera por descarga 9,17 contra 14,26 ms/fotograma
    (72,6 contra 61,0 f/s), una corrida de cada una, sin ABBA: no probado. Commiteado en `637bda4`.
  - **Hecho:** verifier aprobó `trip-step.patch` y quedó commiteado (`637bda4`). Conflicto por **bytes** en `arm` (solo con `PS2_TRIP_STEP=1`)
    en el parche nuevo `trip-bytes.patch` (encima de `trip-step`; con la cadena de 11 parches sale el `gs.cpp` actual byte a byte). Compilado:
    `ps2run.exe` es más nuevo que `gs.cpp`. **Medido `tsh2` (F-0044):** identidad igual. Por armado 13 220, con 8816 y 4404 a 0 y 1 vblank,
    **idénticas a `tsh`**. Por toque 780.
  - **Hecho (pedido del usuario): `trip-slots.patch`** (encima de `trip-bytes`; `gs.cpp` y `gpu.hpp`; con la cadena de 12 parches salen los
    archivos actuales byte a byte). `gpu::kTripSlots` = 16 (máximo). `PS2_TRIP_SLOTS` (1–16, por defecto 4). Causa nueva `full`. Además
    **corrige el contador "drawing thread had it already"**: daba 0 por construcción (error #36; ahora usa `Slot::reached`). Medido
    `tsr4`/`tsr16` (tabla en F-0044): las 13 220 eran **todas slots llenos**. Con 16 slots la mayoría se resuelve por toque, a 1 vblank, y
    en más del 99 % el hilo de dibujo **ya había llegado**. Aun así la espera por descarga es de 8,6 y 11,5 ms por fotograma.
  - **Hecho (2026-11-29, tarde):** verifier sobre `trip-bytes`/`trip-slots` → solo correcciones de documentos, hechas; commit `d7e5141`.
    **`trip-async.patch`** (`PS2_TRIP_ASYNC=1`; `gpu.cpp`, encima de la cadena de 12; reproduce el `gpu.cpp` actual): `trip_save` copia
    también a un búfer mapeable y pide el mapeo; `trip_read` espera solo ese envío. Compilado (`grep -c PS2_TRIP_ASYNC ps2run.exe` = 2).
    `tac` con `PS2_TRIP_ASYNC_CHECK=1`: identidad igual, 13 000 comparadas, 0 distintas (F-0044). ABBA de velocidad en curso:
    `aba1`/`aba2` sin async, `abb1`/`abb2` con async; config de `tsr16`; receta en `scratchpad/shun.sh` (= la de Shun de abajo).
    **ABBA medido (tabla en F-0044):** con async la espera por descarga baja de 9,3 a 5,2 ms por fotograma (16,1 → 12,4 ms/fotograma de reloj); las dos B
    quedan por debajo de las dos A, pero hay deriva entre corridas: confianza media.
    **Replanteo (2026-11-29, cuenta sin corrida nueva):** en `tac`, `trip_read` esperó 259 ms en total en ~6000 vblanks, unos 0,04 ms
    por vblank. Pero la espera por descarga sigue en 4–6 ms por fotograma. Entonces **lo que queda ya no es la GPU**. Hipótesis sin medir:
    (a) la emulación espera a que el hilo de dibujo, ocupado en otro lote, atienda el pedido (`serve_all`); (b) son descargas que no
    van por el trip. Pruebas: separar la espera de `fetch` de la de las otras descargas, y que el hilo de dibujo decodifique **sin
    esperar el pedido** cuando el mapeo está listo (marcar `ready` antes), para que `fetch` no espere. A más largo plazo: averiguar qué
    calcula el juego con esos 8×8 (destello de lente, según F-0043) y si un override de la función que los consume evita la lectura.
    **Pendiente, en orden:** (0) la medición del replanteo, antes del segundo ABBA. (1) verifier sobre `trip-async.patch` y los documentos, y commit. (2) Un segundo ABBA. (3) Lo mismo con la
    configuración por defecto (solo `PS2_TRIP_ASYNC`, sin `PS2_TRIP_STEP` ni `PS2_COLOR_TRIP`) y en Hyoga. (4) Capturas densas
    (1 cada 20 fotogramas) antes de pensar en activarla por defecto.
  - **Siguiente (texto anterior):** (1) `verifier` sobre `trip-bytes.patch`, `trip-slots.patch`, F-0044 (incluida la corrección de lo commiteado en
    `637bda4`), error #36, HANDOFF y STATUS; después commit (**hecho**). (2) Lo que queda es la lectura GPU→host sincrónica de `fetch` → `decode` →
    `gpu::trip_read` (`flush_all` + `submit` + `read_back`). Idea: empezar un mapeo asíncrono de la copia apenas termina `trip_save`, en
    `on_download`, para que esté lista cuando el juego toca los bytes (1–2 vblanks después). Medir con `PS2_WAIT_STATS` y ABBA. (3) Sin explicar:
    los toques pasados por paso varían entre corridas iguales (974 020, 2 831 892 y 3 395 203). La opción (b), abandonar F-0044, sigue abierta. Detalles menores del verifier, sin arreglar: `PS2_TRIP_SLOTS` no numérico queda en 1 (no en 4) y el comentario "all four in use" de `arm` quedó viejo.
  - Comando de `tsh`: el de Shun de abajo con `SS_THREADS=1 PS2_THREADS=1 PS2_COLOR_TRIP=1 PS2_DEPTH_TRIP_LOG=1 PS2_WAIT_STATS=1
    PS2_TRIP_STEP=1 bash tools/run/ss-run.sh tsh 9000 1000 ...`; `python tools/perf/wait_stats_summary.py C:/ss-exp/runs/tsh/run.log --from-frame 5000 --to-frame 7000`.
  - Referencia externa (pedida por el usuario): `github.com/matpdev/SaintSeiyaRecomp`, port de *The Hades* (SLES-54162/SLPS-25744)
    con recompilador propio (MIT), Vulkan por SDL3, VU1 a código nativo, IOP mixto (SPU2 emulado), 60 Hz interpolado, 16:9. Versiona
    `generated/` (nosotros no). Sin cifras de f/s publicadas. Solo ideas: no copiar código sin revisar la licencia.
  - (Texto anterior:) (a) dejar pasar los accesos fuera de los bytes de la lectura (abrir la página, un paso de
    instrucción con la bandera TF, volver a cerrarla) y medir cuántos fotogramas después lee el juego los bytes mismos. Antes hay que
    comprobar qué otros hilos leen la RAM del juego (exactitud). (b) Abandonar F-0044 y seguir con los pendientes de abajo. El paso 2
    (capturas densas y ABBA) solo tiene sentido si (a) da lecturas no esperadas.
- **Sesión 2026-11-29 (noche):**
  - **`PS2_CACHE_FRAMES=5` descartado como valor por defecto (F-0043).** Nuevo `PS2_CACHE_CHECK=1` (parche `trace-download-details`):
    en cada acierto de la caché compara con la lectura real y le da al juego el dato cacheado. Seiya `ccsy` 1207/1500 aciertos
    distintos, Shun `ccsh` 1270/1500, Hyoga `cchy` 0; ciclos y 5/5 capturas iguales. Con una captura cada 20 fotogramas (Shun, `dn2`
    caché 2 contra `dn5` caché 5): **10 de 450 distintas**, se ve el destello de lente del sol con el sol tapado. La caché 2 (por
    defecto) da el dato real en Shun (`cc2sh` con `PS2_CACHE_CHECK=1`: 0 distintos). Que PCSX2 dé lo mismo es suposición, sin correr. Error #34 anotado.
  - Para recuperar ese ×1,8 sin cambiar el resultado: abaratar la lectura sincrónica (hoy espera a que la GPU termine todo, F-0028),
    p. ej. leer el 8×8 apenas se dibuja lo que lo afecta. Sin investigar.
- **Sesión 2026-11-29 (tarde):**
  - Tercera escena validada (F-0041, Hyoga contra Hyoga, segundo escenario; receta en F-0041): identidad igual en todas las
    configuraciones; velocidad ABBA ×2: 103,2 → 132,8 f/s (×1,29; escena más liviana; pocas muestras).
  - **Hecho (F-0042):** `PS2_VIF_MASKED_FAST`, `PS2_VIF_SPLIT` y `PS2_EFU_MEMO` activas por defecto (`=0` las apaga). Compilado;
    sin variables las 3 escenas dan los ciclos, arranques de VU1 y 5/5 capturas de sus referencias (`dsy`=`c90`, `dsh`=`v2_R`,
    `dhy`=`h3ref`); con `=0` (`ohy`) también, sin marcas `[efu-memo]`/`[vif-check]`; sin variables (`mhy`) las marcas aparecen.
    `vif-fast-paths.patch` y `vu-efu-fast.patch` regenerados. Referencias nuevas para comparar: estas corridas en `C:\ss-exp\runs`.
    El comentario de `vif.hpp` (`vif-split.patch`) todavía dice `PS2_VIF_SPLIT=1:` (solo texto; no se tocó para no recompilar).
  - Hook nuevo `.claude/hooks/context_guard.py` (PostToolUse + Stop): al pasar `SS_CONTEXT_LIMIT` (120 000 tokens por defecto, `0`
    lo apaga) pide actualizar HANDOFF/STATUS y avisar al usuario que haga `/clear`; una vez por sesión y evento. Prueba
    `tests/test_context_guard.py` (7 casos OK). Verifier: aprobado tras corregir dos líneas de STATUS que seguían diciendo opt-in; commiteado con F-0041 y F-0042.
  - Pendientes de la fase sin tocar: PCSX2 para `PS2_CACHE_FRAMES`; nombres de F-0040 en `config/symbols/` y origen de las lecturas 8×8
    (`0x003136F0`); otros modos (Historia, Zodiac Holiday) y sus programas de VU; ventana y mando.
- **Siguiente paso recomendado:** (hecho: `PS2_CACHE_FRAMES` no va por defecto, F-0043). Elegir con el usuario entre: investigar una
  lectura sincrónica más barata (recupera velocidad sin cambiar la imagen) o seguir con lo de abajo. Luego: aplicar en `config/symbols/`
  los 3 nombres con cadena de F-0040 y comprobar si `0x003136F0` origina las lecturas 8×8. Fase 5 (decisión del usuario): que el
  juego no se rompa a más de 60 fps (interpolar el dibujo con la lógica a 50 Hz).

## Cómo trabajar con el runtime (`C:\ss-exp\ps2-native-recomp`, fuera del repo)
- **Los cambios al runtime se versionan como parches** en `patches/ps2-native-recomp/` (`git diff -- <archivos> > <parche>` y
  comprobar con `git -C /c/ss-exp/ps2-native-recomp apply --check -R <parche>`). Parches: `trace-dispatch-entries`, `trace-download-details`
  (registros + `PS2_CACHE_FRAMES` + `PS2_PICTURES_AHEAD`), `profile-vu-thread` (`PS2_PROFILE_VU`, `PS2_PROFILE_PCS`), `vif-fast-paths`
  (todo `vif.cpp`: UNPACK rápido, sin copias, MPG, reparto), `vif-split` (`vif.hpp`, `gif.cpp`, `system.cpp`), `queue-changes`
  (`role()` inline y el tipo `kVif1Act`), `vu-efu-fast` (`vu_ops.hpp` + prueba `tests/test_efu_squares.cpp`), `color-trip`
  (`PS2_COLOR_TRIP`; `gs.cpp`, encima de `trace-download-details`), `trip-who` (`PS2_TRIP_WHO`; `queue.*` y `gs.cpp`, encima de
  `queue-changes` y `color-trip`), `trip-step` (`PS2_TRIP_STEP`; `queue.*` y `gs.cpp`, encima de `trip-who`), `trip-bytes` (conflicto por bytes con `PS2_TRIP_STEP`; `gs.cpp`, encima de `trip-step`), `trip-slots` (`PS2_TRIP_SLOTS`, causa `full`, contador `reached`; `gs.cpp` y `gpu.hpp`, encima de `trip-bytes`). **Orden de aplicación** (probado con `patch -p1` sobre un `git archive` LF, 2026-11-29): `trace-dispatch-entries`,
  `trace-download-details`, `profile-vu-thread`, `vif-fast-paths`, `vif-split`, `queue-changes`, `vu-efu-fast`, `color-trip`, `trip-who`, `trip-step`, `trip-bytes`, `trip-slots`.
  Los parches van en LF: el árbol de `C:\ss-exp` está en CRLF (`core.autocrlf=true`), así que hay que quitar los `\r` del `git diff` al exportar.
- **Recompilar tras tocar el runtime (error #31):** `ninja -C build/runtime-native-411970388 ps2runtime` y luego
  `ninja -C build/native-saintseiya ps2run` (el del juego NO ve el runtime), y comprobar con `grep -c "<texto nuevo>" ps2run.exe` o
  `[ ps2run.exe -nt <fuente> ]` antes de correr. Tocar `vu_ops.hpp` recompila ~6 unidades del juego (~30 s).
- **Medir velocidad:** sin capturas (`SS_THREADS=1` quita `--frames-dir`; con `--frames-dir` el hilo de dibujo copia 1 MiB por
  fotograma: error #32) y con hilos (`PS2_THREADS=1`). `PS2_WAIT_STATS=1` + `python tools/perf/wait_stats_summary.py <run.log>
  --from-frame 5000 --to-frame 7000` da f/s, esperas por tipo y CPU del hilo de emulación. **Comparar solo intercalado (ABBA) dentro
  de una tanda**: las cifras absolutas variaron ~50 % entre tandas (estado del equipo).
- **Identidad:** las líneas `[ee] stopped after ... cycles` y `[vif1] ... programs started on VU1` del `run.log`, y sha256 de capturas
  con `--frame-at`. Referencias: pelea Seiya (c90: `53084173586` ciclos, `10442606` arranques), escena variante (`44236810771`,
  `8927308`), Shun contra Shiryu (`53084172997`, `11169551`), Hyoga contra Hyoga (`53084172376`, `13496502`). Desde F-0042 las corridas
  sin variables ya llevan `MASKED_FAST`, `SPLIT` y `EFU_MEMO`.
- **Herramientas de perfil:** `PS2_PROFILE`/`PS2_PROFILE_VU` + `PS2_PROFILE_FROM/TO` (+ `PS2_PROFILE_PCS=<n>` para direcciones calientes;
  desensamblar con `llvm-objdump --start-address=<0x140000000 + rva>`), `tools/perf/thread_cpu.ps1` (CPU por hilo),
  `PS2_GPU_PROFILE`, `tools/perf/gpu_profile_sum.py`, `tools/perf/wgpu_time_windows.py` (tiene ~16–18 % de sobrecosto: solo cocientes).
- **PCSX2:** `tools/perf/pine_counter.py --seconds 60` lee el contador `0x003E5AF0` por PINE (`EnablePINE = true` ya está en `PCSX2.ini`);
  turbo con Tab. Medido: ~84 f/s de media en 60 s de pelea (F-0030), escenas no alineadas.

## Cómo correr rápido
`bash tools/run/ss-run.sh <etiqueta> <cuadros> <captura-cada-N> --press cuadro:boton[:duracion] ...` (**un `--press` por entrada**:
error #30). Deja `C:\ss-exp\runs\<etiqueta>\{shots, trace.txt, run.log}`. Capturas concretas: `--frame-at N` (repetible).
- **Hasta el título:** `300:start 600:cross:8 900:cross:8 1000:up:6 1060:cross:8 1200:up:6 1260:cross:8 1500:cross:8 1800:cross:8`.
- **Pelea Seiya contra Shiryu:** lo anterior + `2100:start:12 2700:right:10 2900:cross:10` y `cross:10` cada 250 fotogramas desde 3150
  hasta 8650 (✕ en 3650 = DUELING 1P vs COM, 3900 = santo propio, 4150 = rival, 4400 = escenario; pelea desde ~4900).
- **Pelea Shun contra Shiryu:** igual hasta `3650:cross:10`, luego `3870:right:6 3920:right:6 3970:right:6 4100:cross:6 4200:right:6
  4260:right:6 4350:cross:6 4450:right:6 4510:right:6 4620:cross:6` y `cross:10` cada 250 desde 4900 hasta 8650.
- En SELECT SAINT `right`/`left` mueven el cursor solo tras la animación de entrada (~fotograma 3850); `up`/`down` no. Santos vistos:
  Seiya, Shiryu, Hyoga, Shun. Hojas de capturas: `python tools/run/contact_sheet.py <shots> <salida.png> --frames ...` (fuera del repo).
- Antes de medir un modo nuevo, re-explorar con `ss-port.sh --rounds 1 --frames N --press ...` para compilar sus programas de VU.

## Decompilación (experimento, F-0040)
`tools/ghidra/FindRenderFunctions.java` exporta pseudocódigo de las funciones gráficas (salida fuera del repo: `C:\ss-exp\decomp3\`);
10 reescritas en `C:\ss-exp\decomp_clean\render10.c` (**nunca al repo**: código derivado del juego). ~11 min, ~15 000 tokens de
contenido nuevo; 7 de 10 son de libgraph. Métricas en `docs/experiments/decomp-10-funciones.md`.

## Trampas ya pagadas (no repetir)
- **PowerShell 5.1**: sin `&&` ni `?:`; comillas que se pierden al llamar programas nativos; mensajes de commit multilínea con archivo y
  `git commit -F`. Los `.py` auxiliares, en el scratchpad (rutas Windows; `/tmp` de Git Bash no lo ve Python).
- **Archivos CRLF del runtime** (`vif.hpp`, etc.): reemplazos con un ayudante que detecta el fin de línea.
- **Ghidra**: procesador `r5900:LE:32:default`; rutas relativas a la raíz; nunca reimportar; sale con 0 aunque un script falle (leer
  `-log`); no crea referencias al hardware (no está en su mapa de memoria).
- **El perfilador** se engancha al hilo que corre el callback de vblank si `PS2_PROFILE_FROM` > 0 (error #33): comprobar la identidad
  del hilo por las funciones del perfil.
- **`runner`** (Haiku): darle el comando exacto y qué cifras devolver; a veces etiqueta mal una corrida u olvida cronometrar: pedir que
  lo diga y descartar. El `verifier` no ejecuta nada.
- No borrar en `C:\ss-exp\decomp*` desde la herramienta (ruta protegida): usar carpetas nuevas.
- Capturas, ISO, ELF, IRX, `generated/`, `.ppm`, código decompilado: nunca al repo.

## Decisiones del usuario (no volver a preguntar)
- Referencia: volcado limpio propio (`config\reference.json`). Base: `ps2-native-recomp`; de BT3-Recomp solo ideas.
- Pruebas en Windows, Linux y Android arm64; sin Mac. 60 fps / >60 fps sin romper el juego: Fase 5, tras 50 Hz idéntico a PCSX2.
- `config/functions.csv` se versiona (sin datos personales; se regenera solo con `tools/ghidra/rebuild.ps1`).
- Exprimir el rendimiento al máximo (incluido cambiar código del runtime), con pruebas de identidad para cada cambio.
- Equipos viejos (HD 4000 sin Vulkan): sin Vulkan ni D3D12 solo queda el renderizador por software (~2–5 f/s); compilar sin AVX2
  (`PS2_AVX2=0`) para CPUs como Ivy Bridge. No es objetivo ahora.

## Pendiente del usuario
- (opcional) `PowerShell` en el matcher de `guard_bash.py`.
- `.claude/agents/runner.md` sigue sin commitear (no lo toqué: es del usuario).
- **F-0084 (2026-12-02, Paso B cerrado, `submit-early` NO se integra):** parche candidato `patches/ps2-native-recomp/submit-early-batch-aware.patch` (comentado en `SERIES`, se aplica despues de `submit-early.patch`): corta de inmediato salvo que el lote abierto lea memoria que escribe (entonces espera al cierre natural). Exacto 450/450 en Hyoga y Shun, Shun +9,63 % (ABBA 4+4), **pero Hyoga con `SS_THREADS=1` pierde el dispositivo de GPU en 5 de 5 corridas (N=2000) y tambien con N=4000 (mas tarde)**; sin `SS_THREADS` no cayo; la base no cae; Windows no registra TDR. Cambios del arbol `C:\ss-exp\ps2-native-recomp` (`gpu.cpp`) estan aplicados (comportamiento por defecto intacto, `PS2_GPU_SUBMIT_EVERY` apagado); base previa en `C:\ss-exp\patchbase\sebatch_pre`. **Siguiente**: (a) decidir si se investiga la perdida de dispositivo (hipotesis: carrera o agotamiento de recurso al multiplicar los envios; falta medir memoria de video y probar `PS2_THREADS=1 SS_THREADS=1` con N muy alto/bajo) o (b) seguir con el Paso C (`PS2_FAST_GFX`). Falta tambien medir la memoria sin `PS2_VU_RECORD` en modo con hilos.
- **F-0085 (2026-12-02, `submit-early` integrado en `SERIES`, APAGADO por defecto):** la caída de Hyoga era memoria sin limite (sin tope 6 458 MB y «Not enough memory left» en el fotograma 6917; con tope 1 050 MB), no el «modo con hilos» (`SS_THREADS=1` solo quita las capturas). Parche final `submit-early-batch-aware.patch` (al final de `SERIES`): corte inmediato salvo lote que lee lo que escribe, tope de envios en vuelo (`PS2_SUBMIT_EARLY_INFLIGHT`, 8) y corte solo si hubo una descarga en los ultimos 4 fotogramas (`PS2_SUBMIT_EARLY_WINDOW`; `PS2_SUBMIT_EARLY_ALWAYS=1` quita el filtro). Con `PS2_GPU_SUBMIT_EVERY=2000`: 450/450 en Hyoga y Shun, Shun +8,83 %, Hyoga -1,14 % (ABBA 4+4). **Decision pendiente del usuario: activarlo por defecto (+8,83 % Shun, -1,14 % Hyoga) o dejarlo opt-in.** Bases del parche en `C:\ss-exp\patchbase\sebatch_pre`. **Siguiente**: Paso C (`PS2_FAST_GFX`, medir antes `nearest` real contra primer tap en Shun) y Paso D.
- **F-0086 (2026-12-02, Pasos C y D hechos):** el usuario aprobó `submit-early` activo por defecto (`PS2_GPU_SUBMIT_EVERY` 2000; 0 lo apaga) y el perfil rápido opcional `PS2_FAST_GFX=1` (`lvl0` + `nowrap` + tap más cercano real; overrides `PS2_FAST_LVL0`, `PS2_FAST_NOWRAP`, `PS2_FAST_NEAREST`). Parches `submit-early-batch-aware.patch` (regenerado) y `fast-gfx.patch` (nuevo) al final de `SERIES`. Exactitud por defecto 450/450 (Hyoga y Shun, tambien con `=0` y con el perfil apagado). Perfil rapido: Shun +16,80 %, Hyoga +1,08 % (ruido), imagen distinta (dif. media 2,7–3,0 sobre 255; destellos mas angulosos; herramienta `tools/perf/ppm_diff.py`). Nada pendiente de decision. **Siguiente**: el ensamblado final de CPU (`vif-ring-parts.patch` + ThinLTO, aplazado por decision del usuario); recordar que `build-off` corresponde ahora a `SERIES` completo (con `fast-gfx.patch`). Errores 56–58 anotados en `docs/ERRORES.md`.
- **F-0087 (2026-12-02, release final):** `SERIES` completo con `vif-ring-parts.patch` activo (ya no esta comentado) y binario ThinLTO en `C:\ss-exp\ps2-native-recomp\build-thinlto\ps2run` (`build-off` sigue siendo `47df7a2`). Exacto por defecto: 450/450 y ciclos/VU1 iguales en Hyoga y Shun. Velocidad (ABBA 4+4 anterior→final): Shun 99,73→101,34 (+1,62 %), Hyoga 127,48→137,02 (+7,48 %). Con `PS2_FAST_GFX=1` (2+2): Shun ~119,9, Hyoga ~140,3, Seiya–Shiryu ~128,0 f/s. Tabla completa y limites en F-0087. Fase de rendimiento cerrada; no hay siguiente paso pendiente salvo nueva orden del usuario. Receta de ABBA entre binarios: `C:\ss-exp\patchbase\abba_bins.sh`.
- **F-0088 (2026-12-02, distribuible):** el binario para cualquier PC es `C:\ss-exp\ps2-native-recomp\build-sse42\ps2run` (`-O3 -msse4.2 -ffp-contract=off -flto=thin`, sin `-mavx2`; no se probo en una CPU sin AVX2). `SERIES` termina con `fast-skip8x8.patch` y `play-options.patch`. Opciones `--mode normal|fast` y `--fps native|unlocked` (`--help`, `docs/OPCIONES-DE-JUEGO.md`, linea `[play]` al arrancar). Exacto por defecto: 450/450 y ciclos/VU1 iguales en Hyoga y Shun. Modo rapido sobre normal (2+2): Shun +25,9 % (101,5 a 127,8), Seiya-Shiryu +24,8 % (107,0 a 133,6), Hyoga -1,0 % (ruido); con 2 procesadores logicos Shun 92,4 a 117,6. La omision del 8x8 sola da +5,6 % (Shun) y +3,1 % (Seiya) y NO elimina la espera restante (~0,8-1,1 ms): su origen sigue sin medirse. Recetas: `abba_args.sh` (argumentos de linea de comandos) y `abba_bins.sh` (entorno) en `C:\ss-exp\patchbase`. Sin tareas pendientes salvo orden nueva.
