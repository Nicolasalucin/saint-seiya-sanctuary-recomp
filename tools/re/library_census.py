#!/usr/bin/env python3
"""Etiqueta las funciones de terceros (SDK de Sony, CRI) con la evidencia que hay en el propio ejecutable.

No hay bibliotecas originales para comparar codigo. La evidencia directa (confianza alta) es: un texto propio de la
biblioteca referenciado desde su principio, la instruccion `syscall`, o un identificador RPC del SDK. Las bibliotecas se
enlazan seguidas: lo que queda dentro de la zona de una biblioteca sin evidencia propia es confianza media.
Uso: python tools/re/library_census.py [--elf extracted/SLES_532.01] [--write docs/re/LIBRARIES.csv]
"""
import argparse
import re
import struct
from pathlib import Path

import progress

ROOT = Path(__file__).resolve().parents[2]
RULES = (
    ("CRI", r"^\s*(E\d{7,}|CRI [A-Z0-9]+/PS2|ADX[A-Z]*(_| +Ver| handle)|MWSF|MWPLY|SFD_|SFX_|SJ[A-Z]{0,2}_|SVM_|CVFS|DTX_|AIX|AHX|DVCI|PS2RNA|SRD:)"),
    ("Sony", r"^\s*(sce[A-Z]\w+|lib(pad|mc2?|cdvd|graph|dma|mpeg|ipu|vu0|kernl|dbc|sd)|PsIIlib|Need to re-setup lib)"),
)
# Zonas: (nombre, primera direccion, ultima direccion con evidencia). Fuera de ellas no se etiqueta por vecindad.
REGIONS = (("Sony", 0x00104000, 0x001349F8), ("CRI", 0x002BC700, 0x00314D50))
# Servidores RPC de los modulos del SDK: cdvdfsv 0x8000059x, padman 0x8000010x, dbcman 0x800013xx.
RPC = lambda value: value & 0xFFFFFFF0 in (0x80000590, 0x80000100) or value & 0xFFFFFF00 == 0x80001300


def segments(data):
    phoff, = struct.unpack_from("<I", data, 28)
    count, = struct.unpack_from("<H", data, 44)
    for i in range(count):
        kind, off, vaddr, _, filesz = struct.unpack_from("<5I", data, phoff + 32 * i)
        if kind == 1:
            yield vaddr, off, filesz


def reader(data):
    loaded = list(segments(data))

    def at(address, n):
        for vaddr, off, size in loaded:
            if vaddr <= address < vaddr + size:
                return data[off + address - vaddr: off + min(size, address - vaddr + n)]
        return b""

    return at


