#!/usr/bin/env bash
# Prepara el runtime (ps2-native-recomp en el commit base + patches/ps2-native-recomp/SERIES) en $SS_ROOT. Idempotente.
# Uso (Git Bash):  SS_ROOT=/c/ruta/ps2-native-recomp bash tools/run/setup-runtime.sh
#   SS_ROOT      carpeta destino; por defecto /c/ss-exp/ps2-native-recomp.
#   SS_UPSTREAM  origen del clon; por defecto https://github.com/exoteric33/ps2-native-recomp (MIT).
# Reglas: si $SS_ROOT ya tiene el runtime (scripts/port.sh) NO se toca (puede ser un arbol de trabajo con cambios), pero si es de otra
# serie de parches se rechaza (compilaria sin las opciones nuevas); si existe y no esta vacio sin ser el runtime, se rechaza; si no
# existe, se clona, se pasa al commit base y se aplican los parches en el orden de SERIES. La serie aplicada queda en .ss-series.
set -euo pipefail
here="$(cd "$(dirname "$0")/../.." && pwd)"
SS_ROOT="${SS_ROOT:-/c/ss-exp/ps2-native-recomp}"
UPSTREAM="${SS_UPSTREAM:-https://github.com/exoteric33/ps2-native-recomp}"
BASE=998cbc1
SERIES="$here/patches/ps2-native-recomp/SERIES"
[ -f "$SERIES" ] || { echo "falta $SERIES" >&2; exit 1; }
patches() { while IFS= read -r line || [ -n "$line" ]; do line="${line%$'\r'}"; case "$line" in ''|'#'*) ;; *) printf '%s\n' "$line" ;; esac; done < "$SERIES"; }
# huella de la serie: nombres y contenido de los parches, sin depender de los fines de linea
series_id() { patches | while IFS= read -r name; do printf '%s\n' "$name"; tr -d '\r' < "$here/patches/ps2-native-recomp/$name"; done | sha256sum | cut -d' ' -f1; }
if [ -f "$SS_ROOT/scripts/port.sh" ]; then
  if [ -f "$SS_ROOT/.ss-series" ]; then
    [ "$(cat "$SS_ROOT/.ss-series")" = "$(series_id)" ] && current=1 || current=0
  else  # preparado antes de que se anotara la serie (o un arbol de trabajo): tiene que tener aplicado el ultimo parche
    last="$(patches | tail -n 1)"
    patch -p1 -R -l -f --dry-run -s -d "$SS_ROOT" < "$here/patches/ps2-native-recomp/$last" >/dev/null 2>&1 && current=1 || current=0
  fi
  if [ "$current" != 1 ]; then
    echo "[setup-runtime] el runtime en $SS_ROOT es de otra version de los parches y no se toca." >&2
    echo "[setup-runtime] elegi otra carpeta de trabajo (SS_ROOT; en el launcher, pestaña Preparacion) o renombra esa carpeta." >&2
    echo "[setup-runtime] no la borres sin antes copiar tu memory card, si la guardaste dentro (games/)." >&2
    exit 1
  fi
  echo "[setup-runtime] ya existe el runtime en $SS_ROOT: no se toca"
  exit 0
fi
if [ -e "$SS_ROOT" ] && [ -n "$(ls -A "$SS_ROOT" 2>/dev/null)" ]; then
  echo "[setup-runtime] $SS_ROOT existe, no esta vacio y no es el runtime: no lo piso" >&2
  exit 1
fi
command -v git >/dev/null || { echo "falta git" >&2; exit 1; }
command -v patch >/dev/null || { echo "falta patch (viene con Git for Windows en usr/bin)" >&2; exit 1; }
mkdir -p "$(dirname "$SS_ROOT")"
tmp="$SS_ROOT.parcial"
[ -e "$tmp" ] && { echo "[setup-runtime] quedo una carpeta a medias: $tmp (borrala a mano y repeti)" >&2; exit 1; }
cleanup() { [ "${ok:-0}" = 1 ] || { echo "[setup-runtime] fallo: borro mi carpeta a medias $tmp" >&2; rm -rf "$tmp"; }; }
trap cleanup EXIT
echo "[setup-runtime] clonando $UPSTREAM"
git -c core.autocrlf=false clone -q "$UPSTREAM" "$tmp"
git -C "$tmp" -c core.autocrlf=false checkout -q "$BASE"
n=0
while IFS= read -r line; do
  case "$line" in ''|'#'*) continue ;; esac
  p="$here/patches/ps2-native-recomp/$line"
  [ -f "$p" ] || { echo "[setup-runtime] falta el parche $line" >&2; exit 1; }
  patch -p1 -d "$tmp" --no-backup-if-mismatch -s < "$p" || { echo "[setup-runtime] fallo el parche $line" >&2; exit 1; }
  n=$((n + 1))
done < "$SERIES"
series_id > "$tmp/.ss-series"
rmdir "$SS_ROOT" 2>/dev/null || true  # si el usuario creo la carpeta vacia, mv meteria la nueva ADENTRO
mv "$tmp" "$SS_ROOT"
ok=1
echo "[setup-runtime] listo: base $BASE y $n parches en $SS_ROOT"
