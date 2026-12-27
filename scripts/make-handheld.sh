#!/usr/bin/env bash
# make-handheld.sh [work dir] [px] [samples]: the Handheld Monitor's model, textures, icons, pictures for docs/media and four renders of it (scripts/make-handheld.py).
# A minute and a half at the full 2048 px. Its outputs are committed, so a build doesn't need it.
set -euo pipefail
cd "$(dirname "$0")/.."
work=$(mkdir -p "${1:-/tmp/handheld}" && cd "${1:-/tmp/handheld}" && pwd)
run() { blender -b --factory-startup -t "$1" --python-exit-code 1 --python scripts/make-handheld.py -- "$work" "${@:2}" > "$work/$2${3:-}.log" 2>&1 || { tail -5 "$work/$2${3:-}.log" >&2; return 1; }; }
run 0 model; grep MODEL "$work/model.log"
jobs=()
for pass in BC Refl AOMasks N; do run 4 bake "$pass" "${2:-2048}" "${3:-6}" & jobs+=($!); done
for job in "${jobs[@]}"; do wait "$job"; done
run 6 look & jobs=($!); run 4 icon & jobs+=($!); run 6 media & jobs+=($!)
for job in "${jobs[@]}"; do wait "$job"; done
