#!/usr/bin/env python3
"""Borradores de reemplazos: pasa la traduccion de cada funcion de un rango al estilo de src/overrides/ y los compara.

El borrador es equivalente pero todavia no es codigo legible: hay que entenderlo, nombrarlo y recien ahi pasarlo a
src/overrides/. Sale fuera del repo (--out) porque es codigo derivado del juego sin revisar.
Uso: python tools/re/skeleton.py 0x353000-0x357000 [--generated DIR] [--out DIR]
"""
import argparse
import os
import re
import subprocess
import sys
from pathlib import Path

import override_check
import progress

ROOT = Path(__file__).resolve().parents[2]
SS_ROOT = os.environ.get("SS_ROOT", "C:/ss-exp/ps2-native-recomp")
NAMES = ("zero at v0 v1 a0 a1 a2 a3 t0 t1 t2 t3 t4 t5 t6 t7 s0 s1 s2 s3 s4 s5 s6 s7 t8 t9 k0 k1 gp sp s8 ra").split()
HEX = r"0x[0-9A-F]+"


def tidy(body):
    """Traduccion de una funcion -> cuerpo con los ayudantes de overrides.cpp. Lanza ValueError si no se puede."""
    labels = set(re.findall(r"^(L_[0-9A-F]{8}):", body, re.M))
    outside = set(re.findall(r"goto (L_[0-9A-F]{8})", body)) - labels
    if outside:
        raise ValueError("salta fuera de la funcion")
    body = re.sub(rf"c\.r\[31\]\.sd\[0\] = static_cast<std::int32_t>\(({HEX})u\); (.*?) call\(c, ({HEX})u, depth \+ 1u\); "
                  r"if \(c\.pc != \1u\) \[\[unlikely\]\] return;", r"\2 CALL(\3u, \1u);", body)
    body = re.sub(rf"const std::uint32_t t = c\.r\[(\d+)\]\.w\[0\]; c\.r\[31\]\.sd\[0\] = static_cast<std::int32_t>\(({HEX})u\); "
                  r"(.*?) c\.pc = t; call\(c, t, depth \+ 1u\); if \(c\.pc != \2u\) \[\[unlikely\]\] return;",
                  r"const std::uint32_t t = c.r[\1].w[0]; \3 if (!jal(c, t, \2u, depth)) return true;", body)
    body = re.sub(r"\{ c\.pc = ({HEX})u; call\(c, \1u, depth\); return; \}".replace("{HEX}","0x[0-9A-F]+"), r"return tail(c, \1u, depth);", body)
    body = re.sub(r"\breturn;", "return true;", body)
    if re.search(r"\bunit_|\bdispatch\(|\bcall\(c|c\.base", body):
        raise ValueError("salto o llamada sin soporte")
    body = re.sub(r"set32\(c\.r\[(\d+)\], ld32\(\(c\.r\[(\d+)\]\.w\[0\] \+ (\d+)u\)\)\);", r"lw(c, Reg(\1), Reg(\2), \3);", body)
    body = re.sub(r"set32\(c\.r\[(\d+)\], 0u \+ (\d+)u\);", r"li(c, Reg(\1), \2);", body)
    body = re.sub(r"c\.r\[(\d+)\]\.d\[0\] = c\.r\[(\d+)\]\.d\[0\] \+ 0ull;", r"move(c, Reg(\1), Reg(\2));", body)
    body = re.sub(r"Reg\((\d+)\)|(?<=c\.r\[)(\d+)(?=\])", lambda m: NAMES[int(m.group(1) or m.group(2))], body)
    return body


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("range")
    parser.add_argument("--generated", default=SS_ROOT + "/generated/saintseiya")
    parser.add_argument("--out", default="D:/ss-tmp/drafts")
    args = parser.parse_args()
    low, high = (int(x, 16) for x in args.range.split("-"))
    sizes = progress.functions(ROOT / "config" / "functions.csv")
    units = [p.read_text(encoding="utf-8") for p in sorted(Path(args.generated).glob("unit_*.cpp"))]

    source = (ROOT / "src" / "overrides" / "overrides.cpp").read_text(encoding="utf-8")
    head = source[:source.index("// ------")]
    functions, cases, skipped = [], [], []
    for address in sorted(a for a in sizes if low <= a < high):
        body = next((b for b in (override_check.extract(u, address, sizes[address]) for u in units) if b), None)
        try:
            if body is None:
                raise ValueError("sin traduccion")
            functions.append(f"bool f_{address:08X}(Cpu &c, std::uint32_t depth) {{\n    (void)depth;\n{tidy(body)}\n}}\n")
            cases.append(f"    case 0x{address:08X}u: return f_{address:08X}(c, depth);\n")
        except ValueError as why:
            skipped.append(f"{address:08X} ({why})")
    out = Path(args.out)
    out.mkdir(parents=True, exist_ok=True)
    (out / "draft.cpp").write_text(
        head + "".join(functions) + "bool run(Cpu &c, std::uint32_t pc, std::uint32_t depth) {\n    switch (pc) {\n"
        + "".join(cases) + "    default: return false;\n    }\n}\n}  // namespace\n}  // namespace ps2\n",
        encoding="utf-8", newline=chr(10))
    print(f"{len(cases)} borradores en {out / 'draft.cpp'}; sin borrador: {len(skipped)} {' '.join(skipped)}")
    sys.stdout.flush()
    sys.exit(subprocess.run([sys.executable, str(Path(override_check.__file__)), "--generated", args.generated,
                             "--overrides", str(out / "draft.cpp"), "--out", str(out / "check")]).returncode)


if __name__ == "__main__":
    main()
