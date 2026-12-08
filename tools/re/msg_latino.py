#!/usr/bin/env python3
"""Textos de comic/ en castellano -> latino (F-0113): exporta a CSV, aplica las sustituciones seguras y reempaqueta.

Solo los msg*_sp.bin (43 archivos, 1620 lineas; F-0107). Los 30 FJF de battle/holiday/pope/title/result no tienen idioma
identificado y quedan fuera. Cada linea se reemplaza en su sitio: el archivo conserva N, la tabla de comienzos se recalcula y el
terminador de la linea (0x0000 0x00FF) se mantiene. Lo que las sustituciones no cubren (vosotros/ustedes y conjugaciones) se
marca en la columna `revisar` y no se cambia sola.

Uso:
  python tools/re/msg_latino.py export --iso <iso> --out build/msg_sp.csv
  python tools/re/msg_latino.py apply  --iso <iso> --csv build/msg_sp.csv --out <carpeta>
  (apply escribe <id>.bin por cada archivo cambiado, id = entrada del AFS, y indice.csv con id;archivo)
El CSV tiene `;` como separador y UTF-8 con BOM. Se edita la columna `texto_latino`; `apply` escribe solo los archivos que cambian.
No imprime texto del juego por consola.
"""
import argparse
import csv
import os
import re
import struct
import sys

sys.path[:0] = [os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "iso"), os.path.dirname(os.path.abspath(__file__))]
import msg_text as mt  # noqa: E402
import scene_script as ss  # noqa: E402

# Sustituciones seguras (palabra completa). Ampliar solo con revision.
SAFE = [(r"\bAtenea\b", "Athena"), (r"\batenea\b", "athena")]
# Marcas para revision humana: no se cambian solas.
REVIEW = re.compile(r"\b(vosotr\w*|vuestr\w*|os|sois|vais|\w+[áéÁÉ]is)\b", re.IGNORECASE)
TERMINATORS = (0, 0xFF)
COLUMNS = ["archivo", "linea", "texto_original", "texto_latino", "revisar"]


def convert(text):
    """(texto_latino, marcas): aplica SAFE y devuelve las palabras que piden revision (sobre el texto ya convertido)."""
    out = text
    for rx, rep in SAFE:
        out = re.sub(rx, rep, out)
    return out, sorted(set(m.group(0) for m in REVIEW.finditer(out)))


def text_of(units):
    """Texto de una linea (lista de u16) igual que ss.msg_lines: sin los terminadores del final."""
    end = len(units)
    while end and units[end - 1] in TERMINATORS:
        end -= 1
    return "".join(map(chr, units[:end]))


