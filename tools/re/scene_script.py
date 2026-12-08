#!/usr/bin/env python3
"""Escenas del modo historia (F-0107): guiones comic/scn/*.bin, textos msg*.bin y vinetas CMPS.

Solo lectura sobre la ISO del usuario. Imprime cantidades e identificadores, nunca el texto del juego.
Uso: python tools/re/scene_script.py --iso <ruta.iso> [--lang sp]
"""
import argparse
import collections
import os
import struct
import sys

sys.path[:0] = [os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "iso"), os.path.dirname(os.path.abspath(__file__))]
from iso9660 import Iso, SECTOR  # noqa: E402
import audio_map as am  # noqa: E402
from inventory import ordered_paths  # noqa: E402

OP_PAGE, OP_MSG, OP_TEXT, OP_VOICE, OP_WAIT = 0x00, 0x0F, 0x11, 0x15, 0x25
VOICE_CATEGORY = 16
BEFORE, AFTER = 0.05, 0.3  # tolerancia en segundos de "el subtitulo cae dentro de la voz"
LANG_SUFFIXES = ("_sp", "_fr", "_uk", "_it", "_du")


def parse(d):
    """'SC', cabecera (no se interpreta), instrucciones e1 <u16 op> <u16 categoria> <args> separadas por ef y un ff final.

    Argumentos: c1/c4/c5 entero de 32 bits; c2 fraccion (dos enteros); c3 cadena terminada en 0. Todo big endian.
    Desde el primer e1, cualquier byte inesperado es un error.
    """
    if d[:2] != b"SC" or d[-1:] != b"\xff":
        raise ValueError("guion sin firma o sin final")
    i = d.index(b"\xe1")
    end = len(d) - 1
    out = []
    while i < end:
        if d[i] != 0xE1:
            raise ValueError("instruccion inesperada en %#x" % i)
        op, cat = struct.unpack_from(">HH", d, i + 1)
        i += 5
        args = []
        while d[i] in (0xC1, 0xC2, 0xC3, 0xC4, 0xC5):
            t = d[i]
            i += 1
            if t == 0xC2:
                args.append(struct.unpack_from(">ii", d, i))
                i += 8
            elif t == 0xC3:
                z = d.index(b"\0", i)
                args.append(d[i:z].decode("latin1"))
                i = z + 1
            else:
                args.append(struct.unpack_from(">i", d, i)[0])
                i += 4
        out.append((op, cat, args))
        if d[i] == 0xEF:
            i += 1
        elif i != end:
            raise ValueError("separador inesperado en %#x" % i)
    return out


def voices(instructions):
    """Lista de (ruta de la voz, comienzo en s, archivo de textos, [(indice de linea, segundo)]).

    Cada subtitulo pertenece a la ultima voz anterior del mismo bloque; el bloque termina en una espera, en otra pagina
    o al cargar otro archivo de textos.
    """
    out, msg, cur = [], None, None
    for op, cat, args in instructions:
        if op == OP_MSG:
            msg, cur = args[0], None
        elif op == OP_VOICE and cat == VOICE_CATEGORY:
            cur = (args[1], args[0][0] / args[0][1], msg, [])
            out.append(cur)
        elif op == OP_TEXT and cur is not None:
            cur[3].append((args[1], args[0][0] / args[0][1]))
        elif op in (OP_WAIT, OP_PAGE):
            cur = None
    return out


