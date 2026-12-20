# tetris-better

A Puyo Puyo Tetris 2 (Steam) mod that adds a 10th gamepad preset to
**Options → Controls → Gamepad Controls**:

**X Hard Drop**: the "Normal" layout, but D-Pad Up/Down do nothing.

| Action | Button |
|---|---|
| Move left / right | D-Pad ← / → (and left stick) |
| Quick / Hard Drop | **X** |
| Fast / Soft Drop | *(none)* |
| D-Pad ↑ / ↓ | *(none)* |
| Rotate left / right | A / B |
| Hold | L / R |
| Skill 1 / 2 / 3 | Y / L2 / R2 |

The preset appears after "One-Hand" in the selector, with its own name, help text and controller
diagram. It is saved like any other preset.

In local multiplayer, each player can also pick it for their own controller on the character-select
screen's Controls setting. Player 1 starts with the preset chosen in Options.

Button names are Xbox (XInput) names. X is the left face button.

## Install

1. Download `dinput8.dll` from the latest
   [release](https://github.com/compulsive-quake/tetris-better/releases/latest).
2. Copy it next to `PuyoPuyoTetris2.exe`
   (default: `C:\Program Files (x86)\Steam\steamapps\common\PuyoPuyoTetris2`).
3. Start the game and pick **X Hard Drop** in Options → Controls → Gamepad Controls.

To uninstall, delete `dinput8.dll` from the game folder. **Switch to another preset first:**
without the mod, the saved "X Hard Drop" choice has no bindings, so gamepad controls would not
respond until you pick a preset again in Options.

## Build from source

```powershell
gh repo clone compulsive-quake/tetris-better    # or git clone
cd tetris-better
powershell -ExecutionPolicy Bypass -File setup.ps1   # once: downloads Zig 0.17.1 (checksum-verified) into tools\
powershell -ExecutionPolicy Bypass -File build.ps1   # -> build\dinput8.dll
```

Then copy `build\dinput8.dll` into the game folder as in [Install](#install). The game must be
closed, because Windows locks the DLL while the game runs.

From Git Bash, `./build.sh` builds (after `setup.ps1`), and `./install.sh` copies the DLL into
the game folder (`./install.sh uninstall` removes it). Set `PPT2_DIR` if the game is not in the
default Steam library.

## How it works

The game files are not modified. `dinput8.dll` is a proxy that the game loads at startup. It
forwards DirectInput to the system DLL and patches the game in memory once Steam's DRM has
decrypted the code. It checks the exact bytes of every patch site first, and if the game version
differs it patches nothing and logs why.

A log is written to `tetris_better.log` in the game folder.

Supported build: Steam, `patch1_34` (see `image/x64/raw/revision.txt`).
Reverse-engineering notes are in [NOTES.md](NOTES.md).

## Limitations

- Online, other players only see the preset name if they also run the mod (it is cosmetic only;
  inputs are handled locally).
