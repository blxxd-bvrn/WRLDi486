# WRLDi486 incremental build (Turbo C 2.01 inside a headless DOSBox-X)
#   build.ps1              build everything that is out of date
#   build.ps1 -Target wrld only the shell (WRLD.EXE)
#   build.ps1 -Target wolf only the Wolf3D-style game (WOLF3D.EXE)
#   build.ps1 -Clean       rebuild from scratch
param([string]$Target = "all", [switch]$Clean)
$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
$dbx  = Join-Path $root "tools\dosbox-x\dosbox-x.exe"

$targets = [ordered]@{
    wrld = @{ Src = "SRC";      Obj = "BUILD\WRLD"; Exe = "DISK\WRLD\WRLD.EXE" }
    wolf = @{ Src = "SRC\WOLF"; Obj = "BUILD\WOLF"; Exe = "DISK\GAMES\WOLF3D\WOLF3D.EXE" }
    stub = @{ Src = "SRC\STUB"; Obj = "BUILD\STUB"; Exe = "BUILD\STUB\STUB.EXE" }
}
$sel = if ($Target -eq "all") { @($targets.Keys) } else { @($Target) }

$mutex = New-Object System.Threading.Mutex($false, "Global\WRLDi486Build")
[void]$mutex.WaitOne()
try {
    $bat = New-Object System.Collections.Generic.List[string]
    $bat.Add("@echo off")
    $bat.Add("C:")
    $logs = @()
    New-Item -ItemType Directory -Force (Join-Path $root "BUILD\LOGS") | Out-Null
    Get-ChildItem (Join-Path $root "BUILD\LOGS") -Filter *.LOG -ErrorAction SilentlyContinue | Remove-Item -Force

    foreach ($t in $sel) {
        $cfg    = $targets[$t]
        $srcDir = Join-Path $root $cfg.Src
        $objDir = Join-Path $root $cfg.Obj
        $exe    = Join-Path $root $cfg.Exe
        New-Item -ItemType Directory -Force $objDir | Out-Null
        New-Item -ItemType Directory -Force (Split-Path $exe) | Out-Null
        if ($Clean) { Get-ChildItem $objDir -Filter *.OBJ | Remove-Item -Force }

        # compiler options live in a TURBOC.CFG next to the objects (keeps DOS command lines short)
        $tcc = "-ml`r`n-1`r`n-O`r`n-Z`r`n-d`r`n-w`r`n-w-pia`r`n-IC:\TC\INCLUDE;C:\$($cfg.Src)`r`n-LC:\TC\LIB`r`n-n" + "C:\$($cfg.Obj)`r`n"
        [IO.File]::WriteAllText((Join-Path $objDir "TURBOC.CFG"), $tcc)

        # Turbo C needs DOS (CRLF) line endings
        foreach ($f in @(Get-ChildItem $srcDir -Filter *.C) + @(Get-ChildItem $srcDir -Filter *.H)) {
            $txt = [IO.File]::ReadAllText($f.FullName)
            if ($txt -match "(?<!`r)`n") {
                $txt = $txt -replace "`r`n", "`n" -replace "`n", "`r`n"
                [IO.File]::WriteAllText($f.FullName, $txt)
            }
        }
        $sources = Get-ChildItem $srcDir -Filter *.C | Sort-Object Name
        $hdrTime = (Get-ChildItem $srcDir -Filter *.H | Measure-Object -Property LastWriteTime -Maximum).Maximum
        $stale = @()
        foreach ($s in $sources) {
            $o = Join-Path $objDir ($s.BaseName.ToUpper() + ".OBJ")
            if (-not (Test-Path $o)) { $stale += $s; continue }
            $ot = (Get-Item $o).LastWriteTime
            if ($s.LastWriteTime -gt $ot -or ($hdrTime -and $hdrTime -gt $ot)) { $stale += $s }
        }
        $bat.Add("cd \$($cfg.Obj)")
        foreach ($s in $stale) {
            $n = $s.BaseName.ToUpper()
            $o = Join-Path $objDir "$n.OBJ"
            if (Test-Path $o) { Remove-Item $o -Force }
            $bat.Add("C:\TC\TCC -c C:\$($cfg.Src)\$n.C > C:\BUILD\LOGS\$n.LOG")
            $logs += "$n.LOG"
        }
        # link response file
        $objs = @("C:\TC\LIB\C0L") + ($sources | ForEach-Object { $_.BaseName.ToUpper() })
        $lines = @()
        for ($i = 0; $i -lt $objs.Count; $i += 6) {
            $chunk = ($objs[$i..([Math]::Min($i + 5, $objs.Count - 1))]) -join " "
            if ($i + 6 -lt $objs.Count) { $chunk += " +" }
            $lines += $chunk
        }
        $lines += "C:\$($cfg.Exe)"
        $lines += ""
        $lines += "C:\TC\LIB\EMU C:\TC\LIB\MATHL C:\TC\LIB\CL"
        [IO.File]::WriteAllText((Join-Path $objDir "LINK.RSP"), (($lines -join "`r`n") + "`r`n"))
        $linkName = "L_" + $t.ToUpper() + ".LOG"
        $bat.Add("C:\TC\TLINK /c /x @LINK.RSP > C:\BUILD\LOGS\$linkName")
        $logs += $linkName
        Write-Host ("[{0}] compiling {1} of {2} files" -f $t, $stale.Count, $sources.Count)
    }
    $bat.Add("exit")
    [IO.File]::WriteAllText((Join-Path $root "BUILD\_BUILD.BAT"), (($bat -join "`r`n") + "`r`n"))

    $conf = @"
[sdl]
output=surface
[dosbox]
memsize=16
[cpu]
core=dynamic
cycles=max
[autoexec]
mount c "$root"
c:
call C:\BUILD\_BUILD.BAT
exit
"@
    $confPath = Join-Path $root "BUILD\_build.conf"
    [IO.File]::WriteAllText($confPath, $conf)
    $p = Start-Process -FilePath $dbx -ArgumentList @("-silent", "-nolog", "-conf", "`"$confPath`"") -PassThru -WindowStyle Hidden
    if (-not $p.WaitForExit(600000)) { $p.Kill(); throw "DOSBox-X build timed out" }

    $errors = 0; $warns = 0
    foreach ($l in $logs) {
        $f = Join-Path $root "BUILD\LOGS\$l"
        if (-not (Test-Path $f)) { continue }
        foreach ($line in Get-Content $f) {
            if ($line -match "^(Error|Fatal)" -or $line -match "Undefined symbol|Error:|Fatal:|exceeds|too large|Out of memory") { Write-Host $line -ForegroundColor Red; $errors++ }
            elseif ($line -match "^Warning") { Write-Host $line -ForegroundColor Yellow; $warns++ }
        }
    }
    foreach ($t in $sel) {
        $exe = Join-Path $root $targets[$t].Exe
        if (Test-Path $exe) { $i = Get-Item $exe; Write-Host ("[{0}] {1}  {2} bytes  {3}" -f $t, $targets[$t].Exe, $i.Length, $i.LastWriteTime) }
    }
    if ($errors -gt 0) { Write-Host "BUILD FAILED: $errors error(s), $warns warning(s)" -ForegroundColor Red; exit 1 }
    # DOS-side build script so WRLDi486 can be rebuilt from its own MS-DOS Prompt (project root = D:)
    if ($sel -contains "wrld") {
        $dm = Join-Path $root "BUILD\DOSMAKE"
        New-Item -ItemType Directory -Force $dm | Out-Null
        $srcs = Get-ChildItem (Join-Path $root "SRC") -Filter *.C | Sort-Object Name | ForEach-Object { $_.BaseName.ToUpper() }
        $mk = @("@echo off", "echo Building WRLDi486 with Turbo C 2.01 ...", "D:", "cd \BUILD\DOSMAKE")
        foreach ($s in $srcs) { $mk += "D:\TC\TCC -c -ml -1 -O -Z -d -w-pia -ID:\TC\INCLUDE;D:\SRC D:\SRC\$s.C" ; $mk += "if errorlevel 1 goto fail" }
        $mk += "D:\TC\TLINK /c /x @LINK.RSP"
        $mk += "if errorlevel 1 goto fail"
        $mk += "echo Done. Type C:\WRLD to start the new build."
        $mk += "goto end"
        $mk += ":fail"
        $mk += "echo Build failed."
        $mk += ":end"
        [IO.File]::WriteAllText((Join-Path $root "MAKEWRLD.BAT"), (($mk -join "`r`n") + "`r`n"))
        $objs = @("D:\TC\LIB\C0L") + $srcs
        $lines = @()
        for ($i = 0; $i -lt $objs.Count; $i += 6) {
            $chunk = ($objs[$i..([Math]::Min($i + 5, $objs.Count - 1))]) -join " "
            if ($i + 6 -lt $objs.Count) { $chunk += " +" }
            $lines += $chunk
        }
        $lines += "C:\WRLD\WRLD.EXE"; $lines += ""; $lines += "D:\TC\LIB\EMU D:\TC\LIB\MATHL D:\TC\LIB\CL"
        [IO.File]::WriteAllText((Join-Path $dm "LINK.RSP"), (($lines -join "`r`n") + "`r`n"))
    }
    # application stubs: copies of STUB.EXE tagged with the internal application name
    $stub = Join-Path $root "BUILD\STUB\STUB.EXE"
    if (($sel -contains "stub") -and (Test-Path $stub)) {
        $bytes = [IO.File]::ReadAllBytes($stub)
        foreach ($a in "PROGMAN","WINFILE","CONTROL","NOTEPAD","PBRUSH","CHARMAP","CLOCK","CALENDAR","SOL","WINMINE","REVERSI","HANGMAN","WRLDINFO","TASKMAN","MUSIC","SOUNDREC","MPLAYER") {
            $tag = [Text.Encoding]::ASCII.GetBytes("WRLDAPP:$a`r`n")
            [IO.File]::WriteAllBytes((Join-Path $root "DISK\WRLD\$a.EXE"), $bytes + $tag)
        }
        Write-Host "[stub] application stubs written to DISK\WRLD"
    }
    Write-Host "BUILD OK ($warns warning(s))" -ForegroundColor Green
}
finally { $mutex.ReleaseMutex() }
