#!/usr/bin/env python3
"""Mapa de las entradas de audio ADX de DATA/AFSDATA.AFS (solo lectura, desde la ISO del usuario).

Cruza el indice del AFS con las rutas que estan en el ejecutable (coinciden en orden, F-0008), clasifica cada ADX por la marca de
idioma de su carpeta (fr, jp, eu o sin marca), busca su pareja en otro idioma y lee de su cabecera canales, frecuencia y duracion.

Uso:  python tools/re/audio_map.py --iso <ruta.iso> [--out build/audio_map.csv]
El .csv lleva rutas sacadas del juego: queda en build/ (ignorado por git). El resumen que imprime son solo cuentas.
"""
from __future__ import annotations

import argparse
import collections
import csv
import re
import struct
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools" / "iso"))
sys.path.insert(0, str(ROOT / "tools" / "re"))
from inventory import find_iso, ordered_paths  # noqa: E402
from iso9660 import Iso, SECTOR  # noqa: E402

LANGS = ("fr", "jp", "eu")
PATH_RX = re.compile(r"[A-Za-z0-9_\-\\/.]+\.[A-Za-z0-9]{2,4}")


def afs_table(read, base: int) -> tuple[list[tuple[int, int]], list[str]]:
    """(offset, tamano) y nombre de cada entrada de un AFS; `read(offset, largo)` lee de la imagen."""
    head = read(base, 8)
    if head[:4] != b"AFS\x00":
        raise ValueError("sin firma AFS")
    count = struct.unpack_from("<I", head, 4)[0]
    toc = read(base + 8, count * 8 + 8)
    items = [struct.unpack_from("<II", toc, i * 8) for i in range(count)]
    names_off, names_size = struct.unpack_from("<II", toc, count * 8)
    if names_size != count * 48:
        raise ValueError("tabla de nombres con tamano inesperado")
    table = read(base + names_off, names_size)
    return items, [table[i * 48 : i * 48 + 32].split(b"\0")[0].decode("latin-1") for i in range(count)]


def match_paths(names: list[str], paths: list[str]) -> list[str]:
    """La ruta del ejecutable de cada entrada del AFS. Falla si el orden no coincide en todas las posiciones."""
    lower = {n.lower() for n in names}
    ordered = [p.replace("\\", "/").lower() for p in paths]
    ordered = [p for p in ordered if p.rsplit("/", 1)[-1] in lower]
    if len(ordered) < len(names):
        raise ValueError(f"faltan rutas: {len(ordered)} para {len(names)} entradas")
    for i, name in enumerate(names):
        if ordered[i].rsplit("/", 1)[-1] != name.lower():
            raise ValueError(f"el orden no coincide en la entrada {i}")
    return ordered[: len(names)]


def language(path: str) -> str:
    """La marca de idioma de la carpeta ('fr', 'jp', 'eu'), o '' si no tiene."""
    marks = [s for s in path.split("/")[:-1] if s in LANGS]
    return marks[-1] if marks else ""


def counterparts(path: str, known: set[str]) -> list[str]:
    """Marcas ('fr', 'jp', 'eu', 'sin') de las otras versiones de la misma ruta que existen."""
    parts = path.split("/")
    own = language(path)
    if own:
        at = max(i for i, s in enumerate(parts[:-1]) if s == own)
        candidates = {"sin": parts[:at] + parts[at + 1 :]}
        candidates.update({m: parts[:at] + [m] + parts[at + 1 :] for m in LANGS if m != own})
    else:
        candidates = {m: parts[:-1] + [m] + parts[-1:] for m in LANGS}
    return sorted(m for m, p in candidates.items() if "/".join(p) in known)


def adx_info(head: bytes) -> tuple[int, int, float] | None:
    """(canales, frecuencia, segundos) de una cabecera ADX (0x8000, big endian); None si no lo es."""
    if len(head) < 16 or head[:2] != b"\x80\x00":
        return None
    channels = head[7]
    rate, samples = struct.unpack_from(">II", head, 8)
    if not channels or not rate:
        return None
    return channels, rate, samples / rate


def summarize(rows: list[dict]) -> list[str]:
    out = [f"entradas ADX: {len(rows)}; sin cabecera ADX reconocida: {sum(1 for r in rows if r['channels'] == '')}"]
    by_lang = collections.Counter(r["language"] or "sin marca" for r in rows)
    out.append("por marca de idioma: " + ", ".join(f"{k} {v}" for k, v in sorted(by_lang.items())))
    pairs = collections.Counter((r["language"] or "sin marca", r["pairs"] or "ninguna") for r in rows)
    out.append("marca -> parejas existentes:")
    out += [f"  {lang} -> {other}: {n}" for (lang, other), n in sorted(pairs.items())]
    shape = collections.Counter((bool(r["language"] or r["pairs"]), r["channels"], r["rate"]) for r in rows)
    out.append("(tiene marca o pareja, canales, frecuencia): " + ", ".join(f"{k} {v}" for k, v in sorted(shape.items(), key=str)))
    return out


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--iso")
    ap.add_argument("--out", default=str(ROOT / "build" / "audio_map.csv"))
    a = ap.parse_args(argv)
    with Iso(find_iso(a.iso)) as iso:
        files = {e.path: e for e in iso.files()}
        elf = iso.read_all(files["SLES_532.01"])
        base = files["DATA/AFSDATA.AFS"].lba * SECTOR
        items, names = afs_table(iso.read, base)
        paths = match_paths(names, [s for _, s in ordered_paths(elf, PATH_RX)])
        known = set(paths)
        rows = []
        for i, ((offset, size), path) in enumerate(zip(items, paths)):
            if not path.endswith(".adx"):
                continue
            info = adx_info(iso.read(base + offset, 16)) if size >= 16 else None
            rows.append({"id": i, "size": size, "language": language(path), "pairs": "+".join(counterparts(path, known)),
                         "channels": info[0] if info else "", "rate": info[1] if info else "",
                         "seconds": f"{info[2]:.3f}" if info else "", "path": path})
    if not rows:
        print("no hay entradas ADX", file=sys.stderr)
        return 1
    out = Path(a.out)
    out.parent.mkdir(parents=True, exist_ok=True)
    temp = out.with_name(out.name + ".parcial")
    with open(temp, "w", newline="", encoding="utf-8") as f:
        w = csv.DictWriter(f, fieldnames=list(rows[0]), lineterminator="\n")
        w.writeheader()
        w.writerows(rows)
    temp.replace(out)
    print("\n".join(summarize(rows)))
    print(f"Escrito {out}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
