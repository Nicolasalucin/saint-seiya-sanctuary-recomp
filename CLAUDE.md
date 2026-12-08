# Saint Seiya: The Sanctuary — Port nativo por recompilación estática

Port de la versión PS2 SLES-53201 a Windows / Linux / macOS, después Android y al final online.
Base: `ps2-native-recomp` (MIT, decisión del usuario del 2026-11-28; ideas de BT3-Recomp y PS2Recomp, ambos GPL-3.0). Este repo es GPL-3.0.

## Reglas que NUNCA se rompen
1. Publicar la decompilación (código recompilado/decompilado) queda a decisión del usuario. Siguen fuera del repo los ELF, IRX,
   assets, audio, video y capturas del juego; todo eso se genera al compilar desde la ISO del usuario.
2. No se edita a mano el código generado (`generated/`). Los cambios van como override en `src/overrides/`
   o como parche versionado en `patches/`. Si el hook te bloquea una edición, la respuesta correcta es
   crear el override, no buscar otra forma de escribir el archivo.
3. Nada está "arreglado" sin una prueba que lo demuestre (ver skill `verify-pcsx2`).
4. No inventes nombres de funciones, structs ni formatos. Todo hallazgo de ingeniería inversa se anota
   en `docs/re/FINDINGS.md` con evidencia y nivel de confianza (skill `re-findings`).
5. Antes de suponer algo sobre el hardware de PS2, consultá la skill `ps2-hardware`.

## Errores: registrarlos y evitarlos
Todo error propio se anota en `docs/ERRORES.md` en cuanto se descubre (qué pasó, qué costó, cómo se evita). Antes de afirmar una cifra o de commitear,
repasar la lista corta de ese archivo.

## Cómo trabajar
- Al empezar o retomar: leé `docs/STATUS.md` (el hook de inicio te lo muestra) y seguí la fase actual.
- Un problema a la vez. Para bugs, usá la skill `debug-loop` y llevá el registro de hipótesis.
- Las tareas mecánicas van a subagentes baratos:
  - `re-scribe` (Haiku): renombrar funciones en lote, completar tablas, documentar.
  - `log-summarizer` (Haiku): resumir logs largos de build o de runtime.
  - `verifier` (Sonnet): revisa un cambio sin haber visto cómo se hizo.
- Al terminar una tarea, actualizá `docs/STATUS.md` (el hook de cierre te lo recuerda).

## Estructura
```
iso/              ISO del usuario (ignorada por git)
extracted/        archivos extraídos de la ISO (ignorado)
ghidra_project/   proyecto Ghidra (ignorado)
generated/        C++ generado por ps2xRecomp (ignorado, NO editar)
build/            salida de CMake (ignorado)
config/           referencia de la imagen, manifiesto, símbolos, mapa de funciones (functions.csv)
src/overrides/    reemplazos de funciones a mano (HLE, fixes)
src/runtime/      extensiones del runtime (GS, audio, pad, saves)
patches/          parches versionados sobre el upstream
tools/            scripts de build, Ghidra, pruebas y comparación
tests/            pruebas automatizadas y golden data (hashes, no imágenes del juego)
docs/             PLAN.md, STATUS.md, re/FINDINGS.md, formats/
```

