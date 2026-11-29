# Generates all WRLDi486 bitmaps (icons, system bitmaps, wallpapers, boot screen)
# and copies fonts / the original boot image into the DISK folder.
param([string]$BootImage = "")
$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
$disk = Join-Path $root "DISK"
if (-not $BootImage) { $BootImage = Join-Path $root "ASSETS\WRLD.BMP" }
Add-Type -AssemblyName System.Drawing
Add-Type -TypeDefinition ([IO.File]::ReadAllText((Join-Path $PSScriptRoot "assets.cs"))) -ReferencedAssemblies System.Drawing
New-Item -ItemType Directory -Force (Join-Path $disk "WRLD\FONTS"), (Join-Path $root "BUILD") | Out-Null
[Gen]::Run($disk, $BootImage)
[Wfn]::Build((Join-Path $root "ASSETS\SANS.TXT"), (Join-Path $disk "WRLD\FONTS\SANS.WFN"))
Copy-Item $BootImage (Join-Path $disk "WRLD\WRLD.BMP") -Force
foreach ($f in "TRIP.CHR", "SANS.CHR", "GOTH.CHR", "LITT.CHR") { Copy-Item (Join-Path $root "TC\$f") (Join-Path $disk "WRLD\FONTS\$f") -Force }
[Photo]::Png((Join-Path $root "BUILD\ICONSHEET.BMP"), (Join-Path $root "BUILD\iconsheet.png"))
[Photo]::Png((Join-Path $disk "WRLD\BOOT.BMP"), (Join-Path $root "BUILD\boot.png"))
Write-Host "assets generated"
