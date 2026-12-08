#!/usr/bin/env python3
"""Reemplazos automaticos por lotes: borrador de skeleton.py -> comparador -> src/overrides/overrides_auto.inc.

Cada funcion se intenta primero como C++20 con variables locales y corrutina (emit_clean.py); si no entra en sus reglas
o el comparador la rechaza, queda el pasaje mecanico (CALL, lw, li, move y nombres de registro). En ningun caso es codigo
entendido: que pase el comparador dice que no cambio lo observable. Por eso se cuentan aparte de las escritas a mano.

Candidatas: clase trivial o estandar de docs/re/TRIAGE.csv, ejecutadas durante la pelea segun la traza
(tools/re/call_trace.py), sin reemplazo todavia, de mas a menos llamadas. Las que no compilan o difieren van a
docs/re/COLA_MANUAL.md con el motivo.
--redo rehace las que ya estan (aprobadas y en cola) en vez de buscar nuevas.
Uso: python tools/re/batch_recomp.py --count 150 [--generated DIR] [--include DIR] [--out DIR] [--rounds N]
"""
import argparse
import collections
import csv
import json
import os
import re
import subprocess
import sys
import time
from pathlib import Path

import emit_clean
import override_check
import progress
import skeleton

ROOT = Path(__file__).resolve().parents[2]
AUTO = ROOT / "src" / "overrides" / "overrides_auto.inc"
QUEUE = ROOT / "docs" / "re" / "COLA_MANUAL.md"
STRUCTS = ROOT / "docs" / "re" / "STRUCTS.json"
# cada bloque: //@ direccion tipo(mec|hoja|coro) marco retornos
BLOCK = re.compile(r"^//@ ([0-9A-F]{8}) (mec|hoja|coro) (\d+) ([0-9A-F,-]+)\n.*?^\}\n", re.M | re.S)
HEADER = """// Reemplazos automaticos (tools/re/batch_recomp.py; no editar a mano). Pasaje mecanico de la traduccion al estilo de
// overrides.cpp: NO es codigo entendido. Las marcadas hoja/coro usan variables locales (emit_clean.py); las mec, no.
// Cada uno dio 0 diferencias en el comparador (override_check.py).
"""
# pasan el comparador y fallan en el juego con PS2_FORCE_YIELD (F-0133): ni --redo las vuelve a aprobar
EXCLUDED = {
    0x00100590: "corte forzado (PS2_FORCE_YIELD): cambia capturas de la pelea de Shun (260 de 450); causa sin explicar",
    0x001542B0: "corte forzado (PS2_FORCE_YIELD): cambia el total de ciclos; causa sin explicar",
}


def drop_excluded(chosen):
    """(las que se intentan, {excluida: motivo})."""
    return [a for a in chosen if a not in EXCLUDED], {a: EXCLUDED[a] for a in chosen if a in EXCLUDED}


def blocks(text):
    return {int(m.group(1), 16): m.group(0) for m in BLOCK.finditer(text)}


def header(block):
    """(direccion, tipo, marco, [retornos]) de un bloque."""
    address, kind, frame, returns = BLOCK.match(block).groups()
    return int(address, 16), kind, int(frame), [] if returns == "-" else [int(r, 16) for r in returns.split(",")]


def marked(text, address, kind, frame=0, returns=()):
    listed = ",".join(f"{r:08X}" for r in returns) or "-"
    return f"//@ {address:08X} {kind} {frame} {listed}\n{text}"


def load_structs():
    if not STRUCTS.exists():
        return {}
    return {int(a, 16): s for s in json.loads(STRUCTS.read_text(encoding="utf-8")) for a in s["funciones"]}


def predicate(name, addresses):
    cases = "".join(f"    case 0x{a:08X}u:\n" for a in addresses)
    body = f"    switch (pc) {{\n{cases}        return true;\n    default: return false;\n    }}\n" if cases else \
        "    (void)pc;\n    return false;\n"
    return f"static bool {name}(std::uint32_t pc) {{\n{body}}}\n"


