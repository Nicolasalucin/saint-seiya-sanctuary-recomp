# Inventario de la imagen SLES-53201

Imagen: PS2 PAL, SLES-53201. Sus tamaño, CRC32, MD5 y SHA-1 coinciden con los valores de Redump citados en `config/reference.json` (esos valores son de segunda mano: redump.org no fue accesible, ver `docs/STATUS.md`). Ejecutable: `SLES_532.01`, sha256 `e5f23e88561f7f5175589eae873366f1f8eee74a4c2da19e57e44a0a6840eb53`.

Hallazgos asociados: F-0001 a F-0011 en `docs/re/FINDINGS.md`.

## Cómo se generó

```
python tools/re/inventory.py --iso <ruta_a_la_iso>
```

Salida: `build/inventory.json`. Ese archivo está ignorado por git porque contiene nombres internos del juego. Este documento solo incluye conteos, extensiones y ejemplos.

## Archivos de la imagen

| Ruta | Tamaño (B) |
|---|---:|
| `SYSTEM.CNF` | 56 |
| `SLES_532.01` | 4 121 136 |
| `DATA/ADXCACHE.DIR` | 18 |
| `DATA/AFSDATA.AFS` | 1 636 184 064 |
| `DATA/DBGFNT/8FNT_C.RAW` | 1 024 |
| `DATA/DBGFNT/8FNT_T.RAW` | 32 768 |
| `DATA/GX_JP.SFD` | 81 299 456 |
| `MODULES/CRI_ADXI.IRX` | 75 149 |
| `MODULES/DBCMAN.IRX` | 15 477 |
| `MODULES/IOPRP280.IMG` | 275 793 |
| `MODULES/LIBSD.IRX` | 28 605 |
| `MODULES/MC2/MC2_D.IRX` | 21 061 |
| `MODULES/PADMAN.IRX` | 43 813 |
| `MODULES/RSSD.IRX` | 26 197 |
| `MODULES/SIO2D.IRX` | 11 297 |
| `MODULES/SIO2MAN.IRX` | 6 641 |
| `MODULES/SSD.IRX` | 88 397 |

Nota: las rutas de esta tabla salen del listado de la imagen (ISO9660). El ELF las referencia con rutas `cdrom0:\MODULES\...` (F-0006), incluido `cdrom0:\MODULES\MC2\MC2_D.IRX;1`.

## Ejecutable principal

- `SLES_532.01`: ELF MIPS, 4 121 136 B, entry `0x00100008`, e_flags `0x20924000` (F-0002).
- Segmentos: un PT_LOAD vaddr `0x00100000`, filesz `0x3EE000`, memsz `0x428380`, flags 7 (RWX); un segundo PT_LOAD vacío en `0x00528380`.
- Sin símbolos (`.symtab` vacío, secciones sin nombres de código/datos).
- Compilador: Metrowerks CodeWarrior (`.comment`, F-0003). 9 cadenas "Append: GCC2096 SCE2810" en el ELF (medido); inferencia media: librerías Sony del SDK SCE 2.8.10.
- Cadenas de middleware CRI/Sony con fechas de build Oct 2004 y Jan 2005 (F-0005).
- Rutas de archivo: 8313 rutas distintas, mayormente `.ADX`, `.BIN`, `.TPL`, `.TM2` (F-0010).

Conteos de palabras de 32 bits en el segmento de carga (cota superior, F-0004): `jr ra` 11 371; `addiu sp,sp,-N` 9 031; COP1 43 152; COP2 6 437; MMI 1 567; LQ 20 098; SQ 19 998; syscall (cualquier código) 1 073.

## Módulos IOP

