#!/usr/bin/env sh
# sh build.sh       -> build/xinput1_3.dll (release)
# sh build.sh dev   -> build/dev/xinput1_3.dll with the test harness; never publish that one
set -e
cd "$(dirname "$0")"
ZIG=$(ls -d tools/zig-*/ 2>/dev/null | head -1)zig.exe
[ -f "$ZIG" ] || { echo "Zig not found in tools/: run setup.ps1 first"; exit 1; }
OUT=build; DEF=
if [ "$1" = dev ]; then OUT=build/dev; DEF=-DMOD_DEV; fi
mkdir -p $OUT
"$ZIG" c++ -target x86_64-windows-gnu -O2 -shared -s -Wall -Wextra -Wno-cast-function-type -Wno-missing-field-initializers \
    -fno-exceptions -fno-rtti $DEF -o $OUT/xinput1_3.dll src/*.cpp src/xinput1_3.def -ld3d11 -ldxgi -luuid -ld2d1 -ldwrite -luser32 -lgdi32
rm -f $OUT/*.lib $OUT/*.pdb
echo "built $OUT/xinput1_3.dll"
