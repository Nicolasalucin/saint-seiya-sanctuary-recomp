# «Latino»: opción de idioma del port

## Uso
1. `python tools/latino/build.py --iso <iso> --out <carpeta fuera del repo>`. Usa `build/msg_sp.csv` (tu CSV revisado) si existe, u otro con `--csv`; sin ninguno solo cambia «Atenea» por «Athena» (16 textos en vez de 23). El launcher hace esto con el botón «Crear archivos de Latino».
2. `ps2run ... --latino <carpeta>`.

## Carpeta
| Archivo | Cuándo lo sirve el runtime |
|---|---|
| `siempre/<id>.bin` | siempre que se use `--latino` (hoy `8288.bin`) |
| `<id>.bin` | solo con «Latino» elegido (los `msg*_sp.bin` que cambian) |

`<id>` es la posición en la tabla de `AFSDATA.AFS`. El archivo reemplaza la entrada entera y **no puede ser más grande** que la original; si es más chico se completa con ceros. La elección se guarda en `<memory card>.latino` (`1` o `0`).

## Imágenes propias
`--templates <carpeta>` exporta las dos como PNG; `--row-png` y `--title-png` las vuelven a meter.

| Imagen de 8288 | Tamaño | Contenido |
|---|---|---|
| 1 (`latino_fila.png`) | 240x56 | bandera a la izquierda (columnas 0 a 63) y nombre |
| 8 (`latino_titulo.png`) | 136x48 | título sobre la lista |

PNG RGBA de 8 bits, sin entrelazado, del tamaño exacto. Fondo transparente. Hasta 256 colores; si hay más, la herramienta reduce la precisión del color.

Dentro del juego cada imagen es un TIM3 de 8 bits con paleta RGBA8888 (CSM1) y alfa de 0 a 128 (`DESCUBRIMIENTOS_PS2.txt`, sección TIM2).
