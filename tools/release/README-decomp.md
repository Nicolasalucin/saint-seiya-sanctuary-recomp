# Saint Seiya: The Sanctuary (PS2, SLES-53201) — avance de la decompilación a C++20

![A mano](https://img.shields.io/badge/escritas%20a%20mano-{{HAND}}%20%2F%20{{TOTAL}}-blue)
![Bibliotecas](https://img.shields.io/badge/clasificadas%20como%20biblioteca-{{LIB}}%20%2F%20{{TOTAL}}-lightgrey)
![Pantalla de idiomas](https://img.shields.io/badge/pantalla%20de%20idiomas-{{SCREEN}}-brightgreen)

**¿Querés jugar?** El port jugable para Windows está en
**[saint-seiya-sanctuary-recomp](https://github.com/Nicolasalucin/saint-seiya-sanctuary-recomp)**.

Este repositorio muestra cuánto del ejecutable del juego está reescrito en C++20 legible. No es un juego que se compile solo:
se usa junto con el port, que traduce el ejecutable desde tu propia ISO.

*PS2 decompilation progress for Saint Seiya: The Sanctuary. Code comments and docs are in Spanish.*

## Avance

Las cifras se calculan con `tools/release/public_tree.py` al publicar; no son en tiempo real. El total ({{TOTAL}} funciones)
sale del mapa de Ghidra y es aproximado.

| Medida | Funciones | % | Barra |
|---|---|---|---|
| Escritas a mano en C++20 | {{HAND}} | {{HAND_PCT}} % | `░░░░░░░░░░░░░░░░░░░░` |
| Clasificadas como biblioteca (Sony SDK, CRI, libc, libm, libgcc) | {{LIB}} | {{LIB_PCT}} % | `██████░░░░░░░░░░░░░░` |
| Pantalla de selección de idioma | {{SCREEN}} | 100 % | `████████████████████` |

### Qué significa cada cifra
- **Escritas a mano:** reescritas por una persona o asistente y comparadas con la traducción automática de la misma función
  (mismas entradas al azar, mismas escrituras y llamadas). De las {{HAND}}, **{{TESTED}} se ejecutaron dentro del juego** en las
  pruebas; el resto solo pasó el comparador.
- **Clasificadas como biblioteca:** no son código decompilado. {{LIB_HIGH}} tienen evidencia propia (confianza alta) y
  {{LIB_ZONE}} se clasifican por caer en la zona de memoria de la biblioteca (confianza media).

| Biblioteca | Funciones |
|---|---|
{{LIB_TABLE}}

## Qué hay acá
| Ruta | Contenido |
|---|---|
| `src/overrides/overrides.cpp` | Las funciones escritas a mano |
| `docs/re/PROGRESO.md` | Tabla de funciones, nombres y confianza |
| `docs/re/LIBRARIES.csv`, `docs/re/TRIAGE.csv` | Mapa de bibliotecas y clasificación de las {{TOTAL}} |
| `docs/formats/` | Formatos de los datos del disco |
| `config/symbols/`, `config/functions.csv` | Nombres y mapa de funciones |

Los nombres con prefijo `maybe_` son hipótesis.

## Lo que no hay acá
Ni la ISO, ni el ejecutable, ni texturas, audio, video ni los textos del juego (las notas de formatos nombran algunas
técnicas y sonidos para identificarlos). Tampoco el código generado automáticamente por la
traducción o por los lotes de reemplazos.

## Aviso
Proyecto de aficionado, sin relación ni respaldo de los titulares de *Saint Seiya* o del juego. Licencia GPL-3.0 (`LICENSE`)
para lo escrito en este proyecto; los derechos sobre el juego original son de sus titulares.
