#!/usr/bin/env python3
"""Deja un arbol publicable: sin codigo automatico ni enganches suyos.

  recomp DIR   sobre una copia del repo en DIR: vacia overrides_auto.inc, deja en config/overrides.txt solo lo escrito a
               mano y regenera docs/re/PROGRESO.md.
  decomp DIR   arma en DIR el repositorio de avance: las funciones a mano, los mapas y la documentacion (lista cerrada).
               El README sale de tools/release/README-decomp.md con las cifras calculadas.
Uso: python tools/release/public_tree.py recomp|decomp <carpeta>
"""
import argparse
import collections
import csv
import re
import shutil
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools" / "re"))
import batch_recomp  # noqa: E402
import progress  # noqa: E402

DECOMP = ["LICENSE", "config/functions.csv", "config/overrides_tested.txt", "src/overrides/overrides.cpp",
          "docs/re/LIBRARIES.csv", "docs/re/TRIAGE.csv", "docs/formats/README.md", "docs/formats/FORMATOS.md",
          "docs/formats/DESCUBRIMIENTOS_PS2.txt", "docs/formats/latino.md", "tools/re/progress.py",
          "tools/re/library_census.py", "tools/re/triage.py"]


def hand_hooks(hooks, overrides):
    """Lineas de config/overrides.txt que hacen falta para lo escrito a mano (entradas y retornos de sus corrutinas)."""
    source = (overrides / "overrides.cpp").read_text(encoding="utf-8")
    listed = re.search(r"kCleanReturns\[\] = \{([^}]*)\}", source).group(1)
    wanted = progress.written(overrides) | {int(a, 16) for a in re.findall(r"0x[0-9A-F]+", listed)}
    kept = []
    for line in hooks.splitlines():
        address = line.split("#")[0].strip()
        if not address or int(address, 16) in wanted:
            kept.append(line)
    return "\n".join(kept) + "\n"


def write(path, text):
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(text, encoding="utf-8", newline="\n")


def clean_entries():
    """{ruta: bytes} del .inc vacio y de los enganches a mano, a partir de las fuentes de ROOT."""
    hooks = (ROOT / "config" / "overrides.txt").read_text(encoding="utf-8")
    return {"src/overrides/overrides_auto.inc": batch_recomp.render({}).encode("utf-8"),
            "config/overrides.txt": hand_hooks(hooks, ROOT / "src" / "overrides").encode("utf-8")}


def strip_automatic(target):
    for name, data in clean_entries().items():
        write(target / name, data.decode("utf-8"))


def report(target):
    overrides = target / "src" / "overrides"
    funcs, done = progress.functions(ROOT / "config" / "functions.csv"), progress.written(overrides)
    write(target / "docs" / "re" / "PROGRESO.md", progress.report(
        funcs, progress.discovered(ROOT / "config" / "symbols"), done, progress.addresses(target / "config" / "overrides.txt"),
        progress.addresses(ROOT / "config" / "overrides_tested.txt"), set(), progress.triage_counts()))


def figures():
    funcs = progress.functions(ROOT / "config" / "functions.csv")
    done = progress.written(ROOT / "src" / "overrides")
    tested = progress.addresses(ROOT / "config" / "overrides_tested.txt")
    with open(ROOT / "docs" / "re" / "LIBRARIES.csv", newline="", encoding="utf-8") as f:
        rows = list(csv.DictReader(f))
    by_library = collections.Counter(r["biblioteca"] for r in rows)
    screen = progress.summary(funcs, done, 0x353000, 0x357000)
    percent = lambda n: f"{100 * n / len(funcs):.2f}".replace(".", ",")
    return {"TOTAL": str(len(funcs)), "HAND": str(len(done)), "HAND_PCT": percent(len(done)), "TESTED": str(len(tested & done)),
            "LIB": str(len(rows)), "LIB_PCT": percent(len(rows)),
            "LIB_HIGH": str(sum(r["confianza"] == "alta" for r in rows)),
            "LIB_ZONE": str(sum(r["confianza"] != "alta" for r in rows)),
            "SCREEN": f"{screen[0]}/{screen[1]}",
            "LIB_TABLE": "\n".join(f"| {name} | {n} |" for name, n in by_library.most_common())}


def fill(template, values):
    for key, value in values.items():
        template = template.replace("{{" + key + "}}", value)
    left = re.findall(r"\{\{\w+\}\}", template)
    if left:
        raise ValueError("faltan cifras: " + " ".join(left))
    return template


def decomp(target):
    if target.exists() and any(p.name != ".git" for p in target.iterdir()):
        raise SystemExit(f"{target} no esta vacia (no borro nada)")
    for name in DECOMP + [p.relative_to(ROOT).as_posix() for p in sorted((ROOT / "config" / "symbols").glob("*.csv"))]:
        (target / name).parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(ROOT / name, target / name)
    strip_automatic(target)
    report(target)
    template = (ROOT / "tools" / "release" / "README-decomp.md").read_text(encoding="utf-8")
    write(target / "README.md", fill(template, figures()))


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("kind", choices=("recomp", "decomp"))
    parser.add_argument("folder")
    args = parser.parse_args()
    target = Path(args.folder)
    if args.kind == "decomp":
        decomp(target)
    else:
        if target.resolve() == ROOT:
            raise SystemExit("no sobre el repo de trabajo: se perderia el codigo automatico")
        strip_automatic(target)
        report(target)
    print(f"{args.kind}: listo en {target}")


if __name__ == "__main__":
    main()
