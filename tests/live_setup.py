"""With the cursor on the Championship panel: opens the set-up screen, presses Start, goes back, N times. The list must not change."""
import os, sys, time
from live import h
game = os.environ.get("PPT2_DIR", r"C:\Program Files (x86)\Steam\steamapps\common\PuyoPuyoTetris2")
def modes(): return [l.strip() for l in open(game + r"\mods\championship\championship.ini") if l.startswith("Modes")][0]
want, bad, n = modes(), 0, int(sys.argv[1]) if len(sys.argv) > 1 else 12
for i in range(n):
    h.tap(0, "A", wait=1.1); h.tap(0, "S", wait=1.2); h.tap(0, "B", wait=1.0); h.tap(0, "B", wait=1.0)
    if modes() != want: print("round", i + 1, "changed:", want, "->", modes()); want = modes(); bad += 1
print(n, "rounds,", bad, "changes"); sys.exit(bad > 0)
