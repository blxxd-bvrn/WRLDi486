# Generates the sample songs for Classic WRLD Music Maker (.WMM text format)
# into DISK\WRLD\MUSIC. Ticks: 4 per 1/16 step, 16 per beat.
$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
$out = Join-Path $root "DISK\WRLD\MUSIC"
New-Item -ItemType Directory -Force $out, (Join-Path $out "SOUNDS") | Out-Null

# FM presets (same register layout as MUSIC.C: mod20 car20 mod40 car40 mod60 car60 mod80 car80 modE0 carE0 C0)
$FM = @{
    "Chip Lead"   = "22 21 12 00 F2 F2 23 24 02 02 0A 0 0"
    "Square Lead" = "21 21 0E 00 F0 F1 0F 1F 03 01 0E 0 0"
    "Acid Bass"   = "22 21 0B 00 F6 F3 36 37 01 00 0C 0 0"
    "FM Bass"     = "21 21 15 00 F3 F4 14 26 00 00 0A 0 0"
    "Bell"        = "07 01 20 00 F5 F5 23 24 00 00 06 0 0"
    "Warm Pad"    = "21 22 18 00 41 51 13 15 00 01 0C 0 0"
    "Organ"       = "31 21 1C 00 F0 F0 0F 0F 00 00 01 0 0"
    "Kick Drum"   = "00 00 0B 00 A8 D6 4C 4F 00 00 00 1 28"
    "Snare Drum"  = "0C 01 00 00 F8 F8 B5 B5 00 00 0E 1 60"
    "Closed Hat"  = "0F 0E 00 00 FA FA F7 F7 00 00 0E 1 96"
    "Open Hat"    = "0F 0E 00 00 F6 F5 53 54 00 00 0E 1 96"
    "Marimba"     = "05 01 1A 00 F8 F6 58 58 00 00 04 0 0"
    "Zap"         = "0A 01 00 00 F4 F5 0F 46 00 00 0E 0 0"
}
# a few stand-alone custom sound files
foreach ($n in "Chip Lead", "Acid Bass", "Bell", "Kick Drum", "Warm Pad", "Zap") {
    $p = $FM[$n].Split(" ")
    $fn = ($n -replace "[^A-Za-z0-9]", "").ToUpper()
    if ($fn.Length -gt 8) { $fn = $fn.Substring(0, 8) }
    [IO.File]::WriteAllText((Join-Path $out "SOUNDS\$fn.WSN"), "WRLDSOUND 1`r`n$n`r`n" + ($p[0..10] -join " ") + " " + $p[11] + " " + $p[12] + "`r`n")
}

