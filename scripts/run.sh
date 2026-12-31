#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 Abdellah Nsila

# Builds an app and runs it.
#
#   scripts/run.sh sandbox
#   scripts/run.sh sandbox --preset release -- --frames 60 --screenshot shot.png
#
# Everything after "--" goes to the app.
set -euo pipefail
cd "$(dirname "$0")/.."

usage() { sed -n '2,7p' "$0" | sed 's/^# \{0,1\}//'; echo "Apps: sandbox, editor, carball, wickling"; }

app="${1:-sandbox}"
[ $# -gt 0 ] && shift
preset="debug"
while [ $# -gt 0 ]; do
	case "$1" in
		--preset) preset="$2"; shift 2 ;;
		--) shift; break ;;
		*) break ;;
	esac
done

case "$app" in
	sandbox) target="Sandbox" ;;
	editor)  target="Editor" ;;
	carball) target="CarBall" ;;
	wickling) target="Wickling" ;;
	-h|--help) usage; exit 0 ;;
	*) echo "Unknown app: $app" >&2; usage >&2; exit 1 ;;
esac

[ -f "build/$preset/build.ninja" ] || cmake --preset "$preset"
cmake --build --preset "$preset" --target "$target"
exec "./build/$preset/bin/$target" "$@"
