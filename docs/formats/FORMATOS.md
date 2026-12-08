# Formatos binarios de AFSDATA.AFS (verificados)

Conversor: `tools/extract/ps2_extract.py` (ver su docstring). Todo en little-endian.
Fecha de verificación: 2026-12-04 (escenarios y animación: misma fecha; rostro `NN_face.bin`, tapa del terreno, recorte de colisión y piezas de interfaz: 2026-12-05). Muestras: `tmp_unpacked/NNNN.bin` (índice del AFS);
los nombres salen de la tabla de nombres del AFS (48 B por entrada, nombre en los primeros 32).

## Resumen de firmas (8311 entradas)
| Firma (4 B) | Cant. | Qué es | Estado |
|---|---|---|---|
| `80 00 00 24` | 4119 | ADX (audio) | ver FINDINGS F-0009 |
| `FJF\0` | 1586 | contenedor con tabla de offsets | **verificado** |
| `CMPS` | 1514 | LZSS (F-0107); dentro hay FJF o GMI | **verificado** |
| `53 43 01 00` | 368 | guiones de escena `SC` (F-0107) | fuera de este doc |
| `TIM2` | 200 | textura TIM2 estándar | **verificado** |
| `03 02 05 20` (0x20050203) | 126 | `.glc` colisión / `.gli` localizadores / `kNN.bin` bloques | **verificado** |
| `19 03 04 20` (0x20040319) | 29 (+126 dentro de CMPS, +miles dentro de FJF) | malla con esqueleto (`.gmi`) | **verificado** |
| `BMC\0` | 27 | `.cmb` | sin identificar |

Las firmas `0x2003xxxx…0x2006xxxx` parecen fechas BCD (versión de formato): `0x20030818`,
`0x20040319`, `0x20040811`, `0x20050203`, `0x20060401`.

**Código de referencia:** el ejecutable **no compara** estas firmas. En
`ref/saint_seiya_codigo_completo.txt` no aparece ningún par `lui`/`ori` (en el C++ generado:
`static_cast<std::int32_t>(0xHHHH0000u)` seguido de `| NNNNNull` en decimal) para
`FJF\0` (0x00464A46 → `| 19014ull`), `TIM2` (0x324D4954), `CMPS`, `0x20040319`,
`0x20030818` ni `0x20040811`. Las únicas constantes `0x2004xxxx`/`0x2006xxxx` (líneas
~195541, ~443464, ~783859) son valores de versión que el código **escribe**
(`0x20040402`, `0x20064000`), no comprobaciones. Los cargadores leen offsets sin validar
la firma, así que el layout de abajo sale de los datos (contrastado en ≥ 2 archivos por tipo
y, para el conversor, en las 8311 entradas).

## FJF\0 — contenedor
```
+0x00 char[4] "FJF\0"
+0x04 u16     n           número de entradas
+0x06 u16     flags       0x0000 | 0x4000 | 0xC000 (vistos)
+0x08 u32     offset[n]   desde el inicio del FJF
      u32     offset_fin  SOLO si flags & 0x4000 (== tamaño del archivo)
```
- Entrada i = `[offset[i], offset[i+1])`; sin el bit 0x4000 la última llega hasta el final.
- Con flags = 0x4000 sigue una tabla `u16 id[n]` (0,1,2,… en los `msg*`/`skilllist*`).
- Se anida: una entrada puede ser otro FJF, un CMPS, un TIM, un GMI, etc.
- **Excepción:** los `.jnt` de escenarios (2048 B, flags 0x4000) tienen offsets que no caben
  en el propio archivo: son el índice de bloques de `kNN.bin` (ver 0x20050203).
- `tmp_unpacked/0010.bin` = `skilllist07.bin`: FJF de 7 entradas de texto UTF-16
  (lista de técnicas), no es malla. `0009`/`0011` (skilllist06/08) tienen la misma forma.

## msg — bloque de texto (textos del juego, `skilllist*`, `msg*`)
```
u16 N           cantidad de líneas
u16 off[N]      comienzo de cada línea, en unidades de 2 bytes (off[0] == N+1)
líneas          un u16 por carácter + terminador 0x0000 0x00FF
```
- Un u16 por carácter: Latin-1 en los idiomas europeos (0xD3 = Ó, 0xF3 = ó, 0xBA = º),
  UTF-16 en japonés. Lector de referencia: `re_previa/tools_re/msg_text.py` (`msg_units`).
- **Secuencias de control** dentro de una línea: `0x0000, cmd, 0x0001, arg`
  - `cmd 0x00C8` glifo de botón, `arg` = código de botón: `0x0D`, `0x0E` (los dos golpes
    débiles: las COMBINATION A/B/C solo mezclan esos dos), `0x0F` (botón de técnica),
    `0x11` (el que se combina con 0x0F y con los golpes). El mapeo a puño / patada /
    especial / guardia tiene **confianza media** (sale de cómo se combinan, no del código).
  - `cmd 0x0016` color on/off (`arg` 1/0): envuelve el icono del indicador «GE» de los supers.
- La flecha de dirección va como carácter literal U+2192.

## skilllistNN.bin — lista de técnicas (ids 3..26 del AFS, personajes 00..23) — **verificado**
FJF (flags 0x4000) de **7 entradas = 7 idiomas**, en este orden: `jp, en, en, it, de, fr, es`
(la 1 y la 2 son iguales). Cada entrada es un bloque msg con la misma cantidad de líneas:
```
línea 0        en blanco (dos espacios de ancho completo)
línea 1+2i     NOMBRE de la técnica i
línea 2+2i     NOTACIÓN DE ENTRADA de la técnica i (glifos de botón + texto de condición)
```
- 8 a 10 técnicas por personaje, siempre en el mismo orden: COMBINATION A (5× `0x0D`),
  B (2× `0x0D` + 3× `0x0E`), C (5× `0x0E`), la técnica de `0x0F`, la misma «mientras
  corres», `→ + 0x0F`, `0x11 + 0x0F`, el lanzamiento (`0x11 + 0x0D(0x0E)`) y 1–3 supers
  («Suelta `0x0F` tras el 1º/2º/3º indicador GE», con el nombre en color).
- **No hay** índices de clip, ventanas de cuadros (startup/active/recovery), daño,
  knockback ni consumo de energía numérico: es la pantalla de ayuda de comandos.
  Lo aprovechable para el motor son los nombres, las cadenas de botones (de ahí salen los
  `cancel`) y los indicadores GE (de ahí sale `energy_cost`).
- Conversor: `tools/extract/parse_skilllist.py` → `out_converted/skills/NN.json`.
  Verificado en los 24 personajes (7 idiomas y nombres completos en todos).

## Textos de escena (`comic/.../msg*.bin`) y su audio
Una línea de `msg*.bin` es un **renglón** de la caja de texto, no un parlamento. El cruce ya
hecho está en `re_previa/build/guion_es.csv`: `archivo_texto` + `lineas` (lista de renglones
1-based que forman el parlamento) + `id_afs` del audio. **Quién habla no está en los datos**
(ni en el `.bin` ni en el guion). Conversor: `tools/extract/export_dialogues.py`
→ `out_converted/dialogue/<escena>.json`. Un archivo puede cubrir varias escenas
(`msg_mangadigest_sp` cubre 17).