| Archivo | Nombre interno | Versión |
|---|---|---|
| `CRI_ADXI.IRX` | CRI_ADX_Driver | 9.38 |
| `DBCMAN.IRX` | Dbc_Manager | 3.1 |
| `LIBSD.IRX` | Sound_Device_Library | 3.3 |
| `MC2/MC2_D.IRX` | `mc2_d ` (con un espacio al final) | 3.3 |
| `PADMAN.IRX` | padman | 4.5 |
| `RSSD.IRX` | PS2_SSDRemote | 3.1 |
| `SIO2D.IRX` | sio2d | 3.2 |
| `SIO2MAN.IRX` | sio2man | 3.0 |
| `SSD.IRX` | PS2_SuzukiSoundDriver | 3.1 |

Fuente: sección `.iopmod` de cada IRX (F-0006). `CRI_ADX_Driver 9.38` coincide con la cadena `ADXT/PS2EE Ver.9.38s281` del ELF.

## IOPRP

- `MODULES/IOPRP280.IMG` (275 793 B): directorio ROMDIR, entradas de 16 B (nombre[10], extinfo u16, tamaño u32), 19 entradas (F-0007).
- Entradas por nombre: RESET, ROMDIR, EXTINFO, SYSMEM, LOADCORE, SIFCMD, SIFMAN, THREADMAN, IOMAN, MODLOAD, FILEIO, CDVDMAN, CDVDFSV, LOADFILE, TIMEMANI, ROMDRV, EESYNC, SYSCLIB, STDIO.
- Interpretación (media, sin confirmar): imagen de reemplazo del IOP del SDK 2.80 que el juego carga al reiniciar el IOP. Pendiente: traza.

## AFS

- `DATA/AFSDATA.AFS` (1 636 184 064 B): firma `AFS\0`, 8310 entradas (F-0008).
- Estructura: tabla de (offset u32, tamaño u32) desde +8; luego un par (offset, tamaño) que apunta a una tabla de nombres de 8310 × 48 B = 398 880 B (nombre en los primeros 32 B, terminado en 0).
- Primer dato en `0x10800`. Tamaños: mínimo 112 B, mediana 108 349 B (promedio de los dos centrales), máximo 5 597 734 B. Ninguna entrada vacía.
- **Nombres repetidos:** 2119 nombres (sin distinguir mayúsculas) aparecen más de una vez y cubren 4880 de las 8310 entradas; el nombre solo no identifica una entrada.
- Contenido por extensión (F-0009): ADX 4177, BIN 2688, TPL 896, TM2 200, GMI 155, JNT 48, GLI 48, GLC 30, MPL 38, CMB 27, RAW 2, GAI 1.
- `DATA/ADXCACHE.DIR` (18 B): texto `data\afsdata.afs` + CRLF (alta).
- **Relación con el ELF (F-0008, medido):** las rutas de archivo del ELF, en el orden en que aparecen, coinciden con la tabla de nombres del AFS en las 8310 posiciones (hay 8311 rutas candidatas con nombre presente en el AFS; la sobrante queda fuera de la comparación y no se sabe qué es). Cruce por nombre distinto: 5549 de 5552 nombres base están en el AFS (los 3 restantes son `AFSDATA.AFS`, `ADXCACHE.DIR` y `GX_JP.SFD`, archivos sueltos de la imagen). Hipótesis (media): la lista del ELF es el índice del AFS. Mecanismo de búsqueda en el código: pendiente.

## Video SFD

- `DATA/GX_JP.SFD` (81 299 456 B): pack header MPEG-PS (`00 00 01 BA`). Primer sequence header: 512×448, frame_rate_code 3 (25 fps según tabla MPEG), aspect code 12 (valor crudo, sin interpretar) (F-0011).
- El juego enlaza el middleware Sofdec (F-0005), así que probablemente lo reproduce con él (hipótesis). Si usa la IPU, el runtime tendría que emularla o decodificar MPEG en el host. Decodificador realmente usado: no medido, pendiente de traza.

## Cadenas de middleware

- 34 cadenas que coinciden con "Ver."/"Version"/"Build:" en el ELF (F-0005): 31 son versiones de librería y 3 son otras (ver abajo). Medido con `tools/re/inventory.py`.

