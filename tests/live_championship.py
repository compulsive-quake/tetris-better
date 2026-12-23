"""With Championship's set-up screen open in the test build: plays its list with idle players until the menu is back."""
import struct, time
from live import h, shot
t0 = time.time(); k = 0; seen = set()
h.tap(0, "S", wait=1.5); shot("p_players"); h.tap(0, "A", wait=1)
while time.time() - t0 < 75:
    sc = h.u32(h.SCENE); m = h.u64(0x1d9ee00); low = 0
    if not m: m = h.u64(0x1d9edf8); low = 0x48
    if sc in (8, 12):
        h.cmd("speed 1")
        for p in range(4): h.cmd(f"pad {p} 1000 6")
        time.sleep(.15); continue
    if sc == 5:
        if k: time.sleep(1.5); shot("p_end"); break
        time.sleep(.2); continue
    if m:
        st = h.u32(m + 0x2e8 - low)
        if st == 2 and k not in seen: seen.add(k); h.cmd("speed 1"); time.sleep(.6); shot(f"p_{k}hud"); h.cmd("speed 32")
        if st == 5 and max(struct.unpack("<4H", h.read(m + 0x31a - low, 8))) >= 1:
            h.cmd("speed 1"); time.sleep(6.5); shot(f"p_{k}wall"); h.tap(0, "A", wait=.8)
            if h.u32(h.SCENE) == sc and h.u32(0x1d9e6e0) == sc: time.sleep(2); shot("p_crown"); h.tap(0, "A", wait=1)
            k += 1
    time.sleep(.1)
h.cmd("speed 1"); print(k, "games in", round(time.time() - t0, 1), "s")
