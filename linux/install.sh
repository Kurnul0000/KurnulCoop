#!/usr/bin/env bash
# Copies KurnulCoop into a GTA San Andreas folder (v1.0 US exe needed).
#   ./linux/install.sh "/path/to/GTA San Andreas"
set -euo pipefail
here="$(cd "$(dirname "$0")/.." && pwd)"
game="${1:?usage: install.sh /path/to/gta-san-andreas}"
src="$here/dist"
[ -d "$src" ] || src="$here"   # running from an unpacked release

[ -f "$game/models/gta3.img" ] || { echo "That doesn't look like a GTA San Andreas folder: $game"; exit 1; }

# keep the game's own eax.dll as eax_orig.dll, our loader takes its place
if [ -f "$game/eax.dll" ] && [ ! -f "$game/eax_orig.dll" ]; then
    mv "$game/eax.dll" "$game/eax_orig.dll"
fi

mkdir -p "$game/KurnulCoop"
cp "$src/eax.dll" "$src/KurnulCoopSA.dll" "$src/KurnulCoop.exe" "$game/"
cp "$src/KurnulCoop/main.scm" "$src/KurnulCoop/script.img" "$game/KurnulCoop/"
for f in kurnulcoop-server kurnulcoop-server.exe play.sh host.sh host.bat; do
    [ -f "$src/$f" ] && cp "$src/$f" "$game/"
done
[ -f "$here/linux/play.sh" ] && cp "$here/linux/play.sh" "$here/linux/host.sh" "$game/" 2>/dev/null || true
chmod +x "$game/play.sh" "$game/host.sh" "$game/kurnulcoop-server" 2>/dev/null || true

echo "Installed. Play with:  \"$game/play.sh\""
echo "Host with:  \"$game/host.sh\""
