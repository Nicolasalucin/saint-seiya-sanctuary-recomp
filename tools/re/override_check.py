#!/usr/bin/env python3
"""Compara los reemplazos de src/overrides/overrides.cpp con la traduccion de la misma funcion (sin correr el juego).

Necesita el codigo traducido con los enganches (eerecomp --overrides). Lo derivado del juego queda en --out, fuera del repo.
Uso: python tools/re/override_check.py [--generated DIR] [--include DIR] [--out DIR] [--rounds N]
"""
import argparse
import csv
import os
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
SS_ROOT = os.environ.get("SS_ROOT", "C:/ss-exp/ps2-native-recomp")
DIRECT = re.compile(r"if \(depth < kMaxDepth\) unit_\w+\(c, \d+u, depth \+ 1u\); else \{ c\.pc = (0x[0-9A-F]+)u; return; \}")


def extract(text, address, size):
    """Cuerpo traducido de la funcion [address, address+size) o None si no esta en este archivo."""
    start = re.search(rf"^L_{address:08X}:\n", text, re.M)
    if not start:
        return None
    body = []
    for line in text[start.start():].splitlines():
        label = re.match(r"L_([0-9A-F]{8}):", line)
        if label and int(label.group(1), 16) >= address + size or line.startswith("}"):
            break
        if "override_run(" not in line:
            body.append(DIRECT.sub(r"call(c, \1u, depth + 1u);", line))
    return "\n".join(body)


TAIL = re.compile(r"\[\[clang::musttail\]\] return (unit_\w+)\(c, (\d+)u, depth\);")


_INDEX = {}


def index(units):
    """Una sola pasada por las unidades: (entradas, {unidad: {case: etiqueta}}, {etiqueta: texto de su unidad})."""
    key = tuple(map(id, units))
    if key not in _INDEX:
        entries, cases, where = set(), {}, {}
        for text in units:
            found = re.findall(r"^    case (\d+)u: goto L_([0-9A-F]{8});", text, re.M)
            entries.update(a for _, a in found)
            name = re.search(r"^void (unit_\w+)\(Cpu &c", text, re.M)
            if name:
                cases[name.group(1)] = dict(found)
            for label in re.findall(r"^L_([0-9A-F]{8}):", text, re.M):
                where.setdefault(label, text)
        _INDEX[key] = (list(units), entries, cases, where)
    return _INDEX[key][1:]


def targets_of(units, body):
    """{(unidad, case): etiqueta} de las unidades que el cuerpo menciona."""
    cases = index(units)[1]
    return {(name, k): a for name in set(re.findall(r"(unit_\w+)\(c, ", body)) for k, a in cases.get(name, {}).items()}


def whole(units, address, size):
    """Como extract, pero junta una funcion partida entre dos unidades y convierte sus saltos de cola internos en goto."""
    where = index(units)[2]
    text = where.get(f"{address:08X}")
    body = extract(text, address, size) if text else None
    if not body:
        return None
    parts = [body]
    # continuacion: la unidad siguiente empieza en un multiplo de 16 KB dentro de la funcion
    limit = (address | 0x3FFF) + 1
    while limit < address + size:
        text = where.get(f"{limit:08X}")
        rest = extract(text, limit, address + size - limit) if text else None
        if rest:
            parts.append(rest)
        limit += 0x4000
    body = chr(10).join(parts)
    targets = targets_of(units, body)

    def local(match):
        label = targets.get((match.group(1), match.group(2)))
        return f"goto L_{label};" if label and f"L_{label}:" in body else match.group(0)

    return TAIL.sub(local, body)


SAVE = re.compile(r"st(32|64|128)\(\(c\.r\[29\]\.w\[0\](?: \+ (\d+)u)?\)(?: & ~15u)?, "
                  r"(?:c\.r\[(?:1[6-9]|2[0-3]|28|30|31)\]|c\.f\[(?:2\d|3[01])\])")