def replace_text(units, text):
    """Lista de u16 de la linea con `text` en lugar del texto, manteniendo el terminador original."""
    end = len(units)
    while end and units[end - 1] in TERMINATORS:
        end -= 1
    suffix = list(units[end:])
    new = list(struct.unpack("<%dH" % (len(text.encode("utf-16-le")) // 2), text.encode("utf-16-le")))
    if any(u in TERMINATORS for u in new):
        raise ValueError("el texto nuevo contiene 0x0000 o 0x00FF y romperia la linea")
    return new + suffix


def replace_lines(data, texts):
    """Archivo con las lineas `texts` (misma cantidad que el original). La cabecera FJF se conserva."""
    units = mt.read(data)
    if len(units) != len(texts):
        raise ValueError("cantidad de lineas distinta: %d en el original, %d nuevas" % (len(units), len(texts)))
    # una linea que no cambia se deja tal cual (bytes originales), aunque tenga codigos que no son texto
    new = [u if t == text_of(u) else replace_text(u, t) for u, t in zip(units, texts)]
    return mt.rebuild(data, new)


def lines_of(data):
    """Texto de cada linea, sin terminadores (lo mismo que ss.msg_lines sobre el cuerpo)."""
    return ss.msg_lines(mt.split(data)[1])


def sp_paths(paths):
    """Solo los textos (msg*_sp.bin). comic/scn/*_sp.bin son guiones SC, no textos (F-0107)."""
    return [p for p in paths if p.startswith("comic/") and "msg" in p.rsplit("/", 1)[-1] and p.endswith("_sp.bin")]


def plain(text):
    """Solo letras latinas, signos y puntuacion general. Una linea con kana, kanji o simbolos de ancho completo (F-0113:
    82 lineas de los msg _sp los tienen) no se traduce: se deja tal cual."""
    return all(0x20 <= ord(c) <= 0x7E or (0xA0 <= ord(c) <= 0x24F and ord(c) != 0xFF) or 0x2000 <= ord(c) <= 0x206F for c in text)


def export_rows(entries):
    """entries: [(archivo, texto_original)] por archivo. Devuelve filas para el CSV."""
    rows = []
    for archivo, data in entries:
        for n, text in enumerate(lines_of(data)):
            if plain(text):
                latino, marks = convert(text)
                note = " ".join(marks)
            else:
                latino, note = text, "no se traduce: caracteres no latinos"
            rows.append({"archivo": archivo, "linea": n, "texto_original": text, "texto_latino": latino,
                         "revisar": note})
    return rows


def write_csv(path, rows):
    os.makedirs(os.path.dirname(os.path.abspath(path)), exist_ok=True)
    tmp = path + ".tmp"  # escribir a temporal y mover al final: una falla no deja un CSV a medias
    with open(tmp, "w", encoding="utf-8-sig", newline="") as fh:
        w = csv.DictWriter(fh, fieldnames=COLUMNS, delimiter=";")
        w.writeheader()
        w.writerows(rows)
    os.replace(tmp, path)


def read_csv(path):
    with open(path, encoding="utf-8-sig", newline="") as fh:
        return list(csv.DictReader(fh, delimiter=";"))


def apply_rows(originals, rows):
    """originals: {archivo: bytes}. Devuelve {archivo: bytes nuevos} solo para los archivos con cambios."""
    by_file = {}
    for r in rows:
        by_file.setdefault(r["archivo"], {})[int(r["linea"])] = r["texto_latino"]
    changed = {}
    for archivo, edits in by_file.items():
        data = originals[archivo]
        texts = lines_of(data)
        for n, t in edits.items():
            if plain(texts[n]):  # las lineas no latinas no se cambian aunque el CSV las edite
                texts[n] = t
        if texts != lines_of(data):
            changed[archivo] = replace_lines(data, texts)
    return changed


def main(argv=None):
    from iso9660 import Iso, SECTOR  # noqa: E402
    import audio_map as am  # noqa: E402
    from inventory import ordered_paths  # noqa: E402

    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    sub = ap.add_subparsers(dest="cmd", required=True)
    ex = sub.add_parser("export")
    ex.add_argument("--iso", required=True)
    ex.add_argument("--out", required=True)
    ap_ = sub.add_parser("apply")
    ap_.add_argument("--iso", required=True)
    ap_.add_argument("--csv", required=True)
    ap_.add_argument("--out", required=True)
    a = ap.parse_args(argv)
    with Iso(a.iso) as iso:
        files = {e.path: e for e in iso.files()}
        base = files["DATA/AFSDATA.AFS"].lba * SECTOR
        items, names = am.afs_table(iso.read, base)
        e = files["SLES_532.01"]
        elf = iso.read(e.lba * SECTOR, e.size)
        paths = [p.replace("\\", "/") for p in am.match_paths(names, [p for _, p in ordered_paths(elf, am.PATH_RX)])]
        ids = {p: i for i, p in enumerate(paths)}  # el id es la posicion en la tabla del AFS (como scene_script)
        originals = {}
        for p in sp_paths(paths):
            i = paths.index(p)
            originals[p] = iso.read(base + items[i][0], items[i][1])
    if a.cmd == "export":
        rows = export_rows(originals.items())
        write_csv(a.out, rows)
        marked = sum(1 for r in rows if r["revisar"])
        print("archivos: %d | lineas: %d | con marca para revisar: %d -> %s" % (len(originals), len(rows), marked, a.out))
        return 0
    rows = read_csv(a.csv)
    changed = apply_rows(originals, rows)
    os.makedirs(a.out, exist_ok=True)
    # Se nombran por id de entrada AFS, como --custom-audio (F-0113). indice.csv dice de que archivo es cada id.
    index = [(ids[archivo], archivo) for archivo in sorted(changed)]
    for entry_id, archivo in index:
        with open(os.path.join(a.out, "%d.bin" % entry_id), "wb") as fh:
            fh.write(changed[archivo])
    with open(os.path.join(a.out, "indice.csv"), "w", encoding="utf-8", newline="") as fh:
        fh.write("id;archivo\n")
        for entry_id, archivo in index:
            fh.write("%d;%s\n" % (entry_id, archivo))
    print("archivos con cambios: %d de %d -> %s" % (len(changed), len(originals), a.out))
    return 0


if __name__ == "__main__":
    sys.exit(main())
