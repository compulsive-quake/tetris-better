#!/usr/bin/env sh
# Copies the mod into the game folder (or removes it with: ./install.sh uninstall).
set -e
cd "$(dirname "$0")"
GAME="${PPT2_DIR:-/c/Program Files (x86)/Steam/steamapps/common/PuyoPuyoTetris2}"
[ -f "$GAME/PuyoPuyoTetris2.exe" ] || { echo "game not found in $GAME (set PPT2_DIR)"; exit 1; }
if [ "$1" = "uninstall" ]; then
    rm -f "$GAME/dinput8.dll" "$GAME/tetris_better.log"
    echo "removed mod from $GAME"
    echo "If 'X Hard Drop' was selected, pick another preset BEFORE uninstalling, or gamepad controls will not respond."
else
    cp build/dinput8.dll "$GAME/dinput8.dll"
    echo "installed to $GAME/dinput8.dll"
fi