| Librería | Versión | Build |
|---|---|---|
| ADXENC (`ADXENC.DLL` y `ADXENC/PS2EE`) | 1.10 | Jan 14 2005 |
| ADXF/PS2EE | 7.28 | Jan 14 2005 |
| ADXPS2 | 2.60 | Jan 14 2005 |
| ADXRT | 2810 | Jan 14 2005 |
| ADXT/PS2EE | 9.38s281 | Jan 14 2005 |
| CRI CFG/PS2EE | 1.002 | Jan 14 2005 |
| CVFS/PS2EE | 2.38 | Jan 14 2005 |
| DTR / DTX | 1.06 / 1.08 | Jan 14 2005 |
| DVCI/PS2EE | 2.71 | Jan 14 2005 |
| HTCI/PS2EE | 2.69 | Jan 14 2005 |
| LSC/PS2EE | 2.19 | Jan 14 2005 |
| MFCI/PS2EE | 1.10 | Jan 14 2005 |
| PL2ENC | 1.01 | Jan 14 2005 |
| PS2RNA | 1.31 | Jan 14 2005 |
| SJ/PS2EE, SJRMT, SJX | 6.30, 1.03, 1.08 | Jan 14 2005 |
| SKG/PS2EE | 0.64 | Jan 14 2005 |
| SRD/PS2EE | 2.22 | Jan 14 2005 |
| SVM/PS2EE | 1.57 | Jan 14 2005 |
| CRI CFT/PS2EE | 1.57 | Oct 6 2004 |
| CRI M2V / MPS / MPV (PS2EE) | 1.945 / 1.924 / 1.933 | Oct 6 2004 |
| CRI SFD / SFH / SFX / SUD (PS2EE) | 1.946 / 1.19 / 2.08 / 0.05 | Oct 6 2004 |
| MWSFD/PS2EE | 3.33s281 | Oct 6 2004 |

- Las otras 3 cadenas: `SFH Version 1.19SFH_VER_DATE` (versión de SFH concatenada con otra cadena) y dos mensajes de error: `E011081 mwPlySfdInit: Not compatible SFD Version.` y `Rssd bind failed !  Version = %08x`.
- Mensajes de error de CRI que contienen nombres de función (cantidad de cadenas, medido): `mwPlyCreateSofdec` 5, `mwPlySfdInit` 2, `sceCdSearchFile` 2, `dvCiOpen` 4, `htCiOpen` 4, `htCiGetFileSize` 5. Son candidatas para nombrar funciones, pero cada cadena hay que ubicarla por xref en Ghidra antes de nombrar nada (pendiente).

## Lo que NO se sabe todavía

- Número real de funciones: falta análisis con Ghidra. El conteo de palabras es solo cota superior.
- Cantidad y ubicación de microprogramas VU1/VU0: no medido (las búsquedas burdas hechas hasta ahora no son fiables y no se usan; se medirá con una traza en PCSX2).
- Si hay overlays o carga de ELF en runtime: `inventory.py` no encuentra cadenas `loadexec|sifloadmodule|sifloadelf|sifexecpro|loadelf` en el ELF (0), pero eso no lo descarta. Pendiente de traza en PCSX2.
- Mecanismo de búsqueda de archivos en el AFS por nombre.
- Formatos FJF, CMPS, SC (`53 43 01 00`), BMC y `03 02 05 20`: no identificados. No se afirma nada sobre ellos, en particular que CMPS esté comprimido. Pendiente: `docs/formats/` con herramienta de lectura. (2026-12-03: `CMPS` y `SC` quedaron identificados en FINDINGS F-0107.)
- Temporizado: 50 Hz frente a lógica por frames, no determinado.
- Imagen anterior "[60hz]": era una ISO modificada (ELF sha256 `66422b36…`, GX_JP.SFD de 87 132 160 B). Descartada; no se usa como referencia.
