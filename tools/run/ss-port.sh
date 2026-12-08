#!/usr/bin/env bash
# Traduce el ejecutable del juego a C++ y compila el port con ps2-native-recomp (pasos 1 a 6 de su scripts/port.sh).
# Uso (desde Git Bash):  SS_ISO=/c/ruta/a/la/imagen.iso bash tools/run/ss-port.sh [argumentos extra de port.sh]
#   SS_ISO   (obligatoria) ruta a TU imagen verificada, en formato de Git Bash (/c/...).
#   SS_ROOT  (opcional)    carpeta de ps2-native-recomp; por defecto /c/ss-exp/ps2-native-recomp (fuera de este repo).
# Todo lo generado queda en $SS_ROOT (generated/, build/, games/): NO se versiona ni se comparte.
# Un argumento comun: --rounds N (rondas de exploracion). Con las entradas de config/symbols/entry_points.csv ya cargadas
# (python tools/re/ctor_table.py ... --entries-out $SS_ROOT/games/saintseiya/entries.txt) basta 1 ronda.
set -euo pipefail
: "${SS_ISO:?definí SS_ISO con la ruta de tu imagen (formato /c/...)}"
SS_ROOT="${SS_ROOT:-/c/ss-exp/ps2-native-recomp}"
[ -f "$SS_ISO" ] || { echo "no existe la imagen: $SS_ISO" >&2; exit 1; }
[ -d "$SS_ROOT" ] || { echo "no existe $SS_ROOT (clonar exoteric33/ps2-native-recomp, commit 998cbc1 + patches/ps2-native-recomp/)" >&2; exit 1; }
here="$(cd "$(dirname "$0")/../.." && pwd)"
cd "$SS_ROOT"
# Sondas de la traducción (eerecomp --probes; runtime/src/probe_hooks.cpp del parche defer-8x8): la lista versionada manda
mkdir -p games/saintseiya
cp "$here/config/probes.txt" games/saintseiya/probes.txt
# Funciones reescritas a mano: lista de enganches y codigo (apagado al correr salvo PS2_OVERRIDES; parche function-overrides)
# El paquete publicado no los trae: sin ellos queda la version vacia del parche.
if [ -f "$here/src/overrides/overrides.cpp" ]; then
  cp "$here/config/overrides.txt" games/saintseiya/overrides.txt
  cp "$here/src/overrides/overrides.cpp" runtime/src/overrides.cpp
  cp "$here/src/overrides/overrides_auto.inc" runtime/src/overrides_auto.inc
fi
exec bash scripts/port.sh saintseiya "$SS_ISO" --native-only "$@"
