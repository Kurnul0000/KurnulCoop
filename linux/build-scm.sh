#!/usr/bin/env bash
# Compiles scm/main.txt into scm/main.scm + scm/script.img with Sanny Builder 4 under Wine.
#
#   SANNY_DIR=/path/to/sannybuilder ./linux/build-scm.sh
#
# SANNY_DIR is an unpacked Sanny Builder 4 (tested with 4.2.0, sanny.exe inside it).
# The KurnulCoop opcodes (sdk/Sanny Builder 4/data/sa_sbl_coopandreas) are copied into it.
# Wine gets its own prefix in ~/.local/share/kurnulcoop/sb-wine unless WINEPREFIX is set.
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
SANNY_DIR="${SANNY_DIR:?set SANNY_DIR to your Sanny Builder 4 folder}"
export WINEPREFIX="${WINEPREFIX:-$HOME/.local/share/kurnulcoop/sb-wine}"
export WINEDEBUG=-all

[ -f "$SANNY_DIR/sanny.exe" ] || { echo "no sanny.exe in $SANNY_DIR"; exit 1; }
[ -d "$WINEPREFIX/drive_c" ] || wineboot -i >/dev/null 2>&1

cp -r "$ROOT/sdk/Sanny Builder 4/data/sa_sbl_coopandreas" "$SANNY_DIR/data/"

# Sanny Builder (and the game) choke on long paths, so build in a short one: C:\kcscm
WORK="$(mktemp -d)"
trap 'rm -rf "$WORK"; rm -f "$WINEPREFIX/drive_c/kcsb" "$WINEPREFIX/drive_c/kcscm"' EXIT
cp -r "$ROOT/scm/main.txt" "$ROOT/scm/scripts" "$WORK/"
ln -sfn "$SANNY_DIR" "$WINEPREFIX/drive_c/kcsb"
ln -sfn "$WORK" "$WINEPREFIX/drive_c/kcscm"

cd "$SANNY_DIR"
: > compile.log
wine 'C:\kcsb\sanny.exe' --no-splash --mode sa_sbl_coopandreas \
    --compile 'C:\kcscm\main.txt' 'C:\kcscm\main.scm' >/dev/null 2>&1 || true

if [ -s compile.log ]; then
    tr -d '\r' < compile.log
    exit 1
fi
[ -f "$WORK/main.scm" ] && [ -f "$WORK/script.img" ] || { echo "compile produced no output"; exit 1; }

cp "$WORK/main.scm" "$WORK/script.img" "$ROOT/scm/"
echo "built scm/main.scm ($(stat -c %s "$ROOT/scm/main.scm") bytes) and scm/script.img"
