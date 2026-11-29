#!/usr/bin/env bash
# Builds everything from Linux: the native server, and the Windows pieces (game DLL, loader,
# launcher, Windows server) with llvm-mingw. Output ends up in dist/.
#
#   LLVM_MINGW=/path/to/llvm-mingw ./linux/build.sh
set -euo pipefail
cd "$(dirname "$0")/.."

cmake -S . -B build-linux -DCMAKE_BUILD_TYPE=Release >/dev/null
cmake --build build-linux -j"$(nproc)" --target server

if [ -z "${LLVM_MINGW:-}" ] && ! command -v i686-w64-mingw32-clang++ >/dev/null; then
    echo "Server built. For the game files, get llvm-mingw from https://github.com/mstorsjo/llvm-mingw/releases"
    echo "and run again with LLVM_MINGW=/path/to/llvm-mingw"
    exit 0
fi

cmake -S . -B build-win -DCMAKE_TOOLCHAIN_FILE=cmake/mingw-i686.cmake -DCMAKE_BUILD_TYPE=Release >/dev/null
cmake --build build-win -j"$(nproc)" --target client proxy launcher server

rm -rf dist && mkdir -p dist/KurnulCoop
cp build-win/KurnulCoopSA.dll build-win/eax.dll build-win/KurnulCoop.exe build-win/kurnulcoop-server.exe dist/
cp build-linux/kurnulcoop-server dist/
cp scm/main.scm scm/script.img dist/KurnulCoop/
cp linux/play.sh linux/host.sh windows/host.bat dist/
echo "Done, everything is in dist/. Install with: ./linux/install.sh \"/path/to/GTA San Andreas\""
