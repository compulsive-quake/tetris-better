# Downloads the pinned Zig toolchain (C compiler) into tools/. Run once after cloning:
#   powershell -ExecutionPolicy Bypass -File setup.ps1
$ErrorActionPreference = 'Stop'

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

# Plain .NET instead of Invoke-WebRequest/Get-FileHash/Expand-Archive: those live in modules that
# Windows PowerShell 5.1 fails to load when started from PowerShell 7 or Git Bash.
Write-Host "Downloading $url ..."
[Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
(New-Object Net.WebClient).DownloadFile($url, $zip)

$sha = [Security.Cryptography.SHA256]::Create()
$stream = [IO.File]::OpenRead($zip)
try { $actual = -join ($sha.ComputeHash($stream) | ForEach-Object { $_.ToString('X2') }) }
finally { $stream.Dispose(); $sha.Dispose() }
if ($actual -ne $sha256) {
    Remove-Item $zip
    throw "Checksum mismatch for $name.zip (got $actual)"
}

Write-Host 'Extracting ...'
Add-Type -AssemblyName System.IO.Compression.FileSystem
[IO.Compression.ZipFile]::ExtractToDirectory($zip, $tools)
Remove-Item $zip

& $zig version
Write-Host "Ready. Build with: powershell -ExecutionPolicy Bypass -File build.ps1"
