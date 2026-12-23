#!/usr/bin/env sh
# Builds and runs the tests that need no game.
set -e
cd "$(dirname "$0")/.."
ZIG=$(ls -d tools/zig-*/ | head -1)zig.exe; O=tests/out/unit; M=$O/mods
rm -rf "$O"; mkdir -p $M/good $M/noini $M/empty $M/twodlls $M/broken $M/foreign $M/refuses $M/escape
CC="$ZIG cc -target x86_64-windows-gnu -O2 -Wall -Wextra"
$CC -shared -s -o $O/ok.dll tests/testmod.c & A=$!
$CC -shared -s -DREFUSE -o $M/refuses/refuses.dll tests/testmod.c & B=$!
"$ZIG" c++ -target x86_64-windows-gnu -O2 -Wall -Wextra -Wno-cast-function-type -Wno-missing-field-initializers -municode -fno-exceptions -fno-rtti \
    -o $O/unit.exe tests/unit.cpp src/hook.cpp src/mods.cpp -luser32 & C=$!
wait $A; wait $B; wait $C
cp $O/ok.dll $M/good/other-name.dll; cp $O/ok.dll $M/noini/noini.dll; cp $O/ok.dll $M/twodlls/a.dll; cp $O/ok.dll $M/twodlls/b.dll; cp $O/ok.dll $O/outside.dll
printf '\357\273\277[Mod]\r\nName = G\303\266\303\266d Mod\r\nVersion=1.2\r\nDescription=a = b; c\r\n[Other]\r\nName=no\r\n' > $M/good/mod.ini
printf x > $M/good/icon.png; printf 'not a dll' > $M/broken/broken.dll; printf '[Mod]\nDLL=..\\..\\outside.dll\n' > $M/escape/mod.ini
cp /c/Windows/System32/version.dll $M/foreign/foreign.dll
$O/unit.exe "$(cygpath -w "$PWD/$O")\\"