## CMPS — LZSS
`"CMPS"`, u32 1, u32 tamaño descomprimido, u32 0, datos desde +0x10. Ventana 4096 en cero,
posición inicial 0xFEE, byte de banderas LSB primero, 1 = literal, 0 = copia de 2 bytes
`pos = b0 | (b1 & 0xF0) << 4`, `largo = (b1 & 0x0F) + 3`. (F-0107; verificado en 1514/1514.)

## TIM2 / TIM3 — texturas
TIM3 tiene **la misma cabecera** que TIM2 (versión 4, formato 0); solo cambia la firma.
```
+0x00 "TIM2"|"TIM3", u8 versión, u8 formato, u16 n_imágenes, 8 B relleno
por imagen (cabecera de 0x30):
+0x00 u32 tamaño_total  +0x04 u32 tamaño_clut  +0x08 u32 tamaño_imagen
+0x0C u16 tamaño_cabecera  +0x0E u16 colores_clut
+0x10 u8 formato  u8 mipmaps  u8 tipo_clut  u8 tipo_imagen
+0x14 u16 ancho  u16 alto  + GsTex0/GsTex1/GsRegs/GsTexClut
datos: cabecera → píxeles (lineales, sin swizzle) → CLUT
```
- tipo_imagen: 1 = 16 bits, 2 = 24, 3 = 32, 4 = 4 bits indexado, 5 = 8 bits indexado.
- tipo_clut & 0x3F: 1 = RGBA5551, 3 = RGBA8888; bit 0x80 = CSM2 (lineal).
- **CLUT de 8 bits en CSM1 (bit 0x80 en 0): en cada bloque de 32 colores se intercambian
  8..15 y 16..23.** Verificado a ojo con `00.tpl`: sin el intercambio los colores salen mal.
- Alfa PS2 0..0x80 → se escala ×2. En las texturas de personaje el alfa ronda 0x32: el GS
  las dibuja como RGB, así que el `.glb` usa la textura sin alfa (material OPAQUE).
- `colores_clut = 0` con 8 bits (p. ej. `NN_face.tpl`): sin paleta → se exporta en grises.
- `NN.tpl` = FJF (flags 0) de 2 TIM3: 512×512 (cuerpo) y 128×128.

## GMI 0x20040319 — malla con esqueleto
Personajes: `NN.gmi` (CMPS) y `NNs.gmi` (sin comprimir, menos polígonos); escenarios:
`kNN_far.gmi`, `dNN_sky.gmi`, y bloques dentro de FJF (`bgdata.bin`, `*_obj.bin`, …).
```
+0x00 u32 0x20040319     +0x04 u32 tamaño del bloque   +0x08 u32 0x10   +0x0C u32 0
+0x10 u16 n_huesos       +0x12 u16 n_partes
+0x14 u32 off_huesos (0x20 o 0)   +0x18 u32 off_partes
+0x1C u16 ?(1 ó 3)       +0x1E u16 n_texturas   (00.gmi: 1; d40_far: 9; k00_far: 0x19)
```
**Hueso** (0x70 B, desde off_huesos):
```
+0x00 f32[16] matriz LOCAL respecto del padre, fila mayor, convención vector-fila
              (v' = v · M), traslación en la fila 3
+0x40 s16 padre (-1 = raíz; siempre < índice propio)   +0x42 u16 0x88  +0x44 u16 0x88
+0x46 char[34] nombre ("h_ske_root", "h_jnt_waist", …, "h_ik_r2")
+0x68 u8[8] 0xDD (relleno)
```
Global: `W[i] = L[i] · W[padre]`. Eje Y hacia **abajo** (cabeza y≈−3.7, pies y≈+9.7).

**Parte** (0x30 B, desde off_partes). Un offset 0 = flujo ausente:
```
+0x00 u16 tipo (siempre 2)   +0x02 u16 n_vértices   +0x04 u16 índice de textura
+0x06 u16 (= cantidad de vértices con w = 0; no se usa)   +0x08 u32 banderas (0 u 8)
+0x0C u32 off_pos     f32[4] por vértice: x, y, z, w (w = bandera de disparo, ver abajo)
+0x10 u32 off_normal  s16[4]: nx, ny, nz (/4096), 4096
+0x14 u32 off_color   u8[4] RGBA (0x80 = 1.0)       — escenarios
+0x18 u32 off_uv      f32[2] u, v (origen arriba-izquierda, igual que glTF)
+0x1C u32 off_huesos  u8[4]: ranura0, ranura1 (0xFF = ninguna), 0xDD, 0xDD
+0x20 u32 off_pesos   f32[2]: w0, w1 (suman 1)          — solo partes con 2 huesos
+0x24 u8[12] paleta: ranura → índice de hueso (0xFF = vacía)
```
- Tamaños comprobados por diferencia de offsets entre partes consecutivas (16/8/4/8/4/8 B
  por vértice).
- **Topología (tiras VU1):** `w = 1.0` en el vértice i dispara el triángulo (i−2, i−1, i).
  El sentido se alterna por **índice absoluto**: i par → (i−1, i−2, i), i impar → (i−2, i−1, i)
  (antihorario = frontal). Verificado: 0 aristas compartidas en el mismo sentido en las 15
  partes de `00.gmi`; en las 5696 mallas convertidas solo el 0,28 % de las caras se opone a
  la normal del archivo (casi todas degeneradas).
- **Espacio de los vértices:** con 1 hueso (ranura1 = 0xFF) la posición y la normal están en
  el espacio **local** del hueso (`v · W[paleta[ranura0]]`); con 2 huesos (padre e hijo)
  están ya en espacio del **modelo** (pose de reposo) y se mezclan con w0/w1. Verificado
  midiendo la distancia de cada vértice al origen global de su hueso y con renders.
- Escenarios: n_huesos = 0, posiciones en espacio del mundo, sin normales, con color.

## Emparejado de archivos (catálogo)
`tmp_unpacked/catalogo_afs.csv` (`id_afs`, `nombre_interno`). Los nombres **se repiten**, así
que se resuelve por id (código: `Catalog` en `ps2_extract.py`).
- **Personaje:** `NN.gmi` → **primer** `NN.tpl` (banco de alta res., ids 7122–7306: TIM 512×512
  + 128×128); `NNs.gmi` → **último** `NN.tpl` (banco de baja res., 7307+: 256×256 + 128×128).
  El u16 de textura de cada parte = índice del TIM dentro del FJF del `.tpl`. Verificado en
  las 85 mallas de personaje (índice usado < cantidad de TIM siempre).
- **Animación:** `NN.gmi` / `NNs.gmi` → `NN.mpl` (ids 7472–7509). Mismos huesos, mismo orden.
- **Escenario `<st>`** (`kNN`, `dNN`, `zNN`, `select_st`): el u16 de textura de las partes de
  `_far/_sky/_flr/_ugd.gmi`, de los GMI de `<st>.bin` y de `<st>_obj.bin` indexa **directo**
  la lista de TIM de `<st>_tex.bin` (1 imagen por TIM, sin tabla de remapeo). El `n_texturas`
  de la cabecera GMI (+0x1E) == cantidad de TIM. Comprobado en 42/42 grupos. Las UV de
  escenario salen de 0..1 (−20..20): sampler en REPEAT.