FRAME = re.compile(r"set32\(c\.r\[29\], c\.r\[29\]\.w\[0\] - (\d+)u\)")


DATA = re.compile(r"st(8|16|32|64|128)\(\(c\.r\[29\]\.w\[0\](?: \+ (\d+)u)?\)(?: & ~15u)?, [^;]*")


def save_slots(body):
    """Bytes (respecto del sp de entrada) donde el prologo guarda registros conservados. Todo otro byte de la pila es un dato."""
    slots, frame = set(), 0
    for line in body.splitlines():
        found = FRAME.search(line)
        if found and not frame:
            frame = int(found.group(1))
        for save in SAVE.finditer(line):
            start = int(save.group(2) or 0) - frame
            slots.update(range(start, start + int(save.group(1)) // 8))
        if "goto " in line or "call(" in line:  # fin del prologo
            break
    return slots


def hidden_stack(body, frame):
    """Bytes de la pila que el comparador no mira: los huecos de guardado y, en una funcion limpia de marco `frame`, los
    8 bytes de marca de la corrutina (salvo que el original escriba ahi un dato)."""
    slots = save_slots(body)
    if frame:
        data = {int(m.group(2) or 0) for m in DATA.finditer(body) if not SAVE.match(m.group(0))}
        if not any(o < 8 for o in data):
            slots |= set(range(-frame, -frame + 8))
    return slots


def clean_frames(source):
    return {int(a, 16): int(n) for a, n in re.findall(r"case 0x([0-9A-F]+)u: return start\(c, depth, (\d+),", source)}


def following(units, address, size):
    """Primera etiqueta despues del cuerpo que devuelve extract(): a donde sigue la funcion si no salta."""
    text = index(units)[2].get(f"{address:08X}")
    if not text:
        return None
    for line in text[re.search(rf"^L_{address:08X}:\n", text, re.M).start():].splitlines():
        label = re.match(r"L_([0-9A-F]{8}):", line)
        if label and int(label.group(1), 16) >= address + size:
            return label.group(1)
        if line.startswith("}"):
            return None
    return None


def jump(target):
    return f"{{ c.pc = 0x{target}u; call(c, 0x{target}u, depth); return; }}"


# Salidas incondicionales: jr, salto de cola (propio o de la traduccion) y `if (0 == 0)`. El `return` de una llamada que
# no vuelve es condicional y no cuenta.
EXIT = re.compile(r"(?:c\.pc = t; return; \}|depth\); return; \}|\[\[clang::musttail\]\] return [^;]+;)$|t = 0ull == 0ull;")


def ends_in_jump(body):
    """True si el final del cuerpo no se alcanza siguiendo de largo (p. ej. la copia del hueco de retardo tras un jr)."""
    targets = set(re.findall(r"goto L_([0-9A-F]{8});", body))
    for line in reversed(body.rstrip().splitlines()):
        if EXIT.search(line):
            return True
        label = re.match(r"L_([0-9A-F]{8}):", line)
        if label and label.group(1) in targets:
            return False
    return False


def external(body, units, after):
    """Saca de la funcion los saltos a codigo de otra: cada uno pasa a ser una llamada de cola por el despachador.

    `after` es la etiqueta que sigue al cuerpo (None si no hay): se agrega al final, por si la funcion sigue de largo.
    Lanza ValueError si un destino no es una entrada de la traduccion."""
    entries = index(units)[0]
    labels = set(re.findall(r"^L_([0-9A-F]{8}):", body, re.M))
    cases = targets_of(units, body)

    def go(target):
        if target not in entries:
            raise ValueError("destino sin entrada " + target)
        return jump(target)

    def tail(match):
        target = cases.get((match.group(1), match.group(2)))
        return go(target) if target else match.group(0)

    body = TAIL.sub(tail, body)
    body = re.sub(r"goto L_([0-9A-F]{8});", lambda m: m.group(0) if m.group(1) in labels else go(m.group(1)), body)
    if after and after in entries:
        body += "\n    " + jump(after)
    elif after and not ends_in_jump(body):
        raise ValueError("sigue de largo hacia algo sin entrada " + after)
    return body


def extents(path):
    """Bytes de cada funcion hasta la columna de fin del mapa: algunas siguen despues de su tamano (epilogo aparte)."""
    with open(path, newline="") as f:
        return {int(r["Start"], 16): max(int(r["Size"]), int(r["End"], 16) - int(r["Start"], 16)) for r in csv.DictReader(f)
                if not r["Name"].startswith(("entry", "caseD", "default"))}


def main():
    import progress
    parser = argparse.ArgumentParser()
    parser.add_argument("--generated", default=SS_ROOT + "/generated/saintseiya")
    parser.add_argument("--include", default=SS_ROOT + "/runtime/include")
    parser.add_argument("--out", default="D:/ss-tmp/override-check")
    parser.add_argument("--rounds", type=int, default=2000)
    parser.add_argument("--compiler", default="clang++")
    parser.add_argument("--overrides", default=str(ROOT / "src" / "overrides" / "overrides.cpp"))
    args = parser.parse_args()

    overrides = Path(args.overrides)
    sizes = extents(ROOT / "config" / "functions.csv")
    sizes.setdefault(0x002B5720, 8)
    units = [p.read_text(encoding="utf-8") for p in sorted(Path(args.generated).glob("unit_*.cpp"))]
    parts, found, missing, slots = [], [], [], []
    auto = overrides.parent / "overrides_auto.inc"
    frames = clean_frames(overrides.read_text(encoding="utf-8") + (auto.read_text(encoding="utf-8") if auto.exists() else ""))
    for address in sorted(progress.written(overrides.parent) | progress.automatic(overrides.parent)):
        body = whole(units, address, sizes.get(address, 0))
        if body is not None:
            body = external(body, units, following(units, address, sizes.get(address, 0)))
        if body is None:
            missing.append(address)
            continue
        found.append(address)
        slots += [f"{{0x{address:08X}u, {o}}}" for o in sorted(hidden_stack(body, frames.get(address, 0)))]
        # re-entrada por los retornos, para comparar tambien la reanudacion
        backs = sorted(set(re.findall(r"if \(c\.pc != (0x[0-9A-F]{8})u\)", body))
                       | set(re.findall(r"c\.pc = (0x[0-9A-F]{8})u \| kUnwind", body)))
        backs = [b for b in backs if f"L_{b[2:]}:" in body]
        entries = "".join(f"    if (c.pc == {b}u) goto L_{b[2:]};\n" for b in backs)
        body = entries + body
        parts.append(f"static void f_{address:08X}(Cpu &c, std::uint32_t depth) {{\n    (void)depth;\n{body}\n}}\n")
    if missing:
        sys.exit("sin traduccion: " + " ".join(f"{a:08X}" for a in missing))

    out = Path(args.out)
    out.mkdir(parents=True, exist_ok=True)
    table = ", ".join(f"{{0x{a:08X}u, orig::f_{a:08X}}}" for a in found)
    (out / "orig.inc").write_text(
        "namespace orig {\nusing namespace ps2;\n" + "".join(parts) + "}\n"
        "static const std::pair<std::uint32_t, void (*)(ps2::Cpu &, std::uint32_t)> originals[] = {" + table + "};\n"
        "static const std::pair<std::uint32_t, int> hidden_stack[] = {" + ", ".join(slots + ["{0u, 0}"]) + "};\n",
        encoding="utf-8")
    exe = out / "override_check.exe"
    subprocess.run([args.compiler, "-std=c++20", "-O1", "-msse4.2", "-ffp-contract=off", "-w", "-I", args.include,
                    "-I", str(out), f'-DOVERRIDES_CPP="{overrides.as_posix()}"',
                    str(ROOT / "tools" / "re" / "override_check.cpp"), "-o", str(exe)], check=True)
    sys.exit(subprocess.run([str(exe), str(args.rounds)]).returncode)


if __name__ == "__main__":
    main()
