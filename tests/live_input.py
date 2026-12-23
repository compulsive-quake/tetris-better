"""Keyboard and mouse against the Mods tab in the running test build (main menu open): checks what is on screen by its colours."""
import ctypes as C, ctypes.wintypes as W, time, live
from live import h, shot
from PIL import Image
u = C.WinDLL("user32"); u.SetProcessDpiAwarenessContext(C.c_void_p(-4)); found = []
@C.WINFUNCTYPE(W.BOOL, W.HWND, W.LPARAM)
def each(w, _):
    c = C.create_unicode_buffer(99); u.GetClassNameW(W.HWND(w), c, 99)
    if c.value == "PuyoPuyoTetris2" and u.IsWindowVisible(W.HWND(w)): found.append(w)
    return True
u.EnumWindows(each, 0); win = W.HWND(found[0]); r = W.RECT(); u.GetClientRect(win, C.byref(r))
def msg(m, w, l): u.PostMessageW(win, m, W.WPARAM(w), W.LPARAM(l))
def key(vk): h.cmd(f"key {vk}"); msg(0x100, vk, 1); time.sleep(.12); h.cmd("key 0"); msg(0x101, vk, 0xC0000001); time.sleep(.5)
def mouse(m, x, y, down):
    px, py = int(x * r.right / 1920), int(y * r.bottom / 1080); h.cmd(f"mouse {px} {py} {down}"); msg(m, down, px | py << 16); time.sleep(.12)
def click(x, y): mouse(0x200, x, y, 0); mouse(0x201, x, y, 1); mouse(0x202, x, y, 0); time.sleep(.5)
def is_open(): # the window's flat upper edge, orange
    h.shot("probe"); p = Image.open(h.WORK / "probe.png"); c = p.getpixel((p.width * 900 // 1920, p.height * 185 // 1080))[:3]
    return c[0] > 230 and 90 < c[1] < 150 and c[2] < 80
bad = 0
def check(what, ok):
    global bad; bad += not ok; print("ok  " if ok else "FAIL", what)
if __name__ == "__main__":
    check("closed at first", not is_open())
    key(ord("M")); check("M opens", is_open()); shot("l_keys")
    key(27); check("Esc closes", not is_open())
    mouse(0x200, 1650, 50, 0); time.sleep(.3); shot("l_hover")
    click(1650, 50); check("click on the tab opens", is_open())
    click(1000, 600); check("click inside keeps it open", is_open())
    click(1520, 890); check("click on Back closes", not is_open())
    click(1650, 50); check("opens again", is_open())
    click(60, 1000); check("click outside closes", not is_open())
    check("still in the menus", h.u32(h.SCENE) == 5 and h.u32(0x1d9e6e0) == 5)
    print("FAILED" if bad else "all passed", bad)
