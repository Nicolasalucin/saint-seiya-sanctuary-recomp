#!/usr/bin/env python3
"""Arma el paquete publico de Windows (carpeta + .zip) a partir de una lista cerrada de archivos, y verifica el .zip.

Uso:  python tools/release/package.py --out D:/ss-release-v0.6.0 --zip D:/SaintSeiya-TheSanctuary-PC-v0.6.0-win64.zip
          --sdl2 <carpeta de SDL2> --llvm <carpeta de llvm-mingw> [--launcher build/launcher/ss-launcher.exe]
      python tools/release/package.py --check <paquete.zip>
NO incluye ps2run: ese programa lleva el codigo del juego traducido y lo genera cada usuario desde su disco. Incluye el codigo fuente
del launcher (GPL-3.0). La verificacion rechaza todo lo que no este en la lista cerrada, nombres y extensiones del juego, archivos
enteros del disco (sha256 de config/manifest.sha256; no detecta trozos), programas fuera de la lista o demasiado grandes, y la ruta de
usuario o el correo de git de la PC que lo armo (en UTF-8 y UTF-16). Si la carpeta --out ya existe, solo la actualiza cuando no tiene
archivos de mas: nunca borra.
"""
from __future__ import annotations

import argparse
import getpass
import hashlib
import re
import shutil
import subprocess
import sys
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
FILES = [
    "README.md", "LICENSE", "NOTICE",
    "docs/OPCIONES-DE-JUEGO.md", "docs/SETUP-WINDOWS.md", "docs/CONTRIBUTORS.md",
    "config/reference.json", "config/manifest.sha256", "config/probes.txt", "config/explore_presses.txt",
    "tools/iso/extract.py", "tools/iso/iso9660.py", "tools/iso/verify.py", "tools/re/ctor_table.py",
    "tools/run/prepare-game.sh", "tools/run/setup-runtime.sh", "tools/run/ss-port.sh",
    "tools/audio/fetch_stb.py", "tools/re/audio_map.py", "tools/re/inventory.py",
    "tools/setup/doctor.py", "tools/setup/install-deps-windows.ps1",
    "patches/ps2-native-recomp/LICENSE",
    # modo «Latino»: la fila de la pantalla de idiomas sale de las funciones escritas a mano
    "src/overrides/overrides.cpp", "src/overrides/overrides_auto.inc", "config/overrides.txt",
    "tools/latino/build.py", "tools/re/msg_latino.py", "tools/re/msg_text.py", "tools/re/scene_script.py", "docs/formats/latino.md",
]
# codigo fuente del launcher que va en el paquete (GPL-3.0 seccion 6: el binario viaja con su fuente)
SOURCE = [
    "launcher/CMakeLists.txt", "launcher/src/controls.cpp", "launcher/src/controls.h", "launcher/src/core.cpp", "launcher/src/core.h",
    "launcher/src/main.cpp", "launcher/src/process.cpp", "launcher/src/child_process.h", "launcher/tests/core_test.cpp",
    "launcher/tests/process_test.cpp", "launcher/tests/sdl_mapping_test.cpp", "scripts/build-windows.ps1", "tools/launcher/fetch_imgui.py",
]
MAX_PROGRAM = 8 * 1024 * 1024  # ningun programa del paquete llega; ps2run ronda los 50 MB
BINARIES = ["launcher.exe", "SDL2.dll", "libc++.dll", "libunwind.dll"]
THIRD_PARTY = "THIRD-PARTY-LICENSES.txt"
FORBIDDEN_EXT = {".iso", ".img", ".bin", ".cue", ".elf", ".irx", ".afs", ".pss", ".sfd", ".adx", ".vag", ".tm2", ".ps2", ".mcd", ".p2s",
                 ".ppm", ".png", ".bmp", ".jpg", ".wav", ".mp4", ".ram", ".dump", ".obj", ".o", ".a"}
FORBIDDEN_DIRS = {"generated", "extracted", "iso", "games", "saves", "ghidra_project", ".claude"}
FORBIDDEN_NAME = re.compile(r"^(sl[eu]s|slp[sm]|sc[eu]s)_|^system\.cnf$|^ps2run", re.I)


def series_files(root: Path) -> list[str]:
    base = "patches/ps2-native-recomp"
    names = [l.strip() for l in (root / base / "SERIES").read_text(encoding="utf-8").splitlines()]
    return [f"{base}/SERIES"] + [f"{base}/{n}" for n in names if n and not n.startswith("#")]


def expected_names(root: Path) -> set[str]:
    return set(FILES + SOURCE + series_files(root) + BINARIES + [THIRD_PARTY])


