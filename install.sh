#!/usr/bin/env sh
# Copies the loader into the game folder (or removes it with: ./install.sh uninstall). The mods folder is left alone.
# "./install.sh dev" installs the test build: never play with it.
set -e
cd "$(dirname "$0")"
GAME="${PPT2_DIR:-/c/Program Files (x86)/Steam/steamapps/common/PuyoPuyoTetris2}"
[ -f "$GAME/PuyoPuyoTetris2.exe" ] || { echo "game not found in $GAME (set PPT2_DIR)"; exit 1; }
if [ "$1" = uninstall ]; then rm -f "$GAME/xinput1_3.dll" "$GAME/mods/loader.log"; echo "removed the mod loader"; exit; fi
mkdir -p "$GAME/mods"
if [ "$1" = dev ]; then cp build/dev/xinput1_3.dll "$GAME/"; else cp build/xinput1_3.dll "$GAME/"; fi
echo "installed to $GAME"
