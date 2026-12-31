#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 Abdellah Nsila

# Exports a Blender file for the engine: ./scripts/export.sh art/mygame/Car.blend
# The result is assets/mygame/Car.glb. A second argument chooses another file.
set -euo pipefail

if [ $# -lt 1 ] || [ $# -gt 2 ]; then
	echo "usage: ./scripts/export.sh model.blend [model.glb]" >&2
	exit 1
fi
root="$(cd "$(dirname "$0")/.." && pwd)"
source="$(realpath "$1")"
if [ $# -eq 2 ]; then
	target="$(realpath -m "$2")"
elif [[ "$source" == "$root/art/"* ]]; then
	target="$root/assets/${source#"$root/art/"}"
else
	echo "$1 is not in the folder art/. Say where the result belongs, as the second argument." >&2
	exit 1
fi
target="${target%.blend}"
target="${target%.glb}.glb"
blender="${BLENDER_PATH:-$(command -v blender || true)}"
if [ -z "$blender" ]; then
	echo "Blender was not found. Set BLENDER_PATH to its program file, for example:" >&2
	echo "  export BLENDER_PATH=/opt/blender/blender" >&2
	exit 1
fi

mkdir -p "$(dirname "$target")"

# Blender prints a lot. Show it only if something goes wrong.
log="$(mktemp)"
trap 'rm -f "$log"' EXIT
if ! "$blender" --background --factory-startup "$source" --python-exit-code 1 \
	--python "$root/tools/blender/export.py" -- "$target" >"$log" 2>&1; then
	cat "$log" >&2
	echo "Could not export $source" >&2
	exit 1
fi
echo "Exported ${target#"$root/"}"