## `NN_face.bin` — rostro del personaje — **verificado**
`NN.gmi` **no trae la cara**: sus partes de la cabeza son el casco y el pelo, y por dentro el
cráneo queda hueco (en `00.glb` se veía el fondo a través del yelmo; en `01.glb` igual). El
rostro está en `NN_face.bin`, emparejado por nombre como el `.tpl` (primer id = banco de alta
resolución para `NN.gmi`, último = banco bajo para `NNs.gmi`; `00_face.bin` = 7123 con 8
entradas y 7308 con 4).
```
FJF (flags 0) de N entradas, cada una un GMI 0x20040319 completo:
  n_huesos = 0, n_partes = 1, n_texturas = 1, ~285-390 triángulos
```
- Una entrada por **expresión/visema**; la 0 es la neutra (`FACE_ENTRY` en `ps2_extract.py`).
- **Espacio:** los vértices están en los ejes del MODELO (X derecha, Y abajo, Z adelante;
  ancho ±0,8, alto 1,6, hondo 1,1) con el **origen en el hueso `h_jnt_head`**. Se montan
  sumando la posición global de ese hueso y pesándolos 100 % a él, así siguen la cabeza en
  todos los clips. Verificado en 00, 01 y 02 (la caja resultante cae sobre la cabeza del
  cuerpo y con el yelmo).
- **Textura:** el u16 de la parte es 0 y sus UV caen en 0,00..0,50 → el **cuadrante superior
  izquierdo de la textura de 512** de `NN.tpl`, que es la cara ya a color. Los
  `NN_face.tpl` (256×256, 5–6 expresiones) son ese mismo cuadrante **en escala de grises**:
  no tienen CLUT propia (`colores_clut = 0`) porque el juego los sube a esa misma página del
  GS reusando la paleta del cuerpo. Para el motor alcanza la neutra con el mapa del cuerpo.

**Índice de textura de las partes de personaje (corregido):** NO indexa la lista de TIM del
`.tpl`. El `.tpl` trae 2 TIM (512 del cuerpo y 128 que el GS usa de brillo) pero el `n_texturas`
de la cabecera GMI vale **1** en 22 de los 24 personajes y **2** solo en 01 y 02, que son los
únicos con partes de índice 1. Esas partes (cuello y mandíbula, UV 0,01..0,50) son la **página
de la cara**, la misma de 512 donde se sube la expresión: con el TIM de 128 el cuello de `01`
salía verde oscuro. `character_textures()` devuelve `[cuerpo, cuerpo]` y `material()` cachea
por imagen, así que el PNG se incrusta una sola vez.

## ANM 0x20030818 — clip de animación esqueletal
`NN.mpl` = FJF (flags 0x4000) de N entradas CMPS, cada una un clip (00.mpl: 74, 01: 71,
02: 75, 03: 71). **Sin nombres:** el clip se identifica por su índice de entrada.
```
+0x00 u32 0x20030818   +0x04 u32 tamaño   +0x08 u16 n_huesos (== GMI)   +0x0A u16 0x77FC
+0x0C u32 0x14         tabla de huesos desde +0x10, n_huesos × 0x30, en el orden del GMI:
  +0x00 u32 0   +0x04 u32 último cuadro (0 = hueso sin pistas)   +0x08 char[32] nombre
  +0x28 u32 off_rot (0 = sin pista)   +0x2C u32 off_pos (0 = sin pista)
pista (0x10 B): u32 duración, u16 n_claves, u16 0xAAAA, u32 off_tiempos, u32 off_valores
  tiempos: u16[n] cuadros, estrictamente crecientes, de 0 a la duración
  valores: f32[4][n]  rotación = cuaternión unitario (x, y, z, w); posición = (x, y, z, 1)
```
- **Aplicación:** matriz local = la del hueso GMI con su 3×3 reemplazado por `R(q)ᵀ` (convención
  vector-fila) y, si hay pista de posición, la fila 3 reemplazada. En glTF (vector-columna)
  eso es directamente `rotation = q`, `translation = pos`.
- Rotación en los 34 huesos de `h_jnt_waist` a las puntas de los dedos. Sin pistas:
  `h_ske_root`, `h_jnt_hair1..7`, `h_ik_*` (conservan la pose de reposo). Posición solo en
  `h_jnt_waist` (en `attack.bin` también 2 claves en los `h_ik_*`).
- **La raíz SÍ viaja (corregido):** `h_jnt_waist` es el único hueso con pista de traslación y
  esa pista se desplaza en horizontal: en `00.mpl`, **52 de 74 clips** (el ciclo de paso recorre
  20 unidades = 2,14 m a escala 0,106949). Con el motor moviendo además el `CharacterBody3D`, el
  modelo se sale de su cápsula y salta al reiniciar el ciclo. `ps2_extract.py` deja la cadera
  quieta en X/Z al exportar (conserva el valor del primer cuadro) y mantiene Y, que son saltos
  y caídas; con `--root-motion` se exporta tal cual.
- **Orientación:** en el `.glb`, con la raíz ya rotada 180° en X, los dedos de los pies quedan en
  Z = −1,045 respecto del tobillo y el ciclo de paso avanza hacia −Z: el modelo mira a **−Z**, que
  es la convención de Godot. En `fighter.json` va `"forward": "-z"` y el motor **no** debe rotar
  el nodo visual (`rotation.y = PI` lo dejaría de espaldas); la escala nunca es negativa.
- **Signo de los cuaterniones:** el exportador ya fuerza el mismo hemisferio entre claves
  consecutivas (`dot >= 0`), así que la interpolación toma siempre el camino corto. Medido sobre
  `00.glb`: 0 de 56 700 pares consecutivos con `dot < 0`. Los 74 clips animan exactamente el
  mismo juego de 34 huesos, así que cambiar de clip no deja rotaciones residuales.
- Suelo del clip en y ≈ 0 (PS2) — pies a y ≈ −0.9, `h_ik_*` en y = 0. La pose de reposo
  del GMI (T, cintura en el origen) **no** está apoyada en el suelo.
- **fps no figura en el archivo:** 30 asumido (pasos de 24–26 cuadros, idle 59–60). Confianza media.
- Roles probables por forma (sin verificar, para mapear a mano): clip 0 = guardia/idle
  largo; 1–2 = dash/paso (mucho avance del pie); 3–4 ≈ 22 cuadros, paso izq./der.;
  6 = golpe recibido corto; 12–14 y 18 = poses estáticas (guardia); 15, 17, 20+ = ataques
  y combos (hasta 90 cuadros). Las duraciones de los slots 5+ coinciden entre personajes.
- **Otros bancos:** 7510–8162 en grupos (el k-ésimo grupo = k-ésimo `NN.gmi`): `attack.bin`
  (6 clips largos de 74–371 cuadros + 2 FJF de texto UTF-16), `receiveNN.bin` (4–6 clips de
  reacción); las variantes `…n` usan el esqueleto alternativo (`3N.gmi`). El `00.bin` de cada
  grupo es un paquete de escena (GXL/TIM3/GMI/MMD + animaciones de objetos). `MMD\0` va con
  esas animaciones de utilería, no con los esqueletos. `6753..6781 NN.bin`: 1 clip cada uno.
- **Verificación (`out_converted/00.glb`, `01.glb`):** posición de cada hueso evaluada desde el
  `.glb` (TRS animado) contra la pose calculada directo del archivo PS2: error máx. 0,003
  unidades en 12 clips × 7 instantes. Piel en movimiento: rigidez exacta dentro de cada hueso;
  aristas con vértices de 2 huesos: cambio de largo p99 = 4 % de la altura, máx. 9,5 %
  (en codos/rodillas muy flexionados). Las alternativas (pesos invertidos, vértices en espacio
  local) dan 6–35 %. Godot 4.7 importa los clips sin errores.