def references(code):
    """Direcciones formadas con lui + addiu/ori/carga dentro de una funcion."""
    high = {}
    for (word,) in struct.iter_unpack("<I", code[: len(code) // 4 * 4]):
        op, rs, rt, imm = word >> 26, word >> 21 & 31, word >> 16 & 31, word & 0xFFFF
        if op == 15:
            high[rt] = imm << 16
        elif rs in high and (op in (9, 13) or 32 <= op <= 39):
            signed = imm - 0x10000 if imm & 0x8000 and op != 13 else imm
            yield (high[rs] + signed) & 0xFFFFFFFF


def classify(text):
    return next((name for name, pattern in RULES if re.search(pattern, text)), None)


def evidence(at, start, size):
    """(biblioteca, motivo) si la funcion tiene evidencia propia, o None."""
    code = at(start, size)
    words = [w for (w,) in struct.iter_unpack("<I", code[: len(code) // 4 * 4])]
    for address in references(code):
        before, raw = at(address - 1, 1), at(address, 96).split(b"\0")[0]
        if before == b"\0" and len(raw) >= 4 and all(32 <= b < 127 or b in (9, 10, 13) for b in raw):
            kind = classify(raw.decode("ascii"))
            if kind:
                return kind, "texto"
    region = next((name for name, first, last in REGIONS if first <= start <= last), None)
    if region == "Sony":
        if 0x0000000C in words:
            return "Sony", "syscall"
        high = {}
        for word in words:
            op, rs, rt, imm = word >> 26, word >> 21 & 31, word >> 16 & 31, word & 0xFFFF
            if op == 15:
                high[rt] = imm << 16
            elif op in (9, 13) and rs in high and RPC(high[rs] | imm):
                return "Sony", "rpc"
    return None


def label(at, funcs):
    """{direccion: (biblioteca, confianza, motivo)}"""
    out = {}
    for start, size in funcs.items():
        found = evidence(at, start, size)
        region = next((name for name, first, last in REGIONS if first <= start <= last), None)
        if found and region == found[0]:
            out[start] = (found[0], "alta", found[1])
        elif region:
            out[start] = (region, "media", "zona")
    return out


MATH = {"acosf", "atan2f", "atanf", "cosf", "fabsf", "floorf", "fmodf", "logf", "powf", "sinf", "sqrtf", "tanf"}

GCC = {"adddf3", "subdf3", "muldf3", "divdf3", "extendsfdf2", "truncdfsf2", "floatsidf", "fixdfsi", "floatdidf", "fixdfdi"}  # double por software


def structure(path, funcs):
    """Las reconocidas por la forma de su codigo (no se pueden ejecutar aisladas): confianza media."""
    rows = [line.split(",", 2) for line in path.read_text(encoding="utf-8").splitlines()[1:] if line]
    return {int(a, 16): ("libc", "media", f"estructura:{name}") for a, name, _ in rows if int(a, 16) in funcs}


def behaviour(path, funcs):
    """Las que tools/re/probe_libc.py identifico ejecutandolas: mandan sobre la zona."""
    rows = [line.split(",") for line in path.read_text(encoding="utf-8").splitlines()[1:] if line]
    return {int(a, 16): ("libm" if name in MATH else "libgcc" if name in GCC else "libc", "alta", f"comportamiento:{name}")
            for a, name in rows if int(a, 16) in funcs}


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--elf", default=str(ROOT / "extracted" / "SLES_532.01"))
    parser.add_argument("--write")
    args = parser.parse_args()
    at = reader(Path(args.elf).read_bytes())
    funcs = progress.functions(ROOT / "config" / "functions.csv")
    labels = label(at, funcs)
    labels.update(structure(ROOT / "docs" / "re" / "libc_structure.csv", funcs))
    labels.update(behaviour(ROOT / "docs" / "re" / "libc_probe.csv", funcs))
    print(f"funciones: {len(funcs)}; de terceros: {len(labels)}")
    for name in [r[0] for r in REGIONS] + ["libc", "libm", "libgcc"]:
        for level in ("alta", "media"):
            chosen = [a for a, v in labels.items() if v[0] == name and v[1] == level]
            print(f"  {name} {level}: {len(chosen)} funciones, {sum(funcs[a] for a in chosen) // 1024} KB")
    # Control: una biblioteca casi no llama fuera de las zonas.
    total = leaving = 0
    for start, size in funcs.items():
        if not any(first <= start <= last for _, first, last in REGIONS):
            continue
        for (word,) in struct.iter_unpack("<I", at(start, size)[: size // 4 * 4]):
            if word >> 26 == 3:
                target = (word & 0x3FFFFFF) << 2
                total += 1
                leaving += not any(first <= target <= last + 0x800 for _, first, last in REGIONS)
    print(f"llamadas desde las zonas: {total}; hacia fuera: {leaving}")
    if args.write:
        rows = ["direccion,bytes,biblioteca,confianza,motivo"]
        rows += [f"{a:08X},{funcs[a]},{v[0]},{v[1]},{v[2]}" for a, v in sorted(labels.items())]
        Path(args.write).write_text("\n".join(rows) + "\n", encoding="utf-8", newline="\n")


if __name__ == "__main__":
    main()