def git_email(root: Path) -> str:
    try:
        r = subprocess.run(["git", "config", "user.email"], cwd=root, capture_output=True, text=True)
    except OSError:  # sin git en el PATH (p. ej. la consola MSYS2 del CI): no hay correo que buscar
        return ""
    return r.stdout.strip()


def disc_hashes(root: Path) -> set[str]:
    out = set()
    for line in (root / "config" / "manifest.sha256").read_text(encoding="utf-8").splitlines():
        m = re.match(r"([0-9a-fA-F]{64})\s", line)
        if m:
            out.add(m.group(1).lower())
    ref = (root / "config" / "reference.json").read_text(encoding="utf-8")
    out.update(h.lower() for h in re.findall(r'"value":\s*"([0-9a-fA-F]{64})"', ref))
    if len(out) < 2:
        raise ValueError("config/manifest.sha256 no dio hashes del disco: el control quedaria vacio")
    return out


def check_entries(entries: dict[str, bytes], hashes: set[str], user: str, allowed: set[str] | None = None, email: str = "") -> list[str]:
    """Problemas de un paquete dado como {ruta: contenido}; lista vacia si esta limpio."""
    bad = []
    if not entries:
        return ["el paquete esta vacio"]
    personal = []
    if user:
        for encoding in ("utf-8", "utf-16-le"):
            slash, backslash = "/".encode(encoding), "\\".encode(encoding)
            personal.append(re.compile(b"Users".decode().encode(encoding) + b"(?:" + re.escape(slash) + b"|" + re.escape(backslash) + b")+"
                                       + re.escape(user.encode(encoding)) + b"(?!" + ("[A-Za-z0-9]".encode() if encoding == "utf-8" else b"[A-Za-z0-9]\\x00") + b")", re.I))
    secrets = [e for e in (email.encode("utf-8"), email.encode("utf-16-le")) if email]
    for name, data in sorted(entries.items()):
        parts = name.split("/")
        leaf = parts[-1]
        if allowed is not None and name not in allowed:
            bad.append(f"{name}: no esta en la lista del paquete")
        if leaf == "overrides_auto.inc" and b"//@ " in data:
            bad.append(f"{name}: trae codigo automatico (armar desde el arbol de public_tree.py)")
        if Path(leaf).suffix.lower() in FORBIDDEN_EXT:
            bad.append(f"{name}: extension prohibida")
        if FORBIDDEN_NAME.search(leaf):
            bad.append(f"{name}: nombre prohibido (archivo del juego o ps2run)")
        if FORBIDDEN_DIRS & {p.lower() for p in parts[:-1]} and not name.startswith("tools/iso/"):
            bad.append(f"{name}: carpeta prohibida")
        if hashlib.sha256(data).hexdigest() in hashes:
            bad.append(f"{name}: es un archivo del disco del juego (sha256)")
        is_program = data[:2] == b"MZ" or data[:4] == b"\x7fELF"
        if is_program and name not in BINARIES:
            bad.append(f"{name}: programa fuera de la lista")
        if is_program and len(data) > MAX_PROGRAM:
            bad.append(f"{name}: programa demasiado grande ({len(data)} bytes): no es el esperado")
        if any(p.search(data) for p in personal):
            bad.append(f"{name}: contiene la ruta de usuario de esta PC")
        if any(e in data for e in secrets):
            bad.append(f"{name}: contiene el correo de git de esta PC")
        if not is_program and any(b < 32 and b not in (9, 10, 12, 13) for b in data):
            bad.append(f"{name}: texto con bytes de control (o binario inesperado)")
    return bad


def read_zip(path: Path) -> dict[str, bytes]:
    with zipfile.ZipFile(path) as z:
        infos = [i for i in z.infolist() if not i.is_dir()]
        names = [i.filename for i in infos]
        if len(names) != len(set(names)):
            raise ValueError(f"{path}: tiene nombres repetidos")
        return {i.filename: z.read(i) for i in infos}


def verify(entries: dict[str, bytes]) -> list[str]:
    return check_entries(entries, disc_hashes(ROOT), getpass.getuser(), expected_names(ROOT), git_email(ROOT))


def sdl2_license(sdl2: Path) -> str:
    """La licencia zlib de SDL2 viene en la cabecera de SDL.h (el paquete de desarrollo no trae un LICENSE.txt)."""
    header = sdl2 / "include" / "SDL2" / "SDL.h"
    if not header.is_file():
        raise FileNotFoundError(f"no encuentro {header} (licencia de SDL2)")
    text = header.read_text(encoding="utf-8", errors="replace").replace("\r\n", "\n")
    start = text.find("Simple DirectMedia Layer")
    end = text.find("*/", start)
    if start < 0 or end < 0 or "freely" not in text[start:end]:
        raise ValueError(f"{header}: no tiene el aviso de licencia esperado")
    return text[start:end]


