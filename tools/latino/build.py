#!/usr/bin/env python3
"""Arma la carpeta que pide `ps2run --latino <carpeta>`, a partir del disco del usuario. La salida es del juego: fuera del repo.

  siempre/8288.bin  pantalla de idiomas con la bandera «Latino» (imagen 1) y su titulo (imagen 8)
  <id>.bin          textos latinos (tools/re/msg_latino.py), que el runtime solo sirve con «Latino» elegido

Uso: python tools/latino/build.py --iso <iso> --out <carpeta> [--csv <textos.csv>]
     sin --csv usa build/msg_sp.csv si existe; si no, el texto del disco con «Atenea» -> «Athena»
     [--templates <carpeta>]  exporta las dos imagenes como PNG para editarlas
     [--row-png f] [--title-png f]  usa tus PNG (240x56 y 136x48, RGBA de 8 bits). Formato: docs/formats/latino.md
"""
import argparse
import struct
import subprocess
import sys
import tempfile
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
ENTRY, ROW, TITLE, ITALIANO, ELIGE = 8288, 1, 8, 3, 13


class Tim:
    """Una imagen indexada de 8 bits del FJF; los colores son (r, g, b, a) con a de 0 a 128, como los guarda PS2."""

    def __init__(self, data, index):
        header = struct.unpack_from("<I", data, 8 + 4 * index)[0] + 0x10
        _, clut_size, size = struct.unpack_from("<3I", data, header)
        header_size = struct.unpack_from("<H", data, header + 12)[0]
        kind, image = data[header + 18], data[header + 19]
        assert image == 5 and kind & 0x3F == 3 and clut_size == 1024, "no es una imagen de 8 bits con CLUT de 32"
        self.linear = bool(kind & 0x80)
        self.width, self.height = struct.unpack_from("<2H", data, header + 20)
        self.pixels_at = header + header_size
        self.clut_at = self.pixels_at + size
        self.data = data

    def palette(self):
        raw = self.data[self.clut_at:self.clut_at + 1024]
        return swizzle([tuple(raw[i * 4:i * 4 + 4]) for i in range(256)], self.linear)

    def rgba(self):
        palette = self.palette()
        return [[palette[self.data[self.pixels_at + y * self.width + x]] for x in range(self.width)] for y in range(self.height)]

    def store(self, rows):
        """Escribe pixeles y paleta nuevos; el tamano de la imagen no cambia."""
        assert len(rows) == self.height and all(len(r) == self.width for r in rows), "tamano distinto del original"
        palette = reduce_colors(rows)
        self.data[self.clut_at:self.clut_at + 1024] = b"".join(bytes(c) for c in swizzle(palette, self.linear))
        found = {}
        for y, row in enumerate(rows):
            for x, color in enumerate(row):
                if color not in found:
                    found[color] = min(range(256), key=lambda i: distance(palette[i], color))
                self.data[self.pixels_at + y * self.width + x] = found[color]


def swizzle(colors, linear):
    """CSM1: en cada bloque de 32 se intercambian los indices 8-15 con 16-23 (es su propia inversa)."""
    colors = list(colors)
    if not linear:
        for b in range(0, 256, 32):
            colors[b + 8:b + 16], colors[b + 16:b + 24] = colors[b + 16:b + 24], colors[b + 8:b + 16]
    return colors


def distance(a, b):
    """Entre colores multiplicados por su alfa: lo transparente da igual de que color sea."""
    return sum((a[i] * a[3] - b[i] * b[3]) ** 2 for i in range(3)) // 16384 + (a[3] - b[3]) ** 2 * 4


def reduce_colors(rows):
    """Hasta 256 colores: si hay mas, se quitan bits bajos del color hasta que entren."""
    for bits in range(8):
        mask = 0xFF << bits & 0xFF
        colors = sorted({(c[0] & mask, c[1] & mask, c[2] & mask, c[3]) for row in rows for c in row})
        if len(colors) <= 256:
            return colors + [(0, 0, 0, 0)] * (256 - len(colors))
    raise ValueError("demasiados niveles de transparencia para 256 colores")


def blank(width, height):
    return [[(0, 0, 0, 0)] * width for _ in range(height)]


def stronger(a, b):
    """De dos pixeles que se pisan queda el mas opaco y, a igual opacidad, el mas claro."""
    return a if (a[3], sum(a[:3])) >= (b[3], sum(b[:3])) else b


def paste(target, source, x0, x1, at):
    for y, row in enumerate(source):
        for x in range(x0, x1):
            target[y][at + x - x0] = stronger(target[y][at + x - x0], row[x])