function New-Song($name, $tempo, $bpb) {
    return @{ Name = $name; Tempo = $tempo; Bpb = $bpb; Sounds = New-Object System.Collections.ArrayList;
        Chans = New-Object System.Collections.ArrayList; Pats = New-Object System.Collections.ArrayList;
        Notes = New-Object System.Collections.ArrayList; Blocks = New-Object System.Collections.ArrayList; Tracks = @{} }
}
function Add-Sound($s, $n) { [void]$s.Sounds.Add($n); return $s.Sounds.Count - 1 }
# type 0 GM, 1 drum, 2 FM
function Add-Chan($s, $name, $type, $prog, $snd, $vol, $pan, $key) { [void]$s.Chans.Add(@($type, $prog, $snd, $vol, $pan, $key, $name)); return $s.Chans.Count - 1 }
function Add-Pat($s, $name, $bars) { [void]$s.Pats.Add(@(($bars * $s.Bpb * 4), $name)); return $s.Pats.Count - 1 }
function N($s, $pat, $ch, $step, $len, $key, $vel = 100) { [void]$s.Notes.Add(@($pat, $ch, [int]($step * 4), [int]($len * 4), $key, $vel)) }
function Blk($s, $trk, $bar, $pat) { [void]$s.Blocks.Add(@($trk, $bar, $pat)) }
function Save-Song($s, $file) {
    $sb = New-Object System.Text.StringBuilder
    [void]$sb.Append("WRLDMUSIC 1`r`nNAME $($s.Name)`r`nTEMPO $($s.Tempo)`r`nBPB $($s.Bpb)`r`n")
    for ($i = 0; $i -lt $s.Sounds.Count; $i++) {
        $p = $FM[$s.Sounds[$i]].Split(" ")
        [void]$sb.Append("SOUND $i " + ($p[0..10] -join " ") + " $($p[11]) $($p[12]) $($s.Sounds[$i])`r`n")
    }
    for ($i = 0; $i -lt $s.Chans.Count; $i++) { $c = $s.Chans[$i]; [void]$sb.Append("CHAN $i $($c[0]) $($c[1]) $($c[2]) $($c[3]) $($c[4]) $($c[5]) 0 0 $($c[6])`r`n") }
    for ($i = 0; $i -lt 8; $i++) { $tn = if ($s.Tracks.ContainsKey($i)) { $s.Tracks[$i] } else { "Track $($i + 1)" }; [void]$sb.Append("TRACK $i 0 $tn`r`n") }
    for ($i = 0; $i -lt $s.Pats.Count; $i++) {
        [void]$sb.Append("PAT $i $($s.Pats[$i][0]) $($s.Pats[$i][1])`r`n")
        foreach ($n in $s.Notes) { if ($n[0] -eq $i) { [void]$sb.Append("N $($n[0]) $($n[1]) $($n[2]) $($n[3]) $($n[4]) $($n[5])`r`n") } }
    }
    foreach ($b in $s.Blocks) { [void]$sb.Append("BLOCK $($b[0]) $($b[1]) $($b[2])`r`n") }
    [void]$sb.Append("END`r`n")
    [IO.File]::WriteAllText((Join-Path $out $file), $sb.ToString())
    Write-Host "wrote $file  ($($s.Notes.Count) notes, $($s.Blocks.Count) blocks)"
}
function K($name) {   # note name -> MIDI number, e.g. "C4" = 60, "F#3"
    $m = [regex]::Match($name, "^([A-G])(#|b)?(-?\d)$")
    $base = @{ C = 0; D = 2; E = 4; F = 5; G = 7; A = 9; B = 11 }[$m.Groups[1].Value]
    if ($m.Groups[2].Value -eq "#") { $base++ } elseif ($m.Groups[2].Value -eq "b") { $base-- }
    return $base + ([int]$m.Groups[3].Value + 1) * 12
}
# writes a monophonic line given "note:len" tokens (len in steps, "r" = rest)
function Line($s, $pat, $ch, $start, $tokens, $vel = 100) {
    $st = $start
    foreach ($t in ($tokens -split "\s+" | Where-Object { $_ })) {
        $p = $t.Split(":"); $len = [double]$p[1]
        if ($p[0] -ne "r") { N $s $pat $ch $st ([Math]::Max(1, $len - 0.25)) (K $p[0]) $vel }
        $st += $len
    }
}