def third_party_text(sdl2: Path, llvm: Path, imgui: Path) -> str:
    def read(path: Path) -> str:
        if not path.is_file():
            raise FileNotFoundError(f"falta la licencia: {path}")
        return path.read_text(encoding="utf-8", errors="replace").replace("\r\n", "\n").replace("\f", "\n")

    runtime = llvm / "x86_64-w64-mingw32" / "share" / "mingw32"
    parts = [("ps2-native-recomp (los parches de patches/ps2-native-recomp contienen partes de su codigo)", read(ROOT / "patches" / "ps2-native-recomp" / "LICENSE")),
             ("Dear ImGui (incluido en launcher.exe)", read(imgui / "LICENSE.txt")),
             ("SDL2 (SDL2.dll)", sdl2_license(sdl2)),
             ("LLVM libc++ y libunwind (libc++.dll, libunwind.dll; distribuidos con llvm-mingw)", read(llvm / "LICENSE.TXT")),
             ("Runtime MinGW-w64 (enlazado en los programas y bibliotecas del paquete)", read(runtime / "COPYING.MinGW-w64-runtime.txt")),
             ("MinGW-w64 winpthreads", read(runtime / "COPYING.winpthreads.txt"))]
    return "\n".join(f"=============================== {title} ===============================\n\n{text}" for title, text in parts)


def build(a: argparse.Namespace) -> int:
    out, archive = Path(a.out), Path(a.zip)
    llvm, sdl2 = Path(a.llvm), Path(a.sdl2)
    copies = {f: ROOT / f for f in FILES + SOURCE + series_files(ROOT)}
    copies["launcher.exe"] = ROOT / a.launcher
    copies["SDL2.dll"] = (ROOT / a.launcher).parent / "SDL2.dll"
    for dll in ("libc++.dll", "libunwind.dll"):
        copies[dll] = llvm / "bin" / dll
    missing = [str(p) for p in copies.values() if not p.is_file()]
    if missing:
        print("faltan:", ", ".join(missing), file=sys.stderr)
        return 2
    entries = {name: src.read_bytes() for name, src in copies.items()}
    import public_tree  # noqa: E402  (nunca el codigo automatico ni sus enganches)
    entries.update(public_tree.clean_entries())
    entries[THIRD_PARTY] = third_party_text(sdl2, llvm, ROOT / "build" / "deps" / "imgui").encode("utf-8")
    extra = [p.relative_to(out).as_posix() for p in out.rglob("*") if p.is_file() and p.relative_to(out).as_posix() not in entries] if out.exists() else []
    if extra:
        print(f"la carpeta {out} tiene archivos que no son del paquete (no borro nada): {', '.join(extra[:8])}", file=sys.stderr)
        return 2
    bad = verify(entries)
    if bad:
        print("\n".join(bad), file=sys.stderr)
        return 1
    temp = archive.with_name(archive.name + ".parcial")
    with zipfile.ZipFile(temp, "w", zipfile.ZIP_DEFLATED) as z:
        for name in sorted(entries):
            z.writestr(name, entries[name])
    bad = verify(read_zip(temp))
    if bad:
        print("\n".join(bad), file=sys.stderr)
        return 1
    shutil.move(temp, archive)  # recien verificado: reemplaza al .zip anterior
    for name, data in entries.items():
        target = out / name
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_bytes(data)
    digest = hashlib.sha256(archive.read_bytes()).hexdigest()
    print(f"{archive}: {len(entries)} archivos, {archive.stat().st_size} bytes, sha256 {digest}")
    print("verificacion: limpio")
    return 0


def main(argv: list[str] | None = None) -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--check", help="solo verificar un .zip")
    ap.add_argument("--out")
    ap.add_argument("--zip")
    ap.add_argument("--sdl2")
    ap.add_argument("--llvm")
    ap.add_argument("--launcher", default="build/launcher/ss-launcher.exe")
    a = ap.parse_args(argv)
    if a.check:
        bad = verify(read_zip(Path(a.check)))
        print("\n".join(bad) if bad else "verificacion: limpio")
        return 1 if bad else 0
    if not all((a.out, a.zip, a.sdl2, a.llvm)):
        ap.error("faltan --out, --zip, --sdl2 o --llvm")
    return build(a)


if __name__ == "__main__":
    sys.exit(main())