def latin_row(italian):
    """Bandera de Mexico y «Latino», con la bandera italiana (mismos colores) y las letras de «Italiano»."""
    height, width = len(italian), len(italian[0])
    out = [row[:80] + [(0, 0, 0, 0)] * (width - 80) for row in italian]
    opaque_x = [x for x in range(64) if italian[height // 2][x][3] > 64]
    opaque_y = [y for y in range(height) if italian[y][32][3] > 64]
    cx, cy = (opaque_x[0] + opaque_x[-1]) // 2, (opaque_y[0] + opaque_y[-1]) // 2
    for y in range(cy - 8, cy + 10):  # escudo simplificado: aguila parda sobre laurel verde
        for x in range(cx - 9, cx + 10):
            d = (x - cx) ** 2 + (y - cy) ** 2
            if d <= 30 and y <= cy + 3:
                out[y][x] = (122, 82, 36, 128)
            elif 42 <= d <= 80 and y > cy:
                out[y][x] = (24, 104, 56, 128)
    # «L»: la barra vertical de la «I» y el mismo trazo acostado
    at = 122
    stem = [y for y in range(height) if sum(italian[y][121][:3]) > 450 and italian[y][121][3] > 64]
    base = stem[-1]
    paste(out, italian, 118, 125, at - 2)
    profile = [c for c in italian[(stem[0] + base) // 2][118:125] if c[3] > 0]
    for x in range(at, at + 10):
        for i, color in enumerate(profile):
            y = base - len(profile) + 3 + i
            out[y][x] = stronger(out[y][x], color)
    pen = at + 11
    for x0, x1 in ((153, 161), (124, 131), (149, 151), (164, 173), (175, 184)):  # a t i n o
        paste(out, italian, x0 - 1, x1 + 1, pen - 1)
        pen += x1 - x0 + 2
    return out


def scaled(rows, width, height):
    """Reduccion por promedio de area, con el color multiplicado por el alfa."""
    source_h, source_w = len(rows), len(rows[0])
    out = blank(width, height)
    for y in range(height):
        top, bottom = y * source_h / height, (y + 1) * source_h / height
        for x in range(width):
            left, right = x * source_w / width, (x + 1) * source_w / width
            total, alpha, area = [0.0] * 3, 0.0, 0.0
            for sy in range(int(top), min(source_h, int(bottom) + 1)):
                for sx in range(int(left), min(source_w, int(right) + 1)):
                    part = max(0.0, min(bottom, sy + 1) - max(top, sy)) * max(0.0, min(right, sx + 1) - max(left, sx))
                    color = rows[sy][sx]
                    area += part
                    alpha += part * color[3]
                    for i in range(3):
                        total[i] += part * color[3] * color[i]
            if alpha:
                out[y][x] = tuple(round(t / alpha) for t in total) + (round(alpha / area),)
    return out


def latin_title(elige, width, height):
    """«Elige tu» / «idioma» en dos lineas, con las letras de «Elige tu idioma» reducidas a tres cuartos."""
    out = blank(width, height)
    for line, (x0, x1) in enumerate(((47, 145), (147, 234))):
        piece = scaled([row[x0:x1] for row in elige[5:37]], (x1 - x0) * 3 // 4, 24)
        left = (width - len(piece[0])) // 2
        for y, row in enumerate(piece):
            target = out[line * 23 + y + (1 - line)]
            target[left:left + len(row)] = [stronger(t, c) for t, c in zip(target[left:left + len(row)], row)]
    return out


def write_png(path, rows):
    raw = b"".join(b"\0" + bytes(v for r, g, b, a in row for v in (r, g, b, min(255, a * 2))) for row in rows)
    chunk = lambda kind, body: struct.pack(">I", len(body)) + kind + body + struct.pack(">I", zlib.crc32(kind + body))
    header = struct.pack(">2I5B", len(rows[0]), len(rows), 8, 6, 0, 0, 0)
    Path(path).write_bytes(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", header) + chunk(b"IDAT", zlib.compress(raw)) + chunk(b"IEND", b""))


def read_png(path):
    data, at, body, header = Path(path).read_bytes(), 8, b"", None
    assert data[:8] == b"\x89PNG\r\n\x1a\n", "no es un PNG"
    while at < len(data):
        size, kind = struct.unpack_from(">I4s", data, at)
        if kind == b"IHDR":
            header = struct.unpack_from(">2I5B", data, at + 8)
        if kind == b"IDAT":
            body += data[at + 8:at + 8 + size]
        at += size + 12
    width, height, depth, color, _, _, interlace = header
    assert depth == 8 and color == 6 and not interlace, "se necesita RGBA de 8 bits, sin entrelazado"
    raw, stride, rows = zlib.decompress(body), width * 4, []
    previous = bytearray(stride)
    for y in range(height):
        mode, line = raw[y * (stride + 1)], bytearray(raw[y * (stride + 1) + 1:(y + 1) * (stride + 1)])
        for i in range(stride):
            a, b, c = line[i - 4] if i >= 4 else 0, previous[i], previous[i - 4] if i >= 4 else 0
            p = a + b - c
            paeth = a if abs(p - a) <= abs(p - b) and abs(p - a) <= abs(p - c) else b if abs(p - b) <= abs(p - c) else c
            line[i] = (line[i] + (0, a, b, (a + b) // 2, paeth)[mode]) & 0xFF
        rows.append([(line[x], line[x + 1], line[x + 2], (line[x + 3] + 1) // 2) for x in range(0, stride, 4)])
        previous = line
    return rows


def safe_folder(folder):
    """Fuera del repo, o dentro de saves/ o build/, que .gitignore excluye (el launcher usa saves/latino)."""
    folder = folder.resolve()
    if ROOT != folder and ROOT not in folder.parents:
        return True
    return folder != ROOT and folder.relative_to(ROOT).parts[0] in ("saves", "build")


def read_entry(iso_path, entry):
    sys.path.insert(0, str(ROOT / "tools" / "iso"))
    from iso9660 import Iso

    iso = Iso(iso_path)
    afs = next(x for x in iso.files() if x.path.upper().endswith("AFSDATA.AFS")).lba * 2048
    start, length = struct.unpack("<2I", iso.read(afs + 8 + 8 * entry, 8))
    return bytearray(iso.read(afs + start, length))


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--iso", required=True)
    parser.add_argument("--out", required=True)
    parser.add_argument("--csv")
    parser.add_argument("--templates")
    parser.add_argument("--row-png")
    parser.add_argument("--title-png")
    args = parser.parse_args()
    for folder in (args.out, args.templates):
        if folder and not safe_folder(Path(folder)):
            parser.error(f"{folder} esta dentro del repo (solo saves/ y build/ sirven): lo que sale de aca es del juego")

    data = read_entry(args.iso, ENTRY)
    assert data[:3] == b"FJF", "la entrada 8288 no es la esperada"
    row, title = Tim(data, ROW), Tim(data, TITLE)
    picture = read_png(args.row_png) if args.row_png else latin_row(Tim(data, ITALIANO).rgba())
    words = read_png(args.title_png) if args.title_png else latin_title(Tim(data, ELIGE).rgba(), title.width, title.height)
    row.store(picture)
    title.store(words)

    out = Path(args.out)
    (out / "siempre").mkdir(parents=True, exist_ok=True)
    ready = out / "siempre" / f"{ENTRY}.bin"  # el launcher lo toma como «listo»: se escribe al final
    ready.unlink(missing_ok=True)
    index = out / "indice.csv"  # textos de una corrida anterior: se quitan para que no queden sirviendose
    if index.is_file():
        for line in index.read_text(encoding="utf-8-sig").splitlines()[1:]:
            number = line.split(";")[0]
            if number.isdigit():
                (out / f"{number}.bin").unlink(missing_ok=True)
    if args.templates:
        Path(args.templates).mkdir(parents=True, exist_ok=True)
        write_png(Path(args.templates) / "latino_fila.png", row.rgba())
        write_png(Path(args.templates) / "latino_titulo.png", title.rgba())

    tool = [sys.executable, "-I", str(ROOT / "tools" / "re" / "msg_latino.py")]
    with tempfile.TemporaryDirectory() as scratch:
        own = ROOT / "build" / "msg_sp.csv"  # el CSV revisado a mano, si existe (tools/re/msg_latino.py export)
        csv = args.csv or (str(own) if own.is_file() else None)
        if csv:
            print(f"textos de {csv}")
        if not csv:
            csv = str(Path(scratch) / "textos.csv")
            subprocess.run(tool + ["export", "--iso", args.iso, "--out", csv], check=True)
        subprocess.run(tool + ["apply", "--iso", args.iso, "--csv", csv, "--out", str(out)], check=True)
    ready.write_bytes(data)
    print(f"listo: ps2run ... --latino {out}")


if __name__ == "__main__":
    main()
