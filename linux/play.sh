#!/usr/bin/env bash
# Starts the KurnulCoop launcher in Wine. Put this in your GTA San Andreas folder.
#
# The game keeps its own folder path in a 128 character buffer and crashes when the path is
# longer, which Wine paths like Z:\home\you\Games\... easily are. So we link the folder to
# C:\kurnulcoop inside the Wine prefix and run it from there.
set -euo pipefail
game="$(cd "$(dirname "$0")" && pwd)"
export WINEPREFIX="${WINEPREFIX:-$HOME/.local/share/kurnulcoop/wine}"
export WINEDEBUG="${WINEDEBUG:--all}"

if [ ! -d "$WINEPREFIX/drive_c" ]; then
    echo "Setting up a Wine prefix for KurnulCoop in $WINEPREFIX (first run only)..."
    mkdir -p "$WINEPREFIX"  # Wine won't make the folders above it
    WINEARCH=win64 wineboot -i >/dev/null 2>&1
fi
ln -sfn "$game" "$WINEPREFIX/drive_c/kurnulcoop"

cd "$WINEPREFIX/drive_c/kurnulcoop"
exec wine 'C:\kurnulcoop\KurnulCoop.exe' "$@"
