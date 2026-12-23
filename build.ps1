# Builds build\xinput1_3.dll with the Zig from setup.ps1.
#   powershell -ExecutionPolicy Bypass -File build.ps1
$ErrorActionPreference = 'Stop'
Set-Location $PSScriptRoot
$zig = Get-ChildItem -Path tools -Filter zig.exe -Recurse -Depth 1 -ErrorAction SilentlyContinue | Select-Object -First 1
if (-not $zig) { throw 'Zig not found in tools\. Run setup.ps1 first.' }
New-Item -ItemType Directory -Force build | Out-Null
$src = (Get-ChildItem src/*.cpp | Sort-Object Name).ForEach({ "src/$($_.Name)" })
& $zig.FullName c++ -target x86_64-windows-gnu -O2 -shared -s -Wall -Wextra -Wno-cast-function-type -Wno-missing-field-initializers `
    -fno-exceptions -fno-rtti -o build/xinput1_3.dll $src src/xinput1_3.def -ld3d11 -ldxgi -luuid -ld2d1 -ldwrite -luser32 -lgdi32
if ($LASTEXITCODE -ne 0) { throw "build failed ($LASTEXITCODE)" }
Remove-Item build\*.lib, build\*.pdb -ErrorAction SilentlyContinue
Write-Host 'built build\xinput1_3.dll'