## Comandos (completar en la Fase 0)
- Verificar imagen contra Redump: `python tools/iso/verify.py --iso <ruta.iso>` (sin `--iso` usa la única .iso de `iso/`)
- Extraer ISO + manifiesto: `python tools/iso/extract.py --iso <ruta.iso>` (`--all` copia también los archivos grandes; `--update` reescribe el manifiesto)
- Revisar entorno: `python tools/setup/doctor.py`
- Instalar dependencias (Windows): `powershell -ExecutionPolicy Bypass -File tools/setup/install-deps-windows.ps1 [-Install]`
- Ghidra headless: ver skill `ghidra-headless`. Importar y analizar (una vez, ~4 min): `powershell -ExecutionPolicy Bypass -File tools/ghidra/import.ps1`. Aplicar `config/symbols/` y exportar funciones: `powershell -ExecutionPolicy Bypass -File tools/ghidra/export.ps1` (genera `config/functions.csv` y `build/functions.toml` sobre el proyecto actual: sirve para explorar). **El `config/functions.csv` versionado se genera SOLO desde cero con `tools/ghidra/rebuild.ps1`** (un proyecto con símbolos aplicados en tandas puede diferir; se vio una fila distinta).
- Recompilar (traducir el ejecutable a C++ y compilar el port, en Git Bash): `SS_ISO=/c/ruta/imagen.iso bash tools/run/ss-port.sh [--rounds N]` (usa ps2-native-recomp en `C:\ss-exp`, fuera del repo; lo generado no se versiona)
- Compilar: `cmake -S . -B build -G Ninja && cmake --build build`
- Correr con entrada scriptada y traza (sin recompilar, ~10 s por 3000 fotogramas): `bash tools/run/ss-run.sh <etiqueta> <cuadros> <captura-cada-N> --press cuadro:boton[:cuadros] ...` (receta hasta el título en `docs/HANDOFF.md`)
- Cobertura del mapa de funciones: `python tools/re/coverage_check.py --csv config/functions.csv --trace <traza> --strict`
- Pruebas (sin datos del juego): `python -m unittest discover -s tests -p "test_*.py"` (167 casos hoy; la corrida real de paridad de `--smooth-fps` solo con `SS_SMOOTH_PARITY=1`, necesita el juego preparado)
- Launcher (ImGui + SDL2, `launcher/`): bajar ImGui `python tools/launcher/fetch_imgui.py`; compilar y probar `powershell -ExecutionPolicy Bypass -File scripts/build-windows.ps1 [-Sdl2 <carpeta de SDL2>]` (ctest 3/3: núcleo, lanzador de procesos y mapeos de mando con SDL; más las pruebas de Python). Pestañas Jugar (verificar/extraer la ISO, perfiles, modo, FPS, idioma, ventana o pantalla completa, pantalla ancha), Controles (teclado en el `keys.ini` junto a la memory card y mando por `SDL_GAMECONTROLLERCONFIG`) y Preparación (`tools/run/prepare-game.sh`: runtime, parches, traducción y compilación desde la ISO). Ajustes en el `.ini` que se le pasa (por defecto `launcher.ini`) y registro en `<ini>.log`. CI: `.github/workflows/ci.yml` (Windows x86-64, sin datos del juego)
- Binarios de `ps2run` (viven en el runtime fuera del repo): `build-sse42/ps2run` es el que sirve en cualquier PC x86-64 con SSE4.2 (`-O3 -msse4.2 -ffp-contract=off -flto=thin`), **pero NO se puede distribuir: enlaza el código del juego traducido** (F-0101), y `build/native-saintseiya/ps2run` el que deja `ss-port.sh`. Opciones: `--mode normal|fast` (`fast` NO es exacto), `--fps native|50|60|120|180|240|unlimited`, `--window`/`--fullscreen` (sin ninguna corre sin ventana), `--widescreen`, `--language`, `--disc`, `--game-dir`, `--memcard`; correrlo desde su carpeta (SDL2.dll)
- Inventario de la imagen (solo lectura, genera `build/inventory.json`): `python tools/re/inventory.py --iso <ruta.iso>`
- Experimento con ps2-native-recomp: ver `docs/experiments/phase0-ps2-native-recomp.md` (vive fuera del repo, en `C:\ss-exp`)

## Compact instructions
Al compactar (`/compact` o automático), conservá siempre:
- Las líneas base de exactitud: capturas MD5 450/450 (Shun contra `sfX`, Hyoga contra `hyD`), ciclos EE (Shun `53084172997`, Hyoga `53084172376`) y arranques de VU1 (Shun `11169551`, Hyoga `13496502`).
- El hash del último commit, qué parches de `patches/ps2-native-recomp/SERIES` están activos y cuáles comentados, y el cuello de botella actual de cada subsistema.
- Las restricciones vigentes: nada de `git push`, no commitear `.claude/agents/runner.md`, no tocar `CLAUDE.md` salvo permiso explícito, y verifier antes de commitear.

Descartá: tablas crudas de benchmarks, logs intermedios de compilación e hipótesis ya resueltas (sus resultados viven en `docs/re/FINDINGS.md`). Tras compactar o `/clear`, leé solo `docs/HANDOFF.md`.
