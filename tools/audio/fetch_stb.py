#!/usr/bin/env python3
"""Baja stb_vorbis.c (decodificador Ogg Vorbis, dominio publico / MIT, Sean Barrett) en una version FIJA y comprueba su SHA-256.

Lo usa --custom-audio para leer archivos .ogg. No se versiona: va a <runtime>/third_party/stb/. Si el hash no coincide, falla y no
deja nada a medias.

Uso:  python tools/audio/fetch_stb.py --root <carpeta del runtime>
"""
from __future__ import annotations

import argparse
import hashlib
import sys
import urllib.request
from pathlib import Path

COMMIT = "033efa1bcb750136ac98e997d53833b758e0089b"
URL = f"https://raw.githubusercontent.com/nothings/stb/{COMMIT}/stb_vorbis.c"
SHA256 = "97a8febc738e6a29fafc8d8bc557c7f17ad3db7ba6544485f59395cc6008b764"


def install(root: Path, download) -> str:
    """Deja el archivo en root/third_party/stb; `download(url) -> bytes`. Devuelve un mensaje; ValueError si el hash no es."""
    target = root / "third_party" / "stb" / "stb_vorbis.c"
    if target.is_file() and hashlib.sha256(target.read_bytes()).hexdigest() == SHA256:
        return f"ya esta: {target}"
    data = download(URL)
    got = hashlib.sha256(data).hexdigest()
    if got != SHA256:
        raise ValueError(f"SHA-256 distinto: esperado {SHA256}, recibido {got}")
    target.parent.mkdir(parents=True, exist_ok=True)
    temp = target.with_name(target.name + ".parcial")
    temp.write_bytes(data)
    temp.replace(target)
    return f"stb_vorbis.c en {target}"


def _fetch(url: str) -> bytes:
    with urllib.request.urlopen(url, timeout=60) as r:
        return r.read()


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--root", required=True)
    a = ap.parse_args(argv)
    try:
        print(install(Path(a.root), _fetch))
    except (ValueError, OSError) as e:
        print(f"error: {e}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
