# Tetris Better: Mod Loader

Loads mods for Puyo Puyo Tetris 2 (Steam, patch 1.34) from a `mods` folder, and adds a **Mods** tab to the top of the
game's main menu that shows which mods are installed and whether they run.

> **Looking for the custom pad layouts?** That mod was called tetris-better until December 2026 and is now
> [tetris-better-controls](https://github.com/compulsive-quake/tetris-better-controls)
> ([download](https://github.com/compulsive-quake/tetris-better-controls/releases/latest)).
> Releases v1.x here are copies of its old releases, so that old links keep working. The loader starts at v2.0.0.

Mods for the loader: [Championship](https://github.com/compulsive-quake/tetris-better-championship) (from version 1.1.0).

## Install

1. Close the game and copy `xinput1_3.dll` from the latest [release](https://github.com/compulsive-quake/tetris-better/releases/latest) next to `PuyoPuyoTetris2.exe`
   (default: `C:\Program Files (x86)\Steam\steamapps\common\PuyoPuyoTetris2`).
2. Put each mod's folder into the `mods` folder there (the loader creates it on the first start):

```
PuyoPuyoTetris2\
  PuyoPuyoTetris2.exe
  xinput1_3.dll              the loader
  mods\
    loader.log
    championship\            one folder per mod
      mod.ini
      championship.dll
      icon.png
```

3. Start the game. In the main menu press **Y** (keyboard: **M**) or click **Mods**.

To remove a mod, delete its folder. To remove the loader, delete `xinput1_3.dll`. No game files are changed.

## Making a mod

`mod.ini` (UTF-8; every line is optional):

```ini
[Mod]
Name=My Mod
Version=1.0
Author=me
Description=One or two sentences for the Mods menu.
DLL=mymod.dll
```

Without `DLL`, the loader takes `<folder>.dll` or the only DLL there. `icon.png` is square, 256 pixels or more.

The DLL exports one function. The interface is [include/tetris_better.h](include/tetris_better.h):

```c
#include "tetris_better.h"
static const TbApi *tb;
static void frame(void) { if (tb->buttons() & TB_LB) tb->log(tb, "LB is down"); }

TB_EXPORT const char *tb_mod_init(const TbApi *api, TbMod *mod) {
    tb = api;
    if (!api->original(0x1234, "\x48\x8b", 2)) return "This version of the game is not supported.";
    mod->frame = frame;
    return NULL;
}
```

The loader waits for the game's code to be decrypted, reads pads, keyboard and mouse, and keeps input from the game while a mod's
screen is open. Hooks made with `tb->hook` can share a function: several mods may hook the same one. Mods that would each need their own
system DLL name, or that fight over the per-frame function, now fit together.

## Build and test

```
powershell -ExecutionPolicy Bypass -File setup.ps1    # once: downloads the pinned Zig compiler
powershell -ExecutionPolicy Bypass -File build.ps1    # or: sh build.sh
sh tests/unit.sh                                      # hook registry and mod loading, without the game
python tests/preview.py                               # pictures of the menu in tests/out, without the game (needs Pillow)
sh build.sh dev                                       # test build with a remote control; never publish it
```

The test build listens on `\\.\pipe\ppt2_loader`.

Unofficial fan project, not affiliated with SEGA, Valve or The Tetris Company. No game content is included. Use at your own risk.