## 0x20050203 — escenario (`.glc`, `.gli`, `kNN.bin`)
Envoltorio común: `u32 0x20050203, u32 tamaño, u32 0x10, u32 0`; el par `u16 n, u16 0x00AA`
marca un registro de lista. Se distinguen por contenido (`stg_kind`).

**`.glc` — colisión** (triángulos en espacio del mundo, Y abajo, mismo espacio que `_far.gmi`):
```
+0x10 f32 tamaño_celda  +0x14 f32 origen_x  +0x18 f32 origen_z   (k00: 64, −192, −384)
+0x1C u16 W  +0x1E u16 H  +0x20 u32 off_tabla (0x28)  +0x24 u32 off_fin (→ u32 0xCDEF0001)
tabla: W·H·2 u32, slot = (fila·W + col)·2 + lista   (lista 0 = suelos/rampas, 1 = paredes)
       0 o offset a registro {u16 n, u16 0xAA, u32 off_triángulos}
triángulo (0x60 B): 3 × f32[4] (x, y, z, 1), +0x30 f32[4] normal,
       +0x40 u16 superficie (0..5), +0x42 u16 banderas (0..3), +0x44 u16 enlace (0xFFFF), resto relleno
```
- Un triángulo aparece en varias celdas: la rejilla es solo aceleración; se usan los únicos.
- El sentido (v1−v0)×(v2−v0) coincide con la normal guardada en el 100 % (k00, k01, z16).
- 5–25 % degenerados (área ≈ 0) → se descartan. d72/d73/d74: colisión vacía (8 triángulos cero).
- Semántica de +0x40..+0x44: confianza baja.

**`.gli` — localizadores** (no es colisión):
```
+0x10 f32 celda (256), origen x, z   +0x1C u16 W  +0x1E u16 H  +0x20 u16 ?(25)
+0x22 u16 n[5] (grupos A..E)          +0x2C u32 off[5]          +0x44 tabla de celdas W·H × (u16, u16)
A..D: entradas de 0x70 B: f32[16] matriz (posición en fila 3, escala en la diagonal),
      +0x40 char[32] nombre, +0x60 u16 enlace (A: siguiente de la cadena; C: id de efecto)
E:    luces de 0x20 B: f32[4] posición + colores u8
```
k00: A = `hasira1`, `tubo1`, `clash1_shadow`…; B = `taki`, `kemuri`, `rainbow`; C = `lensflare`…

**`kNN.bin` — geometría cercana:** bloques alineados a 0x800; cada uno = cabecera
0x20050203 de 0x60 B (offsets 0x24/0x44/0x60 + 2 subranuras vacías) + un GMI
(n_huesos = 0, espacio del mundo) en +0x60. Idéntico en 549 bloques de 33 escenarios.

**Cabecera de bloque de `kNN.bin` (0x60 B) — descartable, verificado:** no trae matriz,
traslación, caja englobante, LOD ni banderas. Es un envoltorio de transferencia DMA, idéntico
en estructura en los 36 bloques de k00 y los 35 de k01. Layout u32 LE: `+0x00` magic
0x20050203; `+0x04` tamaño del GMI + 0x60 (lo único variable); `+0x08`=0x10, `+0x0C`=0,
`+0x10`=0x24, `+0x14`=0x44, `+0x18`=0x60 (constantes: offsets del preámbulo; 0x60 = inicio del
GMI); `+0x24` y `+0x44` = 0x00AA0000; el resto relleno 0xDDDDDDDD o 0. **Los vértices del GMI
ya vienen en coordenadas de mundo**, así que no hay transformación pendiente que aplicar:
`blk_gmis()` puede seguir descartando esos 0x60 bytes.

**Props dentro del anillo de combate (k00):** el escenario trae follaje plantado dentro del
ring, no es un error de colocación. Medido sobre el `.glb` exportado y centrado, en una rejilla
de 2 unidades sobre X ±80 / Z ±90: **853 de 7 340 celdas pisables (11,6 %)** tenían vegetación
encima, con follaje a **0,40 m de `spawn_p1`** y el centro del ring ocupado. El mayor círculo
limpio era de solo 4,49 m y descentrado en (−38, 48), así que mover la arena no era opción.
`ps2_extract.py` quita al exportar las partes de recorte con ≥ `RING_PROP_SHARE` de sus
vértices dentro de la huella del piso y a menos de `RING_PROP_HEIGHT` sobre él: en k00 son 5
partes (bloques 08, 11, 15, 20 y 31; 131 triángulos). Después queda **0,5 %** de celdas con
follaje —la hiedra del perímetro, que solo roza el borde— y el mayor círculo limpio pasa a
**8,56 m centrado en (0, 4)**, lo que respalda `bounds_radius = 8.1`. `--keep-ring-props`
exporta el escenario tal cual. El piso visible cubre el 100 % de la huella de colisión: dentro
del anillo no hay huecos.

**`.jnt`:** FJF (flags 0x4000) cuyos offsets son los **inicios de bloque de `kNN.bin`** del mismo
escenario (el último == tamaño de `kNN.bin`). No indexa `.glc` ni `.gli`. `d40.jnt` no tiene
`d40.bin`. Se lee en crudo (los offsets no caben en el propio archivo).

**Cielos** (`--sky <st>`, 37 domos `<st>_sky.gmi`): GMI de escenario con texturas de
`<st>_tex.bin`; se exporta con material sin luz (`KHR_materials_unlit`, nombre `sky_texN`,
doble cara). El domo está en coordenadas del mundo (k00: ±10800 × 8600 unidades; d40 y z16
≈ ±2000): para usarlo como cielo se centra en la cámara (nodo `sky`). En `--stage` el
nodo `sky` sale con el mismo material.

**Ensamblado** (`--stage kNN`): `kNN_stage.glb` = `far` + `flr`/`ugd` + `sky` + `block_NN`
+ `skirt` + `floor_cap` + `collision-colonly` (Godot lo importa como `StaticBody3D` +
`ConcavePolygonShape3D`) + nodos vacíos `loc_<grupo>_<nombre>`. k00: 39 mallas, 913
triángulos de colisión, 33 localizadores; k01: 37 mallas, 5527 triángulos, 126 localizadores.

**Tapa inferior (`floor_cap`) — verificado:** las paredes de `floor_skirts` cierran los cantos
del piso hacia abajo (40 unidades = **4,28 m** a escala 0,106949) pero por debajo no había
nada: desde el borde del ring, con la cámara algo alta, la visual pasaba por fuera de la falda
y se veía el vacío. Medido con `tests/shoot_stage_edges.tscn` (fondo magenta: todo lo magenta
es un hueco), la vista `ring_der` daba **0,398 %**. Se agrega un plano horizontal al nivel del
fondo de la falda que abarca la huella del **recinto cercano** (`kNN.bin` + `flr`/`ugd`, en k00
X −428..532 y Z −506..894) más `CAP_MARGIN` = 120 unidades, con la textura y el color del tramo
de pared más usado. Con la huella de las paredes sola no alcanzaba (0,252 %): el rayo se
escapaba por el canto de la tapa a ~40 m. Resultado: **0,000 % en las cuatro vistas**.

**Recorte de la colisión (`COLLISION_BOUNDS`) — verificado:** el mármol del recinto de k00
llega a **X ±128** (medido sobre los bloques 12/13/16/17 de `kNN.bin`) y el `.glc` trae
repisas horizontales hasta X 132,3 y Z ±142,3; un luchador parado ahí queda flotando fuera del
ring. Se quitan los triángulos cuyo centro cae fuera de **X ±128, Z −132..128** (coords PS2 ya
centradas): en k00 son 121 de 1034. El centrado y `floor_level` se calculan ANTES del recorte,
así que la caja del piso jugable y los spawns no se mueven.

