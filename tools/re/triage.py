#!/usr/bin/env python3
"""Reparte las funciones de config/functions.csv entre bibliotecas y tres clases de codigo del juego, mirando sus instrucciones.

  biblioteca  esta en docs/re/LIBRARIES.csv (evidencia y confianza de cada fila, alli)
  vectorial   usa VU0 (COP2, lqc2/sqc2), MMI de 128 bits, lq/sq fuera de la pila, COP0/cache/syscall o forma direcciones de
              registros de hardware (lui 0x1000/0x1200/0x7000): revision a mano
  trivial     menos de 15 instrucciones y nada de lo anterior
  estandar    el resto
La clase sale solo de las instrucciones; no dice que hace la funcion. "Sin biblioteca" no demuestra que sea codigo propio.
Uso: python tools/re/triage.py [--elf extracted/SLES_532.01] [--write docs/re/TRIAGE.csv]
"""
import argparse
import collections
import csv
import struct
from pathlib import Path

import library_census
import override_check
import progress

ROOT = Path(__file__).resolve().parents[2]
MMI_128 = {0x08, 0x09, 0x28, 0x29, 0x30, 0x31, 0x34, 0x36, 0x37, 0x3C, 0x3E, 0x3F}  # funct de la clase MMI que usan 128 bits


def reason(words):
    """Primer motivo para mandar la funcion a revision manual, o None."""
    for word in words:
        op, rs, imm, funct = word >> 26, word >> 21 & 31, word & 0xFFFF, word & 63
        if op in (0x12, 0x36, 0x3E):
            return "vu0"
        if op == 0x1C and funct in MMI_128:
            return "mmi"
        if op in (0x1E, 0x1F) and rs not in (29, 30):
            return "128 bits"
        if op in (0x10, 0x2F) or (op == 0 and funct == 0x0C):
            return "sistema"
        if op == 0x0F and imm in (0x1000, 0x1100, 0x1200, 0x7000):
            return "hardware"
    return None


def classify(words):
    why = reason(words)
    if why:
        return "vectorial", why
    return ("trivial" if len(words) < 15 else "estandar"), ""


def words_of(at, start, size):
    code = at(start, size)
    return [w for (w,) in struct.iter_unpack("<I", code[: len(code) // 4 * 4])]


def libraries(path):
    with open(path, newline="", encoding="utf-8") as f:
        return {int(r["direccion"], 16): r["biblioteca"] for r in csv.DictReader(f)}


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--elf", default=str(ROOT / "extracted" / "SLES_532.01"))
    parser.add_argument("--write")
    args = parser.parse_args()
    at = library_census.reader(Path(args.elf).read_bytes())
    sizes = override_check.extents(ROOT / "config" / "functions.csv")
    third = libraries(ROOT / "docs" / "re" / "LIBRARIES.csv")
    rows = []
    for start in sorted(progress.functions(ROOT / "config" / "functions.csv")):
        words = words_of(at, start, sizes[start])
        kind, why = ("biblioteca", third[start]) if start in third else classify(words)
        rows.append((start, len(words), kind, why))
    count = collections.Counter(r[2] for r in rows)
    print(f"funciones: {len(rows)}; " + "; ".join(f"{k}: {count[k]}" for k in ("biblioteca", "trivial", "estandar", "vectorial")))
    print("vectoriales por motivo:", dict(collections.Counter(r[3] for r in rows if r[2] == "vectorial")))
    print("sin codigo en el ELF:", sum(1 for r in rows if r[1] == 0))
    if args.write:
        lines = ["direccion,instrucciones,clase,motivo"] + [f"{a:08X},{n},{k},{w}" for a, n, k, w in rows]
        Path(args.write).write_text("\n".join(lines) + "\n", encoding="utf-8", newline="\n")


if __name__ == "__main__":
    main()