def msg_units(d):
    """Textos msg*.bin: u16 N, N u16 con el comienzo de cada linea (en unidades de 2 bytes, la primera N+1). Devuelve las
    unidades UTF-16LE de cada linea, con su terminador."""
    u = struct.unpack("<%dH" % (len(d) // 2), d[: len(d) // 2 * 2])
    off = list(u[1 : u[0] + 1]) if u else []
    if not off or len(off) != u[0] or off[0] != u[0] + 1 or off != sorted(off) or off[-1] > len(u):
        raise ValueError("tabla de textos inesperada")
    return [u[a:b] for a, b in zip(off, off[1:] + [len(u)])]


def msg_lines(d):
    """Las lineas de msg_units como texto, sin los 0x0000 y 0x00FF finales."""
    out = []
    for units in msg_units(d):
        e = list(units)
        while e and e[-1] in (0, 0xFF):
            e.pop()
        out.append("".join(map(chr, e)))
    return out


def japanese(text):
    return any(0x3000 <= ord(c) < 0xA000 for c in text)


def cmps(d):
    """'CMPS', u32 1, u32 tamano descomprimido, u32, y LZSS desde +16: ventana de 4096 en cero, posicion inicial 0xFEE,
    banderas LSB primero (1 = literal), copia = posicion de 12 bits y largo de 4 bits + 3. Exige el tamano declarado y
    que no sobre entrada."""
    if d[:4] != b"CMPS" or len(d) < 16:
        raise ValueError("sin firma CMPS")
    size = struct.unpack_from("<I", d, 8)[0]
    ring = bytearray(4096)
    r, i, out = 0xFEE, 16, bytearray()
    while len(out) < size and i < len(d):
        flags = d[i]
        i += 1
        for bit in range(8):
            if len(out) >= size or i >= len(d):
                break
            if flags >> bit & 1:
                out.append(d[i])
                ring[r] = d[i]
                r = (r + 1) & 4095
                i += 1
            else:
                if i + 2 > len(d):
                    raise ValueError("copia cortada")
                p = d[i] | (d[i + 1] & 0xF0) << 4
                n = (d[i + 1] & 15) + 3
                i += 2
                for k in range(n):
                    c = ring[(p + k) & 4095]
                    out.append(c)
                    ring[r] = c
                    r = (r + 1) & 4095
    if len(out) != size or i != len(d):
        raise ValueError("salida %d de %d, entrada usada %d de %d" % (len(out), size, i, len(d)))
    return bytes(out)


def first_uses(scripts):
    """scripts = [(nombre, instrucciones)] -> {ruta de voz: (archivo de textos, [indices], nombre)}: el primer uso, o el
    primero con subtitulos si el primero no tenia."""
    out = {}
    for name, ins in scripts:
        for path, _start, msg, texts in voices(ins):
            key = path.lower().replace("\\", "/")
            idx = [n for n, _ in texts]
            if key not in out or (not out[key][1] and idx):
                out[key] = (msg.lower().replace("\\", "/") + ".bin" if msg else None, idx, name)
    return out


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--iso", required=True)
    ap.add_argument("--lang", default="sp")
    a = ap.parse_args(argv)
    suffix = "_" + a.lang
    with Iso(a.iso) as iso:
        files = {e.path: e for e in iso.files()}
        base = files["DATA/AFSDATA.AFS"].lba * SECTOR
        items, names = am.afs_table(iso.read, base)
        e = files["SLES_532.01"]
        elf = iso.read(e.lba * SECTOR, e.size)
        paths = [p.replace("\\", "/") for p in am.match_paths(names, [p for _, p in ordered_paths(elf, am.PATH_RX)])]
        ids = {p: i for i, p in enumerate(paths)}
        get = lambda p: iso.read(base + items[ids[p]][0], items[ids[p]][1])

        def seconds(p):
            rate, samples = struct.unpack_from(">II", iso.read(base + items[ids[p]][0], 16), 8)
            return samples / rate

        scn = [p for p in paths if p.startswith("comic/scn/") and p.endswith(".bin")]
        mine = [(p[len("comic/scn/") : -len(suffix) - 4], parse(get(p))) for p in scn if p.endswith(suffix + ".bin")]
        if not mine:
            print("no hay guiones con el sufijo", suffix, file=sys.stderr)
            return 1
        plain, unreadable = [], 0
        for p in scn:
            if not p[:-4].endswith(LANG_SUFFIXES):
                try:
                    plain.append((p[len("comic/scn/") : -4], parse(get(p))))
                except (ValueError, IndexError, struct.error):
                    unreadable += 1

        events = []
        for name, ins in mine:
            for path, start, _msg, texts in voices(ins):
                events.append((name, path.lower().replace("\\", "/"), start, texts))
        timed = [(n, v, s, t) for n, v, s, t in events if t]
        durations = [seconds(v) for _, v, _, _ in timed]
        fits = lambda t, s, dur: all(-BEFORE <= x - s <= dur + AFTER for _, x in t)
        outside = [(n, ids[v], round(min(x - s for _, x in t), 2)) for (n, v, s, t), d in zip(timed, durations) if not fits(t, s, d)]
        control = sum(fits(t, s, d) for (_, _, s, t), d in zip(timed, durations[1:] + durations[:1]))
        print("guiones %s: %d | sin sufijo leidos: %d, ilegibles: %d" % (suffix, len(mine), len(plain), unreadable))
        print("apariciones de voz: %d | con subtitulos: %d | todos dentro de la voz (-%s s, +%s s): %d" %
              (len(events), len(timed), BEFORE, AFTER, len(timed) - len(outside)))
        print("  control con la duracion de la aparicion siguiente: %d" % control)
        print("  fuera (guion, id, segundos desde la voz):", outside)

        es, ja = first_uses(mine), first_uses(plain)
        jp = [p for p in paths if p.startswith("comic/main/") and p.endswith(".adx") and "/fr/" not in p]
        fr_missing = sum(p.rsplit("/", 1)[0] + "/fr/" + p.rsplit("/", 1)[1] not in ids for p in jp)
        print("audios japoneses en comic/main: %d en %d carpetas | sin homonimo frances: %d | en algun guion: %d | con subtitulo: %d" %
              (len(jp), len({p.rsplit("/", 1)[0] for p in jp}), fr_missing, sum(p in es for p in jp),
               sum(bool(es.get(p, (0, []))[1]) for p in jp)))

        msgs = {p: msg_units(get(p)) for p in paths
                if p.startswith("comic/main/") and p.rsplit("/", 1)[1].startswith("msg") and p.endswith(suffix + ".bin")}
        texts = {p: msg_lines(get(p)) for p in msgs}
        print("textos %s: %d archivos en %d carpetas | lineas: %d | terminadas en 0000 00FF: %d | con japones: %d" %
              (suffix, len(msgs), len({p.rsplit("/", 1)[0] for p in msgs}), sum(map(len, msgs.values())),
               sum(u[-2:] == (0, 0xFF) for m in msgs.values() for u in m), sum(japanese(t) for m in texts.values() for t in m)))

        kinds = collections.Counter()
        used = set()
        narrator = collections.defaultdict(set)
        for p in jp:
            msg, idx, _ = es.get(p, (None, [], ""))
            fallback = False
            if not idx and ja.get(p, (None, []))[1]:
                msg, idx, fallback = ja[p][0], ja[p][1], True
                if not msg.endswith(suffix + ".bin"):
                    msg = msg[:-4] + suffix + ".bin"
            lines = [texts[msg][n] for n in idx] if idx else []
            used.update((msg, n) for n in idx)
            if any(t.strip() and not japanese(t) for t in lines):
                kinds["con texto"] += 1
                kinds["con texto tomado del guion sin sufijo"] += fallback
            elif idx:
                kinds["sin texto: solo japones"] += 1
            elif p not in es:
                kinds["sin texto: en ningun guion"] += 1
            else:
                kinds["sin texto: suena sin subtitulo"] += 1
            if idx and "/story_e06_" in p:
                own = msg.rsplit("/", 1)[0] == p.rsplit("/", 1)[0]
                narrator["de su carpeta" if own else msg.rsplit("/", 1)[1]].add(p.split("/")[2])
        print("por audio:", dict(kinds))
        for k, folders in sorted(narrator.items()):
            n = sum("/story_e06_" in p and p.split("/")[2] in folders for p in jp)
            print("voces story_e06 con textos %s: carpetas %s (%d audios story_e06 en ellas)" % (k, sorted(folders), n))
        spanish = [(p, n) for p, m in texts.items() for n, t in enumerate(m) if t.strip() and not japanese(t)]
        free = collections.Counter(p.rsplit("/", 1)[1] for p, n in spanish if (p, n) not in used)
        print("lineas sin japones: %d | en ningun audio: %d %s" % (len(spanish), sum(free.values()), free.most_common(3)))

        pages = [p for p in paths if p.startswith("comic/main/00/") and p.endswith(".bin") and get(p)[:4] == b"CMPS"]
        print("vinetas CMPS de comic/main/00: %d | descomprimidas al tamano declarado y con firma FJF: %d" %
              (len(pages), sum(cmps(get(p))[:4] == b"FJF\0" for p in pages)))
    return 0


if __name__ == "__main__":
    sys.exit(main())