## 0x20040811 — línea de tiempo de eventos
```
+0x04 u32 0x20 (offset de datos)  +0x08 u32 N  +0x0C u32 0
+0x10 f32 60.0 (fps)  +0x14 f32 duración en cuadros  +0x18 0, +0x1C 0
+0x20 N × (u32 id_evento 0..5, f32 cuadro)        tamaño = 0x20 + 16·ceil(N/2)
```
3664 bloques, 0 violaciones; tiempos no decrecientes y ≤ duración. `btlNN.bin` = FJF de ~39
(una por animación, probablemente). Significado de los ids 0..5 (golpe, sonido, efecto): sin
identificar. Se exporta a `.events.json`.
- Lo único regular en `btl00.bin` (39 entradas): el id **5 cae siempre en `duración − 1`**
  (fin de animación) y el **0 y el 1 en los 3 últimos cuadros**; los ids 1..4 también
  aparecen en medio. Con eso **no** se puede deducir startup/active/recovery, así que
  `parse_skilllist.py --btl` adjunta la duración y los eventos crudos sin traducirlos.
  La duración sí es dato firme: `fps = 60` está en el archivo.

## Esqueleto de personaje (nombres de hueso) — **verificado**
Las 37 mallas `NN.gmi` comparten el mismo núcleo de 20 huesos: `h_ske_root`, `h_jnt_waist`,
`h_jnt_lbody`, `h_jnt_ubody`, `h_jnt_head`, `h_jnt_{l,r}{uarm,larm,hand,uleg,lleg,foot}`
(+ `h_jnt_{l,r}toe` en 29 de 37). Accesorios: `h_jnt_hair1..13`, `h_jnt_{l,r}tip1..7`
(dedos), `h_jnt_opt1..8`, `h_ik_*`. **El rig no tiene cuello ni clavícula**: al mapearlo al
perfil humanoide de Godot, `Neck`, `UpperChest`, `LeftShoulder` y `RightShoulder` quedan
vacíos a propósito (`tools/extract/make_fighter_json.py`, perfil `PS2_*`; 18/22 huesos).

## Banco de clips de `.mpl` (slots) — parcial
Los clips no tienen nombre: se identifican por índice de entrada. Lo verificado es que
**los slots 1..53 duran exactamente lo mismo en `00.mpl` y `01.mpl`** (solo el slot 0, el
idle, cambia de duración por personaje), así que el índice significa lo mismo en todos.
Medidas a 30 fps del slot (duración / recorrido de la cadera / rotación total):
0 = 59 cuadros quieto y cerrando el ciclo (**idle**, confianza alta); 1 = 24 con avance
sostenido; 3 y 4 = 22 espejados (paso lateral); 5 = 16 con el mayor avance por cuadro de
los cortos; 12–14 y 18 = poses estáticas; 15 = 49 en el sitio con mucha rotación;
17 = el mayor recorrido por cuadro del banco. La tabla slot → clip del motor está en
`tools/extract/clip_roles_ps2.json` con el motivo y la confianza de cada entrada.

**Los golpes básicos NO son los slots 25–29.** La lectura inicial (cinco seguidos con avance
monótono = cadena COMBINATION) no resiste la medición de pose: en esos cinco la inclinación
media del torso va de 52° a 111° (el idle está en 36° y un cuerpo horizontal pasa de 85°), la
cadera baja hasta 2.32 en el 26 y el 28 (de pie ronda 7–9.5) y la mano casi no se extiende
(velocidad punta ≤ 1.5). Son ataques acrobáticos: el 25 es una plancha horizontal. Los golpes
de pie del banco compartido, filtrando por cadera ≥ 6.5, inclinación media ≤ 45° y máxima
≤ 70°, 12–32 cuadros y extensión rápida de mano o pie, son:

| slot | cua | cadera mín | incl. media | mano ext / vel | pie ext / vel | papel |
|---|---|---|---|---|---|---|
| 53 | 19 | 7.3 | 14.7° | 2.70 / **4.26** | — | `punch_1` |
| 24 | 24 | 8.7 | 20.9° | 0.00 / 2.79 | — | `punch_2` |
| 23 | 29 | 8.4 | 25.8° | **2.65** / 1.90 | — | `punch_3` |
| 11 | 20 | **9.4** | 40.4° | — | **6.19** / 2.31 | `kick_1` |
| 40 | 31 | 7.3 | 22.5° | — | 2.94 / **2.70** | `kick_2` |

Del **54 en adelante** los clips ya no coinciden entre personajes (técnicas propias). En `00`
hay ahí una cadena de pie mejor (54/55/56/57: velocidad punta de mano 4.5–5.2, inclinación
media 15–33°), pero en `01` casi ninguno de esos slots pasa el mismo filtro: usarlos exigiría
un mapa por personaje y dejaría a un luchador con golpes mejores que el otro.

Medido también (cadera `h_jnt_waist`, Y de PS2: menos negativo = más abajo; de pie ≈ −7,4,
tendido ≈ −0,9):
- **Desplazamientos rápidos 8/9/10/11** (20–24 cuadros): −20,1 Z (atrás), −23,9 X (izq.),
  +23,0 X (der.), +31,0 Z (adelante). Juego completo de cuatro direcciones; el 2 (26 cuadros,
  −15,1 Z) es el paso atrás lento.
- **Dos cadenas de caída completas**, encadenadas por pose (distancias ≤ 0,03):
  `48` (de pie → suelo, 25 cuadros) → `36` (sostener tendido, 29) → `38` (levantarse, 22), y
  la hermana `31` → `35`/`51` → `37`. Son las dos poses de suelo del banco.
- **Poses sostenidas estáticas:** 14 (28 cuadros, cadera a −9,97, la más erguida del banco),
  52 (34, cadera a −5,04: de rodillas), 35/36/51 (tendido), 12/13 (guardia).
- **Reacción grande:** 20 (29 cuadros) sale despedido 21,7 hacia atrás, el que más retrocede.
- **Slot 53:** único de 0..53 cuyo contenido cambia entre personajes con la misma duración
  (rotación total 60,9 en 00 contra 66,7 en 01) y el único corto que empieza y termina pegado
  al idle: gesto de personalidad.
- Del **54 en adelante** los clips ya no coinciden entre personajes (técnicas propias).

## Materiales del `.glb`
`ps2_extract.py` escribe `<modelo>.materials.json` (`{"tex0": "armor", ...}`) para
`scripts/editor/glb_post_import.gd`.

**Quién es transparente lo dice la PARTE, no la textura:** bit `0x4` del campo `flags` de la
cabecera de parte GMI. Verificado en k00 (24 partes con `0x4`, y son exactamente las que usan
las texturas con alfa real) y en k01; los personajes 00/01/02 solo usan `flags` 0x0 y 0x8, así
que la armadura nunca entra por acá. El dato importa porque la misma textura se usa de las dos
formas: en k00 la textura 9 la pintan una parte opaca y una mezclada, y salen como dos
materiales (`tex9` y `tex9_blend`).

Dentro de una parte con `0x4`, el **alfa de la textura** elige el modo glTF:
- `MASK` (preset `alpha`) si ≥ 5 % de los píxeles tienen alfa < 16 **y** el relleno llega a
  opaco (p95 del alfa no-agujero ≥ 240): recorte de verdad — follaje, rejas, nubes.
