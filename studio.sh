#!/usr/bin/env bash
# Launch StarCraft FP Studio — local web tool for levels, missions, triggers, sprites, and assets.
#   ./studio.sh [--port 7749] [--open]
set -euo pipefail
cd "$(dirname "$(readlink -f "$0")")"

DATA_DIR="${DATA_DIR:-../starcraft-data/casc-scratch/extracted}"
OPENBW_DIR="${OPENBW_DIR:-../starcraft-data/openbw}"
MAPS_DIR="${MAPS_DIR:-$HOME/Games/battlenet/drive_c/Program Files (x86)/StarCraft/Maps}"
MODELS_DIR="${MODELS_DIR:-../starcraft-data/SCEvoComplete/SC Evo Complete/SCEvo_Assets.SC2Mod/Base.SC2Assets}"
EYELEVEL_DIR="${EYELEVEL_DIR:-../starcraft-data/eyelevel}"
VERSIONS_DIR="${VERSIONS_DIR:-../starcraft-data/eyelevel-versions}"
EDIT_DIR="${EDIT_DIR:-../starcraft-data/eyelevel-edit}"
WEAPONS_DIR="${WEAPONS_DIR:-$HOME/Downloads/W40K_Boltgun_Doom_a0.9.1/W40K_Boltgun_Doom_a0.9.1}"
SC_DIR="${SC_DIR:-$HOME/.wine/drive_c/GOG Games/Starcraft}"
export DATA_DIR OPENBW_DIR MAPS_DIR MODELS_DIR EYELEVEL_DIR VERSIONS_DIR EDIT_DIR WEAPONS_DIR SC_DIR

[ -d "$DATA_DIR" ]   || { echo "studio.sh: DATA_DIR not found: $DATA_DIR" >&2; exit 1; }
[ -d "$OPENBW_DIR" ] || { echo "studio.sh: OPENBW_DIR not found: $OPENBW_DIR" >&2; exit 1; }

need_build=0
for bin in build/fp_studio_cli build/fp_view build/fp_play; do
  if [ ! -x "$bin" ] || [ -n "$(find src tools/fp_studio_cli.cpp Makefile -newer "$bin" -print -quit 2>/dev/null)" ]; then
    need_build=1
  fi
done
if [ "$need_build" = 1 ]; then
  echo "Building StarCraft FP binaries..." >&2
  make -j"$(nproc)" build/fp_studio_cli build/fp_view build/fp_play >&2
fi

PY="../starcraft-data/sprite3d-venv/bin/python3"
if [ -x "$PY" ]; then
  VENV_SITE="$("$PY" -c "import site; print(site.getsitepackages()[0])" 2>/dev/null || true)"
  if ! "$PY" -c "import aiohttp" >/dev/null 2>&1; then
    PY="python3"
    [ -n "$VENV_SITE" ] && export PYTHONPATH="$VENV_SITE${PYTHONPATH:+:$PYTHONPATH}"
  fi
else
  PY="python3"
fi

exec "$PY" tools/studio/server.py "$@"