def render(functions):
    """Contenido de overrides_auto.inc para {direccion: bloque}."""
    heads = {a: header(b) for a, b in functions.items()}
    returns = sorted({r for h in heads.values() for r in h[3]}) + [0xFFFFFFFF]
    used = "".join(functions.values())
    names = "".join(
        f"namespace {s['nombre']} {{\n"
        + "".join(f"constexpr std::uint32_t {n} = {o};\n" for o, n in s["campos"].items()) + "}\n"
        for s in {s["nombre"]: s for s in load_structs().values()}.values() if s["nombre"] + "::" in used)
    cases = "".join(
        f"    case 0x{a:08X}u: return start(c, depth, {heads[a][2]}, a_{a:08X});\n" if heads[a][1] == "coro"
        else f"    case 0x{a:08X}u: return a_{a:08X}(c, depth);\n" for a in sorted(functions))
    return (HEADER + names + "".join("\n" + functions[a] for a in sorted(functions))
            + "\n// Retornos de llamada y destinos de corte de las corrutinas, ordenados (terminan en un centinela).\n"
            + "constexpr std::uint32_t kAutoReturns[] = {" + ", ".join(f"0x{r:08X}u" for r in returns) + "};\n"
            + "static bool auto_return(std::uint32_t pc) {\n"
            + "    return std::binary_search(std::begin(kAutoReturns), std::end(kAutoReturns), pc);\n}\n"
            + predicate("auto_clean", sorted(a for a in functions if heads[a][1] == "coro"))
            + predicate("auto_relaxed", sorted(a for a in functions if heads[a][1] == "hoja"))
            + "\nstatic bool run_auto(Cpu &c, std::uint32_t pc, std::uint32_t depth) {\n    switch (pc) {\n"
            + cases + "    default: return false;\n    }\n}\n")


def draft(units, address, size):
    """Bloque de la funcion. ValueError con el motivo si no se puede."""
    body = override_check.whole(units, address, size)
    if body is None:
        raise ValueError("sin traduccion")
    # lwl, ldr, swl... leen memoria real: el comparador no los puede simular (no enlaza)
    if re.search(r"(?<![\w.])(?:lwl|lwr|ldl|ldr|swl|swr|sdl|sdr)\(", body):
        raise ValueError("acceso a memoria no alineado")
    body = override_check.external(body, units, override_check.following(units, address, size))
    return f"static bool a_{address:08X}(Cpu &c, std::uint32_t depth) {{\n    (void)depth;\n{skeleton.tidy(body)}\n}}\n"


def candidates(triage_path, fight, taken):
    """Direcciones elegibles, de mas a menos llamadas en la pelea."""
    with open(triage_path, newline="", encoding="utf-8") as f:
        kind = {int(r["direccion"], 16): r["clase"] for r in csv.DictReader(f)}
    chosen = [a for a, n in fight.items() if n > 0 and kind.get(a) in ("trivial", "estandar") and a not in taken]
    return sorted(chosen, key=lambda a: (-fight[a], a))


def fight_counts(path):
    with open(path, newline="", encoding="utf-8") as f:
        return {int(r["direccion"], 16): int(r["en_pelea"]) for r in csv.DictReader(f)}


def harness(source, functions):
    """Archivo de reemplazos minimo (cabecera de overrides.cpp + borradores) para el comparador."""
    head = source[:source.index("// ------")]
    return (head + render(functions)
            + "bool run(Cpu &c, std::uint32_t pc, std::uint32_t depth) { return run_auto(c, pc, depth); }\n"
            + "bool is_clean(std::uint32_t pc) { return auto_clean(pc); }\n"
            + "bool is_relaxed(std::uint32_t pc) { return auto_relaxed(pc); }\n"
            + "bool is_clean_return(std::uint32_t pc) { return auto_return(pc); }\n"
            + "}  // namespace\n}  // namespace ps2\n#define OVERRIDES_HAS_CLEAN 1\n#define OVERRIDES_HARNESS 1\n")


