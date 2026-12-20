# Downloads the pinned Zig toolchain (C compiler) into tools/. Run once after cloning:
#   powershell -ExecutionPolicy Bypass -File setup.ps1
$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'   # Invoke-WebRequest is much faster without the progress bar

$version = '0.17.1'
$sha256  = 'B03F477A1943673E02ACA0F570E8030DFFD536CE1F45CBC4D3326EC31159562E'
$name    = "zig-x86_64-windows-$version"
$url     = "https://ziglang.org/download/$version/$name.zip"

$tools = Join-Path $PSScriptRoot 'tools'
$zig   = Join-Path $tools "$name\zig.exe"

if (Test-Path $zig) {
    Write-Host "Zig $version already set up: $zig"
    exit 0
}

New-Item -ItemType Directory -Force $tools | Out-Null
$zip = Join-Path $tools "$name.zip"

Write-Host "Downloading $url ..."
Invoke-WebRequest -Uri $url -OutFile $zip

$actual = (Get-FileHash -Algorithm SHA256 $zip).Hash
if ($actual -ne $sha256) {
    Remove-Item $zip
    throw "Checksum mismatch for $name.zip (got $actual)"
}

Write-Host 'Extracting ...'
Expand-Archive -Path $zip -DestinationPath $tools -Force
Remove-Item $zip

& $zig version
Write-Host "Ready. Build with: powershell -ExecutionPolicy Bypass -File build.ps1"
