# Run a DOS command headless inside DOSBox-X (C: = DISK, D: = project root)
# and convert every *.BMP written to C:\SHOTS into PNG files in BUILD\SHOTS.
#   test.ps1 -Cmd "CD \WRLD|WRLD.EXE /SCRIPT=C:\WRLD\TEST\BASIC.SCR"
param([Parameter(Mandatory = $true)][string]$Cmd, [int]$TimeoutSec = 120, [switch]$Audio)
$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
$dbx  = Join-Path $root "tools\dosbox-x\dosbox-x.exe"
$shots = Join-Path $root "DISK\SHOTS"
$out   = Join-Path $root "BUILD\SHOTS"
New-Item -ItemType Directory -Force $shots, $out | Out-Null

$mutex = New-Object System.Threading.Mutex($false, "Global\WRLDi486Build")
[void]$mutex.WaitOne()
try {
    Get-ChildItem $shots -Filter *.BMP -ErrorAction SilentlyContinue | Remove-Item -Force
    $cmds = ($Cmd -split "\|") -join "`r`n"
    $conf = @"
[sdl]
output=surface
[dosbox]
memsize=16
machine=svga_s3
[cpu]
core=dynamic
cputype=486
cycles=max
[sblaster]
sbtype=sb16
oplmode=opl3
recording source=1khz tone
[midi]
mpu401=intelligent
mididevice=none
[dos]
xms=true
ems=true
umb=true
[autoexec]
mount c "$root\DISK"
mount d "$root"
c:
$cmds
exit
"@
    $confPath = Join-Path $root "BUILD\_test.conf"
    [IO.File]::WriteAllText($confPath, $conf)
    $dargs = @("-nolog", "-conf", "`"$confPath`""); if (-not $Audio) { $dargs = @("-silent") + $dargs }
    $p = Start-Process -FilePath $dbx -ArgumentList $dargs -PassThru -WindowStyle Hidden
    if (-not $p.WaitForExit($TimeoutSec * 1000)) { $p.Kill(); Write-Host "TIMEOUT (killed after $TimeoutSec s)" -ForegroundColor Red }

    Add-Type -AssemblyName System.Drawing
    foreach ($b in Get-ChildItem $shots -Filter *.BMP) {
        $img = [System.Drawing.Image]::FromFile($b.FullName)
        $png = Join-Path $out ($b.BaseName.ToLower() + ".png")
        $img.Save($png, [System.Drawing.Imaging.ImageFormat]::Png); $img.Dispose()
        Write-Host "shot: $png"
    }
    $log = Join-Path $root "DISK\WRLD\WRLD.LOG"
    if (Test-Path $log) { Get-Content $log | Select-Object -Last 40 }
}
finally { $mutex.ReleaseMutex() }