- `BLEND` (preset `blend`) si no: el alfa es factor de mezcla. Caso de la textura 5 de k00,
  cuyo relleno no pasa de alfa 104 = 41 % de opacidad en el GS; dibujada opaca o con scissor
  dejaba una mancha gris oscura sólida sobre el piso.

Sin `0x4` la textura se guarda en RGB: el alfa del GS de los personajes está todo en la banda
0x02–0x68 (los dibuja como RGB, casi ningún píxel bajo 16) y no es transparencia. En los
personajes la malla principal se lleva 97,5–100 % de los triángulos (el resto es la cara) →
`armor`.

**Decorado pintado sin luz:** los `.gmi` de escenario **no traen normales** y su iluminación
está horneada en `COLOR_0`, así que con una luz direccional encima toda cara que no mire al sol
queda a oscuras. En k00 el caso visible es la parte 11 de `far` (textura 12), un plano a 93 m
cuya normal apunta recto hacia abajo (Y = −1,00): sale negro contra el cielo. Por eso `far` y
`sky` se exportan `unlit` (`STAGE_UNLIT` en `ps2_extract.py`). El mismo problema lo tienen 6
planos de techo (también textura 12, a Y = 130 ≈ 13,9 m, todos con normal Y = −1,00) dentro de
`block_06/07/12/13/16/17`; se arregla agregando `"block"` a `STAGE_UNLIT`, a cambio de que el
piso deje de recibir la sombra de los luchadores.

**Cúpula del cielo (k00):** cubre los 360° de azimut pero solo de −8,2° a +89,1° de elevación,
y va de 759 a **1178 m** del centro a escala 0,106949 — con el `far` de la cámara en 1000 m se
recortaba el 57 % de sus vértices. Color de su textura: cenit (0,31 0,53 0,80), horizonte
(0,63 0,91 0,99); el `ProceduralSkyMaterial` de `scenes/arena.tscn` usa esos valores para que
un hueco de la cúpula no se note.

**`COLOR_0` de escenario:** trae la luz horneada de la PS2 y nunca llega a blanco — rango crudo
**9..73 sobre 128** (`0x80` = 1,0 en el GS; alfa constante 127), idéntico máximo 73 en k00 y
k01. Son 0,07..0,57 de brillo, con 31 % de los vértices bajo 0,25: multiplicado por una luz
direccional el piso sale negro. El exportador lo reescala tomando 73 como blanco y levanta el
negro a `VCOL_FLOOR`.

## Pendiente (no identificado)
`GXL\0`, `GCI\0`, `sci\0`, `obj\0`, `eve\0`, `map\0`, `MMD\0` (animación de utilería),
`BMC\0` (`.cmb`), `seds`/`swdm` (sonido); rol exacto de los clips de `.mpl` fuera de los
slots de arriba; ids de evento de 0x20040811 (y con ellos las ventanas de cuadros reales de
cada ataque); quién habla en cada línea de diálogo; posición de los GMI de `kNN_obj.bin`
(probablemente en los localizadores `.gli`).

## Texturas de interfaz y retratos (TIM2 dentro de `.tpl` / `.bin`) — **verificado**
Catálogo completo en `out_converted/ui/MANIFIESTO.md` (270 PNG). Lo esencial, por id del AFS:

| id | nombre interno | qué trae |
|---|---|---|
| 2416 | `charselparts_us` | retratos 64×64 (img. 82–105), emblemas 1P/2P/COM, rótulos de modo |
| 6542 | `popetex_us` | retratos ovalados 96×112 (img. 16–39), 12 glifos zodiacales, marco STATUS |
| 6449–6474 | `charstandNNa.tm2` | retratos de cuerpo entero (240×408 a 512×448) |
| 2418 | `lcg.bin` | siluetas de color (pares 0–46) |
| 2419 | `map.bin` | 15 miniaturas de escenario 376×190 + marco |
| 6059 | `gauge.bin` | marcos dorados de barra, rellenos, dígitos, emblema del reloj 208×112 |
| 2408 / 8286 | `bgparts_us` / `option.tpl` | placas de piedra y marcos de menú |
| 6057 | `font.bin` | 1654 glifos sueltos (casi todo kanji), **sin tabla de códigos** |

- **Orden de slot 00..23 compartido** por `portrait_full`, `portrait_oval`, `portrait_square`,
  `portrait_silhouette` y `label_battle_name`: el slot NN es el mismo personaje que `NN.gmi`.
  Verificado a ojo: slot 00 = armadura roja/blanca (= `00.glb`), slot 01 = verde (= `01.glb`).
- **`NN_face.tpl` NO son retratos**: son las texturas UV de la cara del modelo 3D (5–6
  expresiones de 256×256), y salen en grises por no tener CLUT (`colores_clut = 0`).
- Los ids con sufijo de idioma vienen en 7 variantes consecutivas (du, fr, it, jp, sp, uk, us);
  el manifiesto exportó la `us` (último id del grupo).
- **Piezas del HUD y de los menús que usa el motor (corregido): ya no se dibuja nada por
  código.** `tools/extract/export_ui_assets.py` arma `assets/ui/` desde esta carpeta y el
  motor monta todo con `TextureRect` / `NinePatchRect` (los modelos van en `SubViewport`).
  Medidas verificadas sobre los PNG:
  - `frame_gauge_gold_wide` (224×64): marco de la barra de vida. Canal **recto**: las dos
    varillas doradas van por las filas 10–14 y 28–32 en todo el ancho, así que el relleno
    ocupa las filas 15–27 (0,235..0,437 del alto) y tiene que ser **plano** — con un relleno
    con codo (`bar_fill_gradient_red`) el escalón se sale del riel. Vida y daño usan los dos
    `bar_fill_white` tintado.
  - `frame_gauge_scale` (224×48): riel de Cosmo, con un **escalón**: canal en 0,27..0,40 del
    alto en el extremo del gancho y en 0,56..0,79 en el de los pilares. `bar_fill_gradient_
    yellow_orange` (200×32) trae el MISMO codo (0,03..0,37 y 0,47..0,84), así que estirándolo
    sobre la banda 0,25..0,89 del riel los dos quiebran en el mismo punto.
  - `font_digits_gold_slim` (384×56) = 10 dígitos + ∞ y `font_digits_gold_large` (408×56) =
    10 dígitos + el rótulo «BLASTS!»: el reloj y el contador de golpes se componen con esos
    glifos (las cajas van en el `.json` hermano que escribe el exportador).
  - `frame_menu_items_wide` (416×192): **tres** marcos de ítem apilados (filas 8–56, 72–119,
    136–184) → `frame_item_0/1/2.png`.
  - `frame_menu_bar_stone` / `frame_panel_ornate`: barras de piedra con filigrana; van como
    NinePatchRect con márgenes laterales de 96–104 px para no deformar la filigrana.
- **Las 15 miniaturas de `map.bin` son interiores de templo**: ninguna corresponde a `s00`
  (patio de mármol a plena luz, comprobado renderizándolo). El emparejamiento miniatura ↔
  escenario queda pendiente; el motor lo lee de la clave `thumb` del `stage.json`.

## Geometría interna de las texturas de HUD (`assets/ui/`) — **verificado**

Medido sobre el canal alfa de cada PNG (`tools/compare_shot.py` sirve para contrastar el
resultado con `ref/ps2_ref/`). Las usa `scripts/ui/hud.gd` para encajar los rellenos dentro
de los marcos sin que se salgan ni se estiren. **No hace falta volver a medirlas.**