# ======================================================================= 1. WRLD Theme (synth-pop)
$s = New-Song "WRLD Theme" 112 4
$sLead = Add-Sound $s "Chip Lead"; $sBell = Add-Sound $s "Bell"; $sPad = Add-Sound $s "Warm Pad"
$kick = Add-Chan $s "Kick" 1 0 0 110 64 36
$snare = Add-Chan $s "Snare" 1 0 0 100 64 38
$hat = Add-Chan $s "Hi-Hat" 1 0 0 80 70 42
$crash = Add-Chan $s "Crash" 1 0 0 90 60 49
$bass = Add-Chan $s "Bass" 0 38 0 105 64 45
$pad = Add-Chan $s "Pad" 0 89 0 75 50 57
$lead = Add-Chan $s "WRLD Lead" 2 0 $sLead 100 70 72
$bell = Add-Chan $s "Bells" 2 0 $sBell 80 90 84
$s.Tracks[0] = "Drums"; $s.Tracks[1] = "Bass"; $s.Tracks[2] = "Pad"; $s.Tracks[3] = "Lead"; $s.Tracks[4] = "Bells"; $s.Tracks[5] = "FX"
$pIntro = Add-Pat $s "Intro Beat" 4
$pDrums = Add-Pat $s "Drums" 4
$pBass = Add-Pat $s "Bass Line" 4
$pPad = Add-Pat $s "Chords" 4
$pMelA = Add-Pat $s "Melody A" 4
$pMelB = Add-Pat $s "Melody B" 4
$pBell = Add-Pat $s "Bell Arp" 4
$pEnd = Add-Pat $s "Ending" 1
for ($b = 0; $b -lt 4; $b++) {
    $o = $b * 16
    N $s $pIntro $kick ($o) 1 36 110; N $s $pIntro $kick ($o + 8) 1 36 100
    for ($i = 0; $i -lt 16; $i += 2) { N $s $pIntro $hat ($o + $i) 1 42 (70 + ($i % 4) * 8) }
    N $s $pDrums $kick ($o) 1 36 115; N $s $pDrums $kick ($o + 8) 1 36 105; N $s $pDrums $kick ($o + 10) 1 36 85
    N $s $pDrums $snare ($o + 4) 1 38 105; N $s $pDrums $snare ($o + 12) 1 38 110
    for ($i = 0; $i -lt 16; $i += 2) { N $s $pDrums $hat ($o + $i) 1 42 (75 + ($i % 4) * 10) }
    if ($b -eq 3) { N $s $pDrums $snare ($o + 14) 1 38 80; N $s $pDrums $snare ($o + 15) 1 38 95 }
}
N $s $pDrums $crash 0 4 49 100
$roots = @("A2", "F2", "C3", "G2")
for ($b = 0; $b -lt 4; $b++) {
    $r = K $roots[$b]
    foreach ($i in 0, 2, 4, 6, 8, 10, 12, 14) { $k = if ($i -eq 6 -or $i -eq 14) { $r + 12 } else { $r }; N $s $pBass $bass ($b * 16 + $i) 1.5 $k (95 + 15 * (($i % 4) -eq 0)) }
}
$chords = @(@("A3", "C4", "E4"), @("F3", "A3", "C4"), @("C4", "E4", "G4"), @("G3", "B3", "D4"))
for ($b = 0; $b -lt 4; $b++) { foreach ($n in $chords[$b]) { N $s $pPad $pad ($b * 16) 15.5 (K $n) 80 } }
Line $s $pMelA $lead 0 "E5:2 D5:2 C5:4 A4:4 C5:2 D5:2  E5:4 F5:2 E5:2 C5:8  G5:4 E5:2 D5:2 C5:4 D5:4  B4:4 D5:4 G4:8" 105
Line $s $pMelB $lead 0 "A5:3 G5:1 E5:4 r:2 E5:2 G5:2 A5:2  F5:4 E5:2 D5:2 C5:8  E5:2 G5:2 C6:4 B5:2 A5:2 G5:4  D5:2 E5:2 G5:4 B5:8" 105
$arp = @(@("A4", "C5", "E5", "A5"), @("F4", "A4", "C5", "F5"), @("C5", "E5", "G5", "C6"), @("G4", "B4", "D5", "G5"))
for ($b = 0; $b -lt 4; $b++) { for ($i = 0; $i -lt 16; $i += 2) { N $s $pBell $bell ($b * 16 + $i) 1.5 (K $arp[$b][($i / 2) % 4]) (70 + 10 * (($i % 8) -eq 0)) } }
N $s $pEnd $kick 0 1 36 120; N $s $pEnd $crash 0 8 49 115; N $s $pEnd $bass 0 8 (K "A2") 110
foreach ($n in "A3", "C4", "E4") { N $s $pEnd $pad 0 16 (K $n) 85 }
N $s $pEnd $lead 0 12 (K "A5") 100
Blk $s 0 0 $pIntro; Blk $s 0 4 $pDrums; Blk $s 0 8 $pDrums; Blk $s 0 12 $pDrums; Blk $s 0 16 $pDrums
Blk $s 1 4 $pBass; Blk $s 1 8 $pBass; Blk $s 1 12 $pBass; Blk $s 1 16 $pBass
Blk $s 2 0 $pPad; Blk $s 2 4 $pPad; Blk $s 2 8 $pPad; Blk $s 2 12 $pPad; Blk $s 2 16 $pPad
Blk $s 3 8 $pMelA; Blk $s 3 12 $pMelB; Blk $s 3 16 $pMelA
Blk $s 4 4 $pBell; Blk $s 4 16 $pBell
Blk $s 5 20 $pEnd
Save-Song $s "WRLDTHEM.WMM"