def run_check(functions, args):
    """(termino, {direccion: motivo}, salida). Si no termino (no compila, se cae o se cuelga) no dice cual fue."""
    folder = Path(args.out) / "batch"
    folder.mkdir(parents=True, exist_ok=True)
    source = (ROOT / "src" / "overrides" / "overrides.cpp").read_text(encoding="utf-8")
    (folder / "draft.cpp").write_text(harness(source, functions), encoding="utf-8", newline="\n")
    command = [sys.executable, override_check.__file__, "--generated", args.generated, "--include", args.include,
               "--overrides", str(folder / "draft.cpp"), "--out", str(folder / "check"), "--rounds", str(args.rounds)]
    try:
        done = subprocess.run(command, capture_output=True, text=True, errors="replace", timeout=args.timeout)
        output = done.stdout + done.stderr
    except subprocess.TimeoutExpired:
        return False, {}, "no termino a tiempo"
    if not re.search(r"^\d+ funciones, \d+ distintas", output, re.M):
        error = next((line for line in output.splitlines() if "error" in line.lower()), "el comparador se cayo")
        return False, {}, "no compila o se cae: " + re.sub(r"^.*?error:?", "error:", error).strip()[:150]
    bad = {int(a, 16): f"difiere (semilla {s})" for a, s in re.findall(r"^([0-9A-F]{8}) DISTINTO \(semilla (\d+)\)", output, re.M)}
    bad.update({int(a, 16): "reanuda una corrutina vieja" for a in re.findall(r"^([0-9A-F]{8}) reanuda", output, re.M)})
    total = int(re.search(r"^\d+ funciones, (\d+) distintas", output, re.M).group(1))
    if total > len(bad):  # un fallo que no dice de que funcion es: partir el lote
        return False, {}, "fallo sin funcion: " + " / ".join(output.strip().splitlines()[-4:])[:150]
    return True, bad, output


def sift(functions, check):
    """{direccion: motivo} de las rechazadas, partiendo el lote en dos cuando no se puede terminar de comparar."""
    if not functions:
        return {}
    finished, bad, output = check(functions)
    if finished:
        return bad
    if len(functions) == 1:
        return {next(iter(functions)): output}
    print(f"  se parte un lote de {len(functions)}: {output}", flush=True)
    keys = sorted(functions)
    half = len(keys) // 2
    return {**sift({a: functions[a] for a in keys[:half]}, check), **sift({a: functions[a] for a in keys[half:]}, check)}


def queued(text):
    """Direcciones que ya estan en la cola manual: no se reintentan."""
    return {int(a, 16) for a in re.findall(r"^[|] 0x([0-9A-F]{8}) [|]", text, re.M)}


def queue_text(old, rejected, fight):
    """COLA_MANUAL.md: conserva las filas anteriores y agrega o actualiza las nuevas."""
    rows = {int(a, 16): (n, why) for a, n, why in re.findall(r"^\| 0x([0-9A-F]{8}) \| (\d+) \| (.*) \|$", old, re.M)}
    rows.update({a: (fight.get(a, 0), why.replace("|", "/")) for a, why in rejected.items()})
    head = ["# Cola de revision manual", "",
            "La escribe `tools/re/batch_recomp.py`: funciones que el pipeline automatico descarto, con el motivo.", "",
            "| Direccion | Llamadas en la pelea | Motivo |", "|---|---|---|"]
    return "\n".join(head + [f"| 0x{a:08X} | {n} | {why} |" for a, (n, why) in sorted(rows.items())]) + "\n"