| textura | tamaño | tramo útil (proporciones de la textura) |
|---|---|---|
| `frame_gauge_gold_wide.png` | 224×64 | canal de la barra: u 0,080..0,893 · v 0,234..0,4375 (el resto es remate y cola ornamental) |
| `bar_fill_white.png` | 192×16 | relleno recto, ocupa toda la textura |
| `frame_gauge_scale.png` | 224×48 | canal alto (exterior) u 0,036..0,446 · v 0,229..0,479 · escalón diagonal u 0,446..0,536 · canal bajo (interior) u 0,536..0,973 · v 0,562..0,812 |
| `bar_fill_gradient_yellow_orange.png` | 200×32 | tramo alto px (0,2)-(89,12) · diagonal px (89,2)-(118,28) · tramo bajo px (118,18)-(200,28) |
| `emblem_timer.png` | 208×112 | aro del reloj: u 0,356..0,644 · v 0,125..0,893; el resto son las alas horizontales |

El escalón del riel de Cosmo y el del relleno **no están en la misma proporción** (el riel
salta un tercio de su alto y el relleno medio), así que el relleno no se puede estirar como
una sola banda: `CombatHUD.CosmoBar` lo monta en tres recortes (alto, diagonal, bajo).

### Disposición del HUD en pantalla (zona de juego de `ref_089.png`: x 174..785, y 17..519)

Proporciones de una caja 4:3, que es como se dibujaba en PS2 (`CombatHUD` centra esa caja y
deja margen lateral en 16:9):

| pieza | medida en ref_089 |
|---|---|
| relleno de vida | x 0,045..0,412 · y 0,0696..0,0934 |
| aro del reloj | x 0,4412..0,5588 · y 0,00..0,2107 |
| nombre del luchador | base del texto en y ≈ 0,145, pegado al extremo exterior de su barra |
| `N BLASTS!` | x 0,76..0,985 · y 0,2465..0,3837 (lado derecho, bajo el nombre de P2) |
| riel de Cosmo | x 0,044..0,438 · y 0,843..0,924 |

## ADX — audio (4119 entradas, firma `80 00 00 24`)

Cabecera **big-endian**, verificada leyendo las 4177 cabeceras del contenedor:

```
+0x00 u16  0x8000      magia
+0x02 u16  offset a los datos
+0x04 u8   codificacion (3 en este disco)
+0x05 u8   tamano de bloque (18)
+0x06 u8   bits por muestra (4)
+0x07 u8   canales
+0x08 u32  frecuencia de muestreo
+0x0C u32  total de muestras       ->  duracion = muestras / frecuencia
```

**No hace falta escribir el decodificador**: ffmpeg trae `adpcm_adx` ("SEGA CRI ADX ADPCM")
de fabrica. El conversor del proyecto es `tools/extract/adx_to_ogg.py`, que lo envuelve y
—esto es lo que aporta— **verifica** el resultado contra la duracion que declara la
cabecera, para que un `.ogg` truncado falle en el momento y no meses despues.

```
python tools/extract/adx_to_ogg.py --id 61 --out assets/audio/61.ogg
python tools/extract/adx_to_ogg.py --id 61 --info      # solo la cabecera
```

### Que pista es cada una

Por **nombre** (tabla de nombres del AFS, ver `tmp_unpacked/catalogo_afs.csv`) hay dos
familias de musica y ninguna se llama `menu` ni `title`:

| Serie | ids AFS | cant. | tamano |
|---|---|---|---|
| `b01.adx` … `b106.adx` (+ `b14holiday.adx`) | 61-105 | 45 | 317 KB - 5,3 MB |
| `bgm_00.adx` … `bgm_106.adx` | 208-314 | 107 | 317 KB - 5,6 MB |

Por **duracion**: 46 pasan de 60 s (todas de esas dos series) y 2095 no llegan a 5 s (voces
y efectos). Las mas largas son `bgm_74` (id 289, 103,66 s) y `bgm_57` (id 272, 103,29 s),
estereo a 48 kHz.

**Musica del menu principal: id 61 (`b01.adx`)** — 26,45 s, estereo, 48 kHz, 1 269 793
muestras; es un bucle corto. **Verificado por experimento, no por nombre ni de oido**:
`re_previa/docs/FINDINGS.md` F-0106 documenta una corrida en la que se reemplazo el
contenido del id 61 por un tono de prueba y ese tono sono en las tres estancias del menu
principal. Lo respalda el propio codigo del juego (`runtime/src/custom_audio.cpp`, linea
~4628 del volcado), que habla de un bucle corto en la musica del menu.

La de la pantalla de TITULO queda **NO VERIFICADA**: no hay un experimento de sustitucion
equivalente, y elegir un id por su posicion en la lista seria adivinar.

> Los `.ogg` que ya hay en `assets/audio/` (ids 3345-5658) **no son musica**: son dialogo y
> voz japonesa de la escena `comic/main/00`, segun F-0106.

## SEDS / SWDM — bancos de efectos de sonido — **verificado**

`SE_SYSTEM_MENU.BIN` (id **8213** del AFS, copia en 8263), `SE_SYSTEM_COMMON.BIN` (8212,
8262) y `SE_SYSTEM_BATTLE.BIN` (8211) son contenedores `FJF\0` con **dos** entradas:

| Entrada | Magia ascii | Que es |
|---|---|---|
| 0 | `seds` | la secuencia / los programas — **sin descifrar** |
| 1 | `swdm` | el banco de ondas — descodificado |

Cabecera de `swdm` (little-endian, verificada contra 8211/8212/8213):

```
+0x00  char[4]   "swdm"
+0x20  char[16]  nombre del banco, ascii ("se_system_menu")
+0x38  u32       cuantas muestras trae        (34 en 8213, 9 en 8212)
+0x48  u32       tamano del bloque de datos
+0x4C  u32       offset del bloque de datos, dentro de la entrada
+0x60  registros de 32 bytes, uno por muestra:
         +0x00  u32       offset de la muestra DENTRO del bloque de datos
         +0x04  u32       16 — el tamano de bloque del ADPCM
         +0x08  u8        volumen (0x7F en todas)
         +0x0D  u8        paneo (0x80 = centro)
         +0x10  char[16]  nombre del archivo original, en Shift-JIS (cp932), truncado
```

Las muestras son **ADPCM del SPU de Sony**: bloques de 16 bytes, byte 0 = desplazamiento y
predictor, byte 1 = banderas de bucle (7 = fin), 14 bytes de nibbles, filtro de segundo
orden con los cuatro coeficientes de siempre. El conversor es
`tools/extract/se_bank_to_ogg.py`, que descodifica, escribe `.ogg` y **verifica** la
duracion contra las muestras descodificadas.

```
python -I tools/extract/se_bank_to_ogg.py --id 8213 --listar
python -I tools/extract/se_bank_to_ogg.py --id 8213 --muestra 33 --out assets/sfx/x.ogg
```

### Frecuencia de muestreo: 48000 Hz, **medida**

Los registros no traen la frecuencia. Sale del banco hermano `SE_SYSTEM_COMMON.BIN`
(8212), que no son efectos sino los **osciladores de sintesis**, y el estudio les puso la
frecuencia en el nombre. Descodificandolos y midiendo el periodo por cruces por cero:

