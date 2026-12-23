#!/usr/bin/env sh
# Quits the running TEST build politely, installs the current one and waits for the title screen. Never use it on someone's game.
cd "$(dirname "$0")/.."; PY=${PY:-python}
taskkill //IM PuyoPuyoTetris2.exe >/dev/null 2>&1
for i in $(seq 80); do tasklist | grep -qi PuyoPuyoTetris2 || break; sleep .25; [ $i = 60 ] && taskkill //F //IM PuyoPuyoTetris2.exe; done
sh install.sh dev || exit 1
cmd //c start "" "steam://rungameid/1259790"
$PY - <<'P'
import sys, time; sys.path.insert(0, 'tests'); import live
end = time.time() + 60
while time.time() < end:
    try:
        open(r'\\.\pipe\ppt2_loader', 'r+b', buffering=0).close()
        if live.h.u32(live.h.SCENE) == 3: sys.exit(0)
    except OSError: pass
    time.sleep(.3)
sys.exit('no title screen')
P
