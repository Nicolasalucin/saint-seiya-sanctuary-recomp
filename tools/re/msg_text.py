#!/usr/bin/env python3
"""Textos msg*.bin (F-0111, F-0112): leer y reconstruir sin cambios, byte a byte.

Formato (F-0107): u16 N; N u16 con el comienzo de cada linea, en unidades de 2 bytes (el primero es N+1); despues, cada linea
en UTF-16LE con su terminador. Los 288 archivos de la ISO lo cumplen: 258 directos (comic/) y 30 con cabecera FJF de 64 bytes
(battle/, holiday/, pope/, title/, result/; F-0112).

Uso: python tools/re/msg_text.py --iso <ruta.iso>   (solo lectura; cuenta, no imprime el texto del juego)
"""
import argparse
import collections
import os
import struct
import sys

sys.path[:0] = [os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "iso"), os.path.dirname(os.path.abspath(__file__))]
import scene_script as ss  # noqa: E402  (msg_units: la lectura ya usada en F-0107)

FJF_MAGIC = b"FJF\0"
FJF_HEAD = 0x40  # F-0112: cabecera de 64 bytes, no interpretada; el cuerpo es el mismo formato


def split(data):
    """(cabecera, cuerpo): la cabecera es b'' en el formato directo y los 64 bytes de FJF en los otros."""
    if data[:4] == FJF_MAGIC:
        return data[:FJF_HEAD], data[FJF_HEAD:]
    return b"", data


def build(units):
    """Vuelve a armar el cuerpo a partir de las lineas (cada una como lista de u16, con su terminador)."""
    n = len(units)
    offsets, pos = [], n + 1
    for u in units:
        offsets.append(pos)
        pos += len(u)
    head = struct.pack("<%dH" % (n + 1), n, *offsets)
    body = b"".join(struct.pack("<%dH" % len(u), *u) for u in units)
    return head + body


def read(data):
    """Lineas como listas de u16 del cuerpo (sin la cabecera FJF). Lanza ValueError si el cuerpo no tiene el formato."""
    return ss.msg_units(split(data)[1])


def verify(data):
    """True si el archivo se reconstruye identico (cabecera y cuerpo, mismos bytes). Lanza ValueError si no tiene el formato."""
    return split(data)[0] + build(read(data)) == data


def rebuild(data, units):
    """Archivo con las lineas `units` y la cabecera que tenia `data`."""
    return split(data)[0] + build(units)


def main(argv=None):
    from iso9660 import Iso, SECTOR  # noqa: E402
    import audio_map as am  # noqa: E402
    from inventory import ordered_paths  # noqa: E402

    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--iso", required=True)
    a = ap.parse_args(argv)
    with Iso(a.iso) as iso:
        files = {e.path: e for e in iso.files()}
        base = files["DATA/AFSDATA.AFS"].lba * SECTOR
        items, names = am.afs_table(iso.read, base)
        e = files["SLES_532.01"]
        elf = iso.read(e.lba * SECTOR, e.size)
        paths = [p.replace("\\", "/") for p in am.match_paths(names, [p for _, p in ordered_paths(elf, am.PATH_RX)])]
        msg = [p for p in paths if "msg" in p.rsplit("/", 1)[-1] and p.endswith(".bin")]
        count = collections.Counter()
        for p in msg:
            i = paths.index(p)
            d = iso.read(base + items[i][0], items[i][1])
            try:
                count[("FJF " if d[:4] == FJF_MAGIC else "") + ("identico" if verify(d) else "distinto")] += 1
            except (ValueError, struct.error):
                count["formato inesperado"] += 1
    print("msg*.bin: %d" % len(msg), dict(count))
    return 0 if count.get("distinto", 0) == 0 and count.get("formato inesperado", 0) == 0 else 1


if __name__ == "__main__":
    sys.exit(main())