# ======================================================================= 2. Minuet in G (J. S. Bach / C. Petzold, public domain)
$s = New-Song "Minuet in G (Bach)" 116 3
$hp = Add-Chan $s "Harpsichord" 0 6 0 105 70 67
$bs = Add-Chan $s "Bass" 0 6 0 90 50 43
$s.Tracks[0] = "Harpsichord"
$p1 = Add-Pat $s "Bars 1-4" 4; $p2 = Add-Pat $s "Bars 5-8" 4; $p3 = Add-Pat $s "Bars 9-12" 4; $p4 = Add-Pat $s "Bars 13-16" 4
$q = 4; $e = 2; $h = 12
$A = "D5:4 G4:2 A4:2 B4:2 C5:2  D5:4 G4:4 G4:4  E5:4 C5:2 D5:2 E5:2 F#5:2  G5:4 G4:4 G4:4"
Line $s $p1 $hp 0 $A 100
Line $s $p2 $hp 0 "C5:4 D5:2 C5:2 B4:2 A4:2  B4:4 C5:2 B4:2 A4:2 G4:2  F#4:4 G4:2 A4:2 B4:2 G4:2  A4:12" 100
Line $s $p3 $hp 0 $A 105
Line $s $p4 $hp 0 "C5:4 D5:2 C5:2 B4:2 A4:2  B4:4 C5:2 B4:2 A4:2 G4:2  A4:4 B4:2 A4:2 G4:2 F#4:2  G4:12" 100
Line $s $p1 $bs 0 "G3:8 A3:4  B3:12  C4:12  B3:12" 85
Line $s $p2 $bs 0 "A3:12  G3:12  D4:4 B3:4 G3:4  D4:4 D3:4 C4:4" 85
Line $s $p3 $bs 0 "B3:8 A3:4  G3:4 B3:4 G3:4  C4:12  B3:4 C4:2 B3:2 A3:2 G3:2" 85
Line $s $p4 $bs 0 "A3:8 F#3:4  G3:8 B3:4  C4:4 D4:4 D3:4  G3:8 G2:4" 85
Blk $s 0 0 $p1; Blk $s 0 4 $p2; Blk $s 0 8 $p3; Blk $s 0 12 $p4
Blk $s 1 0 $p1; Blk $s 1 4 $p2; Blk $s 1 8 $p3; Blk $s 1 12 $p4
$s.Blocks.Clear()
Blk $s 0 0 $p1; Blk $s 0 4 $p2; Blk $s 0 8 $p3; Blk $s 0 12 $p4
Save-Song $s "MINUET.WMM"

