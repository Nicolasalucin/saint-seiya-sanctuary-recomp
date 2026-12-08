#!/usr/bin/env python3
"""Avance de la reescritura a mano: funciones de config/functions.csv contra los `case` de src/overrides/.

Todas las funciones ya corren traducidas a C++ por la herramienta; esto cuenta solo las escritas a mano.
El total son las filas del mapa de Ghidra que no son `entry_*`, `caseD_*` ni `default*` (trozos internos): es una aproximacion, no la cifra real del juego.
"Escrita" no significa verificada: la prueba de cada una esta en docs/re/FINDINGS.md.

Uso: python tools/re/progress.py [--range 0x353000-0x357000] [--list]
"""
import argparse
import collections
import csv
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]


def functions(path):
    with open(path, newline="") as f:
        return {int(r["Start"], 16): int(r["Size"]) for r in csv.DictReader(f) if not r["Name"].startswith(("entry", "caseD", "default"))}


def written(folder):
    found = set()
    for source in Path(folder).glob("*.cpp"):
        found |= {int(a, 16) for a in re.findall(r"case\s+0x([0-9A-Fa-f]+)u?\s*:", source.read_text(encoding="utf-8"))}
    return found


def automatic(folder):
    """Reemplazos de tools/re/batch_recomp.py (overrides_auto.inc): pasaje mecanico, se cuentan aparte."""
    path = Path(folder) / "overrides_auto.inc"
    text = path.read_text(encoding="utf-8") if path.exists() else ""
    return {int(a, 16) for a in re.findall(r"case 0x([0-9A-F]+)u:", text)}


def discovered(folder):
    """Direccion -> (nombre, confianza) de las funciones con nombre en config/symbols/*.csv."""
    found = {}
    for source in sorted(Path(folder).glob("*.csv")):
        with open(source, newline="", encoding="utf-8") as f:
            for r in csv.DictReader(f):
                if r.get("kind") == "function" and r.get("name"):
                    found[int(r["address"], 16)] = (r["name"], r["confidence"])
    return found


def addresses(path):
    """Una direccion hexadecimal por linea; se ignora lo que sigue a '#'."""
    if not Path(path).exists():
        return set()
    lines = (l.split("#")[0].strip() for l in Path(path).read_text(encoding="utf-8").splitlines())
    return {int(l, 16) for l in lines if l}


def report(funcs, names, done, hooked=frozenset(), tested=frozenset(), auto=frozenset(), classes=None):
    """Contenido de docs/re/PROGRESO.md."""
    zones = (("Juego", 0, 1 << 32), ("Pantalla de idiomas", 0x353000, 0x357000))
    out = ["# Avance de las funciones", "",
           "Generado con `python tools/re/progress.py --write`; no editar a mano.",
           "Descubierta = con nombre en `config/symbols/`. Escrita = reescrita a mano en `src/overrides/` (no implica verificada).",
           "El total es aproximado (mapa de Ghidra).",
           f"Enganchadas (config/overrides.txt): {len(hooked)}. Probadas en el juego (config/overrides_tested.txt): "
           f"{len(tested & done)} de {len(done)} escritas.", "",
           "| Zona | Total | Descubiertas | Escritas a mano |", "|---|---|---|---|"]
    for title, low, high in zones:
        total = summary(funcs, done, low, high)[1]
        known = summary(funcs, set(names), low, high)[0]
        hand = summary(funcs, done, low, high)[0]
        out.append(f"| {title} | {total} | {known} ({100 * known / total if total else 0:.2f} %) "
                   f"| {hand} ({100 * hand / total if total else 0:.2f} %) |")
    if auto:
        out += ["", f"Reemplazos automaticos (`overrides_auto.inc`; pasaje mecanico, no es codigo entendido, no cuenta como escrita): "
                f"{len(auto)}."]
    if classes:
        total = sum(classes.values())
        out += ["", "Reparto de `tools/re/triage.py` (por instrucciones; detalle en `TRIAGE.csv`):", "",
                "| Clase | Funciones |", "|---|---|"]
        out += [f"| {k} | {n} |" for k, n in sorted(classes.items(), key=lambda x: -x[1])] + [f"| total | {total} |"]
    out += ["", "| Direccion | Nombre | Confianza | Escrita | Probada en el juego |", "|---|---|---|---|---|"]
    for a in sorted(set(names) | done):
        name, confidence = names.get(a, ("(sin nombre)", "-"))
        out.append(f"| 0x{a:08X} | {name} | {confidence} | {'si' if a in done else 'no'} | {'si' if a in tested else 'no'} |")
    return "\n".join(out) + "\n"


def triage_counts(path=ROOT / "docs" / "re" / "TRIAGE.csv"):
    if not Path(path).exists():
        return {}
    with open(path, newline="", encoding="utf-8") as f:
        return dict(collections.Counter(r["clase"] for r in csv.DictReader(f)))


def summary(funcs, done, low=0, high=1 << 32):
    inside = {a: s for a, s in funcs.items() if low <= a < high}
    hits = [a for a in inside if a in done]
    return len(hits), len(inside), sum(inside[a] for a in hits), sum(inside.values())


def line(title, result):
    n, total, size, total_size = result
    pct = lambda a, b: 100.0 * a / b if b else 0.0
    return (f"{title}: {n} de {total} funciones escritas a mano ({pct(n, total):.2f} %), faltan {total - n}; "
            f"{size} de {total_size} bytes ({pct(size, total_size):.2f} %)")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--range", help="inicio-fin en hexadecimal")
    parser.add_argument("--list", action="store_true", help="lista las escritas")
    parser.add_argument("--write", action="store_true", help="regenera docs/re/PROGRESO.md")
    args = parser.parse_args()
    funcs, done = functions(ROOT / "config" / "functions.csv"), written(ROOT / "src" / "overrides")
    names = discovered(ROOT / "config" / "symbols")
    if args.write:
        (ROOT / "docs" / "re" / "PROGRESO.md").write_text(report(funcs, names, done, addresses(ROOT / "config" / "overrides.txt"),
                                                              addresses(ROOT / "config" / "overrides_tested.txt"),
                                                              automatic(ROOT / "src" / "overrides"), triage_counts()), encoding="utf-8", newline="\n")
    known = summary(funcs, set(names))
    print(f"Descubiertas (con nombre): {known[0]} de {known[1]}")
    print(line("Juego", summary(funcs, done)))
    print(line("Pantalla de idiomas", summary(funcs, done, 0x353000, 0x357000)))
    if args.range:
        low, high = (int(x, 16) for x in args.range.split("-"))
        print(line(args.range, summary(funcs, done, low, high)))
    if args.list:
        print(" ".join(f"{a:08X}" for a in sorted(done)))
    unknown = sorted(done - set(funcs))
    if unknown:
        print("Escritas que no estan en el mapa: " + " ".join(f"{a:08X}" for a in unknown))


if __name__ == "__main__":
    main()
