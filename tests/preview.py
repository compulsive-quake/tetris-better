"""python tests/preview.py [ICON.png] [MENU_SCREENSHOT.png] : draws the Mods tab and window to tests/out/*.png, without the game."""
import os, struct, subprocess, sys
from pathlib import Path
from PIL import Image
root = Path(__file__).resolve().parent.parent; out = root / "tests/out"; out.mkdir(exist_ok=True)
zig = next(root.glob("tools/zig-*/zig.exe"))
game = os.environ.get("PPT2_DIR", r"C:\Program Files (x86)\Steam\steamapps\common\PuyoPuyoTetris2")
subprocess.run([zig, "c++", "-target", "x86_64-windows-gnu", "-O2", "-municode", "-Wall", "-Wextra", "-Wno-cast-function-type", "-Wno-missing-field-initializers", "-fno-exceptions", "-fno-rtti",
                "-o", out / "preview.exe", root / "tests/preview.cpp", root / "src/canvas.cpp", root / "src/style.cpp", "-ld2d1", "-ldwrite", "-luuid", "-lgdi32", "-luser32"], check=True)
subprocess.run([out / "preview.exe", game + "\\", sys.argv[1] if len(sys.argv) > 1 else ""], check=True, cwd=out)
back = Image.open(sys.argv[2]).convert("RGBA") if len(sys.argv) > 2 else Image.new("RGBA", (16, 9), (120, 90, 130, 255))
for f in out.glob("*.raw"):
    d = f.read_bytes(); size = struct.unpack_from("<II", d)
    im = back.resize(size); im.alpha_composite(Image.frombytes("RGBa", size, d[8:], "raw", "BGRa").convert("RGBA"))
    im.convert("RGB").save(f.with_suffix(".png")); f.unlink()