def replace_file(path, text):
    temporary = path.with_suffix(path.suffix + ".tmp")
    temporary.write_text(text, encoding="utf-8", newline="\n")
    os.replace(temporary, path)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--count", type=int, default=150, help="funciones a intentar")
    parser.add_argument("--trace", default=str(ROOT / "docs" / "re" / "TRAZA_COMBATE.csv"))
    parser.add_argument("--generated", default=override_check.SS_ROOT + "/generated/saintseiya")
    parser.add_argument("--include", default=override_check.SS_ROOT + "/runtime/include")
    parser.add_argument("--out", default="D:/ss-tmp")
    parser.add_argument("--rounds", type=int, default=2000)
    parser.add_argument("--timeout", type=int, default=900)
    parser.add_argument("--redo", action="store_true", help="rehacer las aprobadas y las de la cola")
    args = parser.parse_args()
    started = time.time()
    old = blocks(AUTO.read_text(encoding="utf-8")) if AUTO.exists() else {}
    fight = fight_counts(args.trace)
    previous = QUEUE.read_text(encoding="utf-8") if QUEUE.exists() else ""
    if args.redo:
        chosen = sorted(set(old) | queued(previous), key=lambda a: (-fight.get(a, 0), a))
        old, previous, args.count = {}, "", len(chosen)
    else:
        taken = progress.written(ROOT / "src" / "overrides") | set(old) | queued(previous)
        chosen = candidates(ROOT / "docs" / "re" / "TRIAGE.csv", fight, taken)
    chosen, excluded = drop_excluded(chosen)
    print(f"candidatas: {len(chosen)}; se intentan {min(args.count, len(chosen))}", flush=True)
    sizes = override_check.extents(ROOT / "config" / "functions.csv")
    units = [p.read_text(encoding="utf-8") for p in sorted(Path(args.generated).glob("unit_*.cpp"))]
    drafts, plain, rejected, why_mechanical = {}, {}, excluded, collections.Counter()
    structs = load_structs()
    for address in chosen[: args.count]:
        try:
            block = draft(units, address, sizes[address])
        except ValueError as why:
            rejected[address] = str(why)
            continue
        plain[address] = marked(block, address, "mec")
        try:
            text, info = emit_clean.rewrite(block, address, structs.get(address))
            drafts[address] = marked(text, address, info["tipo"], info["marco"], info["retornos"])
        except emit_clean.Skip as why:
            drafts[address] = plain[address]
            why_mechanical[str(why)] += 1
    print(f"borradores: {len(drafts)}; sin borrador: {len(rejected)}; mecanicos por regla: {dict(why_mechanical)}", flush=True)
    failed = sift(drafts, lambda f: run_check(f, args))
    retry = {a: plain[a] for a in failed if drafts[a] != plain[a]}
    print(f"rechazadas en la primera pasada: {len(failed)}; se reintentan en mecanico: {len(retry)}", flush=True)
    for a in sorted(retry):
        print(f"  {a:08X} limpio: {failed[a]}")
    still = sift(retry, lambda f: run_check(f, args))
    rejected.update({a: w for a, w in failed.items() if a not in retry})
    rejected.update(still)
    drafts.update(retry)
    approved = {a: b for a, b in drafts.items() if a not in rejected}
    replace_file(AUTO, render({**old, **approved}))
    replace_file(QUEUE, queue_text(previous, rejected, fight))
    hooks = ROOT / "config" / "overrides.txt"
    wanted = set(approved) | {r for b in approved.values() for r in header(b)[3]}
    missing = sorted(wanted - progress.addresses(hooks))
    if missing:
        text = hooks.read_text(encoding="utf-8").rstrip("\n")
        replace_file(hooks, text + "\n" + "".join(f"{a:x}\n" for a in missing))
    kinds = collections.Counter(header(b)[1] for b in {**old, **approved}.values())
    print(f"en el .inc por tipo: {dict(kinds)}")
    print(f"aprobadas: {len(approved)}; rechazadas: {len(rejected)}; total en overrides_auto.inc: {len(old) + len(approved)}; "
          f"{time.time() - started:.0f} s")


if __name__ == "__main__":
    main()