# ======================================================================= 3. Pixel Quest (all custom FM sounds - chiptune)
$s = New-Song "Pixel Quest" 140 4
$sq = Add-Sound $s "Square Lead"; $ch = Add-Sound $s "Chip Lead"; $fb = Add-Sound $s "FM Bass"
$sk = Add-Sound $s "Kick Drum"; $ss = Add-Sound $s "Snare Drum"; $sh = Add-Sound $s "Closed Hat"; $sz = Add-Sound $s "Zap"
$cKick = Add-Chan $s "FM Kick" 2 0 $sk 110 64 36
$cSnare = Add-Chan $s "FM Snare" 2 0 $ss 100 64 60
$cHat = Add-Chan $s "FM Hat" 2 0 $sh 70 64 96
$cBass = Add-Chan $s "FM Bass" 2 0 $fb 105 64 36
$cArp = Add-Chan $s "Arpeggio" 2 0 $ch 80 64 72
$cLead = Add-Chan $s "Square Lead" 2 0 $sq 100 64 72
$cZap = Add-Chan $s "Zap FX" 2 0 $sz 90 64 84
$s.Tracks[0] = "Drums"; $s.Tracks[1] = "Bass"; $s.Tracks[2] = "Arp"; $s.Tracks[3] = "Lead"; $s.Tracks[4] = "FX"
$pD = Add-Pat $s "Chip Beat" 4; $pB = Add-Pat $s "Chip Bass" 4; $pA = Add-Pat $s "Arpeggios" 4
$pL1 = Add-Pat $s "Quest Theme" 4; $pL2 = Add-Pat $s "Boss Theme" 4; $pZ = Add-Pat $s "Power Up" 1
for ($b = 0; $b -lt 4; $b++) {
    $o = $b * 16
    foreach ($i in 0, 6, 8) { N $s $pD $cKick ($o + $i) 1 36 110 }
    foreach ($i in 4, 12) { N $s $pD $cSnare ($o + $i) 1 60 105 }
    for ($i = 0; $i -lt 16; $i++) { if ($i % 2 -eq 0 -or $b -eq 3) { N $s $pD $cHat ($o + $i) 0.5 96 (60 + 20 * ($i % 4 -eq 0)) } }
}
$prog = @(@("C3", "E4", "G4", "C5"), @("A2", "C4", "E4", "A4"), @("F2", "A3", "C4", "F4"), @("G2", "B3", "D4", "G4"))
for ($b = 0; $b -lt 4; $b++) {
    $r = K $prog[$b][0]
    foreach ($i in 0, 4, 8, 10, 12) { N $s $pB $cBass ($b * 16 + $i) 1.5 $(if ($i -eq 10) { $r + 12 } else { $r }) 100 }
    for ($i = 0; $i -lt 16; $i++) { N $s $pA $cArp ($b * 16 + $i) 0.75 (K $prog[$b][1 + ($i % 3)]) (65 + 15 * ($i % 4 -eq 0)) }
}
Line $s $pL1 $cLead 0 "C5:2 E5:2 G5:4 E5:2 G5:2 C6:4  A5:4 G5:2 E5:4 r:2 C5:4  F5:2 A5:2 C6:4 A5:2 F5:2 A5:4  G5:6 F5:2 E5:4 D5:4" 100
Line $s $pL2 $cLead 0 "C6:1 B5:1 C6:2 G5:2 E5:2 C5:4 r:4  A5:1 G5:1 A5:2 E5:2 C5:2 A4:8  F5:2 G5:2 A5:2 C6:2 A5:4 F5:4  G5:2 A5:2 B5:2 D6:2 G6:8" 105
Line $s $pZ $cZap 0 "C5:1 E5:1 G5:1 C6:1 E6:1 G6:1 C7:2" 100
Blk $s 2 0 $pA; Blk $s 0 4 $pD; Blk $s 1 4 $pB; Blk $s 2 4 $pA; Blk $s 3 4 $pL1
Blk $s 0 8 $pD; Blk $s 1 8 $pB; Blk $s 2 8 $pA; Blk $s 3 8 $pL2
Blk $s 0 12 $pD; Blk $s 1 12 $pB; Blk $s 2 12 $pA; Blk $s 3 12 $pL1; Blk $s 4 16 $pZ
Save-Song $s "PIXQUEST.WMM"

# ======================================================================= 4. 486 Groove (techno)
$s = New-Song "486 Groove" 128 4
$sa = Add-Sound $s "Acid Bass"
$k = Add-Chan $s "Kick" 1 0 0 120 64 36
$cl = Add-Chan $s "Clap" 1 0 0 100 64 39
$ch2 = Add-Chan $s "Closed Hat" 1 0 0 75 80 42
$oh = Add-Chan $s "Open Hat" 1 0 0 85 50 46
$ac = Add-Chan $s "Acid Bass" 2 0 $sa 110 64 33
$st = Add-Chan $s "Stab" 0 81 0 85 64 57
$cr = Add-Chan $s "Crash" 1 0 0 90 64 49
$s.Tracks[0] = "Kick"; $s.Tracks[1] = "Hats"; $s.Tracks[2] = "Clap"; $s.Tracks[3] = "Acid"; $s.Tracks[4] = "Stabs"; $s.Tracks[5] = "Crash"
$pK = Add-Pat $s "Four to Floor" 1; $pH = Add-Pat $s "Hats" 1; $pC = Add-Pat $s "Clap" 1
$pA1 = Add-Pat $s "Acid 1" 1; $pA2 = Add-Pat $s "Acid 2" 1; $pS = Add-Pat $s "Stabs" 2; $pX = Add-Pat $s "Crash" 1
foreach ($i in 0, 4, 8, 12) { N $s $pK $k $i 1 36 120 }
for ($i = 0; $i -lt 16; $i++) { if ($i % 4 -eq 2) { N $s $pH $oh $i 1 46 90 } else { N $s $pH $ch2 $i 0.5 42 (55 + 20 * ($i % 2 -eq 0)) } }
N $s $pC $cl 4 1 39 100; N $s $pC $cl 12 1 39 105
$acid1 = @(33, 33, 45, 33, 36, 33, 43, 33, 33, 45, 33, 40, 33, 38, 45, 36)
$acid2 = @(33, 45, 33, 48, 33, 45, 31, 43, 29, 41, 29, 41, 31, 43, 36, 48)
for ($i = 0; $i -lt 16; $i++) {
    N $s $pA1 $ac $i 0.75 $acid1[$i] (80 + 35 * ($i % 4 -eq 0) + 10 * ($acid1[$i] -gt 40))
    N $s $pA2 $ac $i 0.75 $acid2[$i] (85 + 30 * ($i % 3 -eq 0))
}
foreach ($c in @(@(0, "A3", "C4", "E4"), @(6, "A3", "C4", "E4"), @(12, "G3", "B3", "D4"), @(16, "F3", "A3", "C4"), @(22, "F3", "A3", "C4"), @(28, "G3", "B3", "D4"))) {
    for ($j = 1; $j -le 3; $j++) { N $s $pS $st $c[0] 1.5 (K $c[$j]) 95 }
}
N $s $pX $cr 0 8 49 110
for ($b = 0; $b -lt 32; $b++) {
    if ($b -lt 30) { Blk $s 0 $b $pK }
    if ($b -ge 4 -and $b -lt 30) { Blk $s 1 $b $pH }
    if ($b -ge 8 -and $b -lt 30) { Blk $s 2 $b $pC }
    if ($b -ge 8 -and $b -lt 30) { Blk $s 3 $b $(if (($b / 4) % 2 -lt 1) { $pA1 } else { $pA2 }) }
    if ($b -ge 16 -and $b -lt 30 -and $b % 2 -eq 0) { Blk $s 4 $b $pS }
}
Blk $s 5 4 $pX; Blk $s 5 8 $pX; Blk $s 5 16 $pX; Blk $s 5 30 $pX
Save-Song $s "486GROOV.WMM"

