#!/usr/bin/env bash
# Exports a Blender file for the engine: ./scripts/export.sh art/mygame/Car.blend
# The result is assets/mygame/Car.glb. A second argument chooses another file.
set -euo pipefail
cd "$(dirname "$0")/.."

if [ $# -lt 1 ] || [ $# -gt 2 ]; then
	echo "usage: ./scripts/export.sh model.blend [model.glb]" >&2
	exit 1
fi
blender="${BLENDER_PATH:-$(command -v blender || true)}"
if [ -z "$blender" ]; then
	echo "Blender was not found. Set BLENDER_PATH to its program file, for example:" >&2
	echo "  export BLENDER_PATH=/opt/blender/blender" >&2
	exit 1
fi

source="$1"
target="${2:-assets/${source#art/}}"
target="${target%.blend}"
target="${target%.glb}.glb"
mkdir -p "$(dirname "$target")"

# Blender prints a lot. Show it only if something goes wrong.
log="$(mktemp)"
trap 'rm -f "$log"' EXIT
if ! "$blender" --background --factory-startup "$source" --python-exit-code 1 \
	--python tools/blender/export.py -- "$target" >"$log" 2>&1; then
	cat "$log" >&2
	echo "Could not export $source" >&2
	exit 1
fi
echo "Exported $target"
