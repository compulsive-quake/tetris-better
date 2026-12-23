"""Drives the test build in the running game: python tests/live.py menu | STEP...  (steps as in tetris-better-kb/tools/harness.py)
"menu" goes from the title screen to the main menu; A is only pressed when the screenshot shows the right button selected."""
import sys, time
from pathlib import Path
root = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(root.parent / "tetris-better-kb/tools"))
import harness as h
from PIL import Image
h.PIPE = "ppt2_loader"; h.WORK = root / "tests/out"; h.WORK.mkdir(exist_ok=True)
def shot(name):
    h.shot(name); p = h.WORK / f"{name}.png"; im = Image.open(p)
    if im.width > 1280: im.resize((1280, 1280 * im.height // im.width)).save(p)
def yellow(*box): # share of the "selected" colour; box in 960x540 units
    h.shot("probe"); im = Image.open(h.WORK / "probe.png").resize((960, 540)); d = im.crop(box).tobytes(); n = len(d) // 3
    return sum(d[i] > 225 and d[i + 1] > 200 and d[i + 2] < 120 for i in range(0, len(d), 3)) / n
def seek(what, box, least, key):
    for _ in range(7):
        y = yellow(*box); print(what, round(y, 3))
        if y > least: return
        h.tap(0, key, 5, .9)
    raise SystemExit(what + " is not selected: stopping")
def menu():
    h.cmd("conn f"); time.sleep(1.5)
    if h.u32(h.SCENE) == 3: seek("main menu button", (410, 463, 540, 484), .08, "R"); h.tap(0, "A")
    h.wait_scene(5); time.sleep(2.5)
if __name__ == "__main__":
    for t in sys.argv[1:]:
        if t == "menu": menu()
        elif t == "multi": seek("multiplayer panel", (655, 185, 785, 220), .08, "R"); h.tap(0, "A"); time.sleep(1.8)
        elif t.startswith("s:"): shot(t[2:])
        elif t[0] == "w" and t[1:].replace(".", "", 1).isdigit(): time.sleep(float(t[1:]))
        elif t[1:2] == ":" and t[0] in "0123": h.tap(int(t[0]), t[2:])
        elif t.startswith("sc:"): h.wait_scene(int(t[3:]))
        else: print(t, "->", h.cmd(t))