| Muestra | Periodo medido | Nombre x periodo |
|---|---|---|
| `sine858`, `sq858`, `tri857` | 56 muestras | 858 x 56 = **48 048** |
| `sine1716`, `sq1716`, `tri1714`, `sawup1714` | 28 muestras | 1714 x 28 = **47 992** |

O sea 48 000 Hz en los dos casos (el resto es el redondeo del nombre). Coincide con la
frecuencia de los ADX de musica.

### Que efecto es cual (por el nombre interno del estudio)

Los nombres del banco 8213 estan en japones y dicen que es cada uno. Los cuatro que usa el
motor hoy (ver `assets/ui_sounds.json`), **identificados por nombre, no por experimento**:

| # | Nombre interno | Dura | Evento del motor |
|---|---|---|---|
| 1 | `メイン決定2` (decision principal) | 1,069 s | `confirmar` |
| 9 | `キャラセレクト5` (seleccion de personaje) | 0,243 s | `mover` |
| 30 | `ステージセレクト` (seleccion de fase) | 0,164 s | `caja` |
| 33 | `スタート4eq` (START) | 0,900 s | `empezar` |

El banco **no trae ninguna muestra de cancelar/volver**: por eso ese evento queda vacio.
Tambien hay un `箱開き` (apertura de caja, #29) que es el candidato obvio para la apertura
de la Caja de Pandora al confirmar un modo, todavia sin cablear.

## AN2D — animacion 2D de interfaz — **parcial**

`pretitleanim.bin` (id **2422**, 1068 B) y `mapcursoranim.bin` (id 2420, 1296 B) empiezan
con la magia ascii `AN2D`. Es el guion de las animaciones 2D: la **entrada de la pantalla
de titulo** y el cursor del mapa.

```
+0x00  char[4]  "AN2D"
+0x04  u32      version (1)
+0x08  u32      cuantos bloques (4 en pretitleanim)
+0x0C  u32      0
+0x10  u32[n]   offset de cada bloque
```

Cada bloque empieza con un contador y una tabla de `n` registros de 12 bytes cuyo tercer
campo es el offset de un flujo de ordenes dentro del bloque. En esos flujos aparecen
**coordenadas de pantalla en float** del bufer de la consola (256.0 y 224.0, que es su
centro, ademas de 164.0, 102.0, 92.0) mezcladas con codigos de orden chicos.

**Las ordenes no estan descifradas**, y por eso las DURACIONES de las tres fases de la
entrada del titulo no estan medidas: `scripts/ui/title_screen.gd` las deja anotadas como
numeros de oficio. Lo que si esta medido de esa animacion es QUE entra en cada fase, que
sale de comparar `ref/ps2_ref/ref_017/018/019.png` elemento por elemento.

## `menu.bin` (AFS 8276) — inventario cerrado

Se recorrio el contenedor entero, entrada por entrada, y queda **cubierto al 99,98 %**. No
hay geometria escondida: las 19 mallas GMI ya extraidas son todas las que hay, y **no hay
ningun paquete VIF** (se verifico decodificando, no por heuristica de bits).

| Que | Bytes | % |
|---|---|---|
| TIM3 (2 FJF de bancos de textura) | 1 534 800 | 81,02 |
| GMI `0x20040319` (las 19 mallas) | 318 400 | 16,81 |
| ANM `0x20030818` (14 clips) | 20 336 | 1,07 |
| **`0x20031027` (6 bloques)** | 7 680 | 0,41 |
| FJF -> `msg` (texto en 7 idiomas) | 6 512 | 0,34 |
| GCI | 3 840 | 0,20 |
| MMD (13 piezas de utileria) | 2 320 | 0,12 |

Los 352 B restantes son la cabecera y la tabla del FJF raiz.

**Consecuencia:** la malla de las columnas del salon del menu NO esta en este contenedor, y
tampoco en `menu_map.bin` (4 mallas, todas revisadas). Dejar de buscarla aca.

### `0x20031027` — tabla de colocacion (firma NUEVA, sin verificar del todo)

Seis bloques identicos de 1280 B en `menu.bin`, a partir de 0x1B12E0:

```
+0x00 u32 magic 0x20031027
+0x04 u32 tamano (1268)
+0x08 u32 n (13)
+0x0C u32 off_tabla (0x20)
+0x10 u32 0
tabla: n registros de 0x60 B
       f32[16] matriz (3x3 identidad + traslacion en la fila 3, mismo convenio
                       vector-fila que GMI y que los `.gli`)
       char[32] etiqueta ASCII corta ("10".."84")
```

Los 6 x 13 = 78 puntos estan **todos a Y = 54** y forman seis anillos o racimos en XZ de
radio 13-15 unidades (1,4-1,6 m a la escala del proyecto).

**Por que importa:** las 19 mallas de `menu.bin` vienen todas centradas en el origen y no
traen su sitio en la escena, asi que hoy la composicion del fondo del menu esta armada a
mano en `scripts/ui/sanctuary_backdrop.gd`. Esta tabla tiene pinta de ser justo esa
colocacion. **NO VERIFICADO** que objeto coloca cada punto; hace falta montar las mallas en
esas posiciones y comparar contra `ref/ps2_ref/captures/02_menu_5cajas/`.

### Candidato al mapa de las 12 Casas

`select_st` (= "select stage"), ids **6355-6360**: `select_st.bin` (1 159 168 B,
`0x20050203`), `.gli` (5808 B), `.jnt`, `_far.gmi` (CMPS), `_spe.bin` y `_tex.bin` (FJF de
30 TIM). Mismo envoltorio que los escenarios `kNN`/`dNN` ya verificados. Se extrajeron 6
mallas.

**IDENTIFICADO** el 2026-12-06: `6355_03` ES la escena 3D de la pantalla de seleccion de
fase. Corregidos los ejes (ver abajo), su contenido coincide con
`ref/ps2_ref/captures/03_mapa_12casas/f_0001.png`: una ladera rocosa de 741 x 732 x 2028
unidades con un camino en zigzag, escalinatas y **cuatro templos** de fronton triangular,
columnata lateral y puerta, mas una estatua de figura con tunica en la plataforma mas
alta. `6355_02` es un segundo tramo equivalente en X positiva, y `6355_00`/`6355_01` son
cuadrilateros de cielo.

| region (coords PS2 de `6355_03`) | contenido |
|---|---|
| x -2100..-1580 - y -320..120 - z 1270..2120 | tramo de ladera con los cuatro templos |
| x -1453..-1339 - y -712..-560 - z 76..290   | estatua de figura con tunica y corona |
| ±3619 en Y                                  | telon de cielo (dos cuadrilateros) |

#### EJES: el recorte por region tiene que aplicar la transformada del grafo

`ps2_extract.py` **no reorienta los vertices**: los deja en coordenadas de consola, con
**Y hacia abajo**, y cuelga la malla de un nodo raiz girado 180 grados en X (matriz
`diag(1, -1, -1)`). O sea que lo que endereza la malla vive en el GRAFO de la escena, no
en los vertices.

`trimesh`, que es con lo que `tools/extract/extract_ps2_mesh.py` recorta regiones, entrega
la geometria en su espacio **local**: sin ese nodo. Exportar el recorte tal cual pierde el
giro y el `.glb` resultante sale **cabeza abajo y espejado en Z**. Es lo que hacia que las
piezas de `select_st` parecieran basura geometrica y que se diera por no identificado lo
que si estaba.

El extractor ya aplica la transformada del grafo a los vertices despues de recortar, y las
cajas `--bbox` se siguen dando en coordenadas de PS2 (las que imprime `--info`).
