# Builds build\dinput8.dll (the mod) and build\tetris_better_editor.exe with the Zig from setup.ps1.
#   powershell -ExecutionPolicy Bypass -File build.ps1
$ErrorActionPreference = 'Stop'
Set-Location $PSScriptRoot

$zig = Get-ChildItem -Path tools -Filter zig.exe -Recurse -Depth 1 -ErrorAction SilentlyContinue |
    Select-Object -First 1
if (-not $zig) { throw 'Zig not found in tools\. Run setup.ps1 first.' }

New-Item -ItemType Directory -Force build | Out-Null
& $zig.FullName cc -target x86_64-windows-gnu -O2 -shared -s -Wall -Wextra `
    -o build/dinput8.dll src/tetris_better.c src/profiles.c src/dinput8.def
if ($LASTEXITCODE -ne 0) { throw "mod build failed ($LASTEXITCODE)" }

& $zig.FullName cc -target x86_64-windows-gnu -O2 -s -Wall -Wextra -municode '-Wl,--subsystem,windows' `
    -o build/tetris_better_editor.exe src/editor.c src/profiles.c src/editor.rc `
    -luser32 -lgdi32 -lcomctl32 -lshell32 -lole32 -ladvapi32
if ($LASTEXITCODE -ne 0) { throw "editor build failed ($LASTEXITCODE)" }

Remove-Item build\*.lib, build\*.pdb -ErrorAction SilentlyContinue
Write-Host 'built build\dinput8.dll and build\tetris_better_editor.exe'