# ======================================================================= 5. Ode to Joy (L. v. Beethoven, public domain)
$s = New-Song "Ode to Joy (Beethoven)" 100 4
$pn = Add-Chan $s "Piano" 0 0 0 105 64 64
$sr = Add-Chan $s "Strings" 0 48 0 70 64 52
$bb = Add-Chan $s "Bass" 0 32 0 90 64 36
$s.Tracks[0] = "Melody"; $s.Tracks[1] = "Strings"; $s.Tracks[2] = "Bass"
$m1 = Add-Pat $s "Theme 1" 4; $m2 = Add-Pat $s "Theme 2" 4; $m3 = Add-Pat $s "Bridge" 4
Line $s $m1 $pn 0 "E4:4 E4:4 F4:4 G4:4  G4:4 F4:4 E4:4 D4:4  C4:4 C4:4 D4:4 E4:4  E4:6 D4:2 D4:8" 100
Line $s $m2 $pn 0 "E4:4 E4:4 F4:4 G4:4  G4:4 F4:4 E4:4 D4:4  C4:4 C4:4 D4:4 E4:4  D4:6 C4:2 C4:8" 100
Line $s $m3 $pn 0 "D4:4 D4:4 E4:4 C4:4  D4:4 E4:2 F4:2 E4:4 C4:4  D4:4 E4:2 F4:2 E4:4 D4:4  C4:4 D4:4 G3:8" 100
foreach ($set in @(@($m1, @(@("C3", "E3", "G3"), @("G2", "B2", "D3"), @("C3", "E3", "G3"), @("G2", "B2", "D3"))),
                   @($m2, @(@("C3", "E3", "G3"), @("G2", "B2", "D3"), @("C3", "E3", "G3"), @("G2", "D3", "C3"))),
                   @($m3, @(@("G2", "B2", "D3"), @("C3", "E3", "G3"), @("G2", "B2", "D3"), @("C3", "E3", "G3"))))) {
    for ($b = 0; $b -lt 4; $b++) {
        foreach ($n in $set[1][$b]) { N $s $set[0] $sr ($b * 16) 15.5 ((K $n) + 12) 70 }
        N $s $set[0] $bb ($b * 16) 7.5 ((K $set[1][$b][0]) - 12) 90
        N $s $set[0] $bb ($b * 16 + 8) 7.5 ((K $set[1][$b][0]) - 12) 80
    }
}
Blk $s 0 0 $m1; Blk $s 0 4 $m2; Blk $s 0 8 $m3; Blk $s 0 12 $m2
Save-Song $s "ODETOJOY.WMM"
