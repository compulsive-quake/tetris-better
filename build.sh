#!/usr/bin/env sh
# Builds build/dinput8.dll with the portable Zig toolchain in tools/.
set -e
cd "$(dirname "$0")"
ZIG=$(ls -d tools/zig-*/ 2>/dev/null | head -1)zig.exe
mkdir -p build
"$ZIG" cc -target x86_64-windows-gnu -O2 -shared -s -Wall -Wextra \
    -o build/dinput8.dll src/tetris_better.c src/dinput8.def
rm -f build/*.lib build/*.pdb
echo "built build/dinput8.dll"
