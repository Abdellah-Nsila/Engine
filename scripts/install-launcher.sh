#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 Abdellah Nsila

# Adds the editor to the menu of your desktop, with its icon. It is only for your user, and needs no password.
# Run it again if you move this folder.
#
#   scripts/install-launcher.sh             builds the editor and adds it
#   scripts/install-launcher.sh --remove    removes it from the menu
set -euo pipefail
cd "$(dirname "$0")/.."
root="$(pwd)"
folder="${XDG_DATA_HOME:-$HOME/.local/share}/applications"
file="$folder/engine-editor.desktop" # The window tells the desktop this name, so it finds the icon.

case "${1:-}" in
	"") ;;
	--remove) rm -f "$file"; echo "Removed $file"; exit 0 ;;
	*) sed -n '2,6p' "$0" | sed 's/^# \{0,1\}//'; exit 1 ;;
esac

[ -f build/release/build.ninja ] || cmake --preset release
cmake --build --preset release --target Editor
mkdir -p "$folder"
cat > "$file" <<END
[Desktop Entry]
Type=Application
Name=Engine Editor
Comment=Make 3D and 2D games
Exec="$root/build/release/bin/Editor"
Path=$root
Icon=$root/assets/engine/Logo.png
Terminal=false
Categories=Development;
StartupWMClass=engine-editor
END
echo "Added $file"
