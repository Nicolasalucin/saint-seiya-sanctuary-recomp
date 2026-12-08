#!/usr/bin/env python3
"""Lista las funciones del juego que corren durante la pelea, a partir de dos corridas con PS2_CALL_TRACE.

Las dos corridas usan la misma entrada: una se corta antes de la pelea y la otra la incluye. Como el runtime es
determinista sin ventana, "en la pelea" = llamadas de la larga menos llamadas de la corta (cada corrida pierde las
ultimas entradas, menos de 2^20: la traza se vuelca cada tantas). Necesita un ps2run traducido
con todas las funciones enganchadas (eerecomp --overrides con todas las entradas de config/functions.csv).
Uso: python tools/re/call_trace.py --menu corta.txt --full larga.txt --write docs/re/TRAZA_COMBATE.csv
"""
import argparse
from pathlib import Path

import progress

ROOT = Path(__file__).resolve().parents[2]


def read(path):
    """{direccion: llamadas} en el orden del archivo (orden de la primera entrada)."""
    rows = (line.split() for line in Path(path).read_text(encoding="utf-8").splitlines() if line.strip())
    return {int(a, 16): int(n) for a, n in rows}


def difference(menu, full, funcs):
    """[(direccion, orden, llamadas totales, llamadas en la pelea)] de las funciones del mapa."""
    inside = [a for a in full if a in funcs]
    return [(a, i + 1, full[a], full[a] - menu.get(a, 0)) for i, a in enumerate(inside)]


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--menu", required=True)
    parser.add_argument("--full", required=True)
    parser.add_argument("--write")
    args = parser.parse_args()
    rows = difference(read(args.menu), read(args.full), progress.functions(ROOT / "config" / "functions.csv"))
    print(f"funciones ejecutadas: {len(rows)}; durante la pelea: {sum(1 for r in rows if r[3] > 0)}")
    if args.write:
        lines = ["direccion,orden,llamadas,en_pelea"] + [f"{a:08X},{i},{n},{d}" for a, i, n, d in rows]
        Path(args.write).write_text("\n".join(lines) + "\n", encoding="utf-8", newline="\n")


if __name__ == "__main__":
    main()
