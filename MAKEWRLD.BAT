@echo off
echo Building WRLDi486 with Turbo C 2.01 ...
D:
cd \BUILD\DOSMAKE
D:\TC\TCC -c -ml -1 -O -Z -d -w-pia -ID:\TC\INCLUDE;D:\SRC D:\SRC\AUDIO.C
if errorlevel 1 goto fail
D:\TC\TCC -c -ml -1 -O -Z -d -w-pia -ID:\TC\INCLUDE;D:\SRC D:\SRC\CALENDAR.C
if errorlevel 1 goto fail
D:\TC\TCC -c -ml -1 -O -Z -d -w-pia -ID:\TC\INCLUDE;D:\SRC D:\SRC\CHARMAP.C
if errorlevel 1 goto fail
D:\TC\TCC -c -ml -1 -O -Z -d -w-pia -ID:\TC\INCLUDE;D:\SRC D:\SRC\CLOCK.C
if errorlevel 1 goto fail
D:\TC\TCC -c -ml -1 -O -Z -d -w-pia -ID:\TC\INCLUDE;D:\SRC D:\SRC\CONTROL.C
if errorlevel 1 goto fail
D:\TC\TCC -c -ml -1 -O -Z -d -w-pia -ID:\TC\INCLUDE;D:\SRC D:\SRC\CTRL.C
if errorlevel 1 goto fail
D:\TC\TCC -c -ml -1 -O -Z -d -w-pia -ID:\TC\INCLUDE;D:\SRC D:\SRC\DIALOG.C
if errorlevel 1 goto fail
D:\TC\TCC -c -ml -1 -O -Z -d -w-pia -ID:\TC\INCLUDE;D:\SRC D:\SRC\FONT.C
if errorlevel 1 goto fail
D:\TC\TCC -c -ml -1 -O -Z -d -w-pia -ID:\TC\INCLUDE;D:\SRC D:\SRC\GFX.C
if errorlevel 1 goto fail
D:\TC\TCC -c -ml -1 -O -Z -d -w-pia -ID:\TC\INCLUDE;D:\SRC D:\SRC\HANGMAN.C
if errorlevel 1 goto fail
D:\TC\TCC -c -ml -1 -O -Z -d -w-pia -ID:\TC\INCLUDE;D:\SRC D:\SRC\IMAGE.C
if errorlevel 1 goto fail
D:\TC\TCC -c -ml -1 -O -Z -d -w-pia -ID:\TC\INCLUDE;D:\SRC D:\SRC\INI.C
if errorlevel 1 goto fail
D:\TC\TCC -c -ml -1 -O -Z -d -w-pia -ID:\TC\INCLUDE;D:\SRC D:\SRC\INPUT.C
if errorlevel 1 goto fail
D:\TC\TCC -c -ml -1 -O -Z -d -w-pia -ID:\TC\INCLUDE;D:\SRC D:\SRC\MAIN.C
if errorlevel 1 goto fail
D:\TC\TCC -c -ml -1 -O -Z -d -w-pia -ID:\TC\INCLUDE;D:\SRC D:\SRC\MENU.C
if errorlevel 1 goto fail
D:\TC\TCC -c -ml -1 -O -Z -d -w-pia -ID:\TC\INCLUDE;D:\SRC D:\SRC\MPLAYER.C
if errorlevel 1 goto fail
D:\TC\TCC -c -ml -1 -O -Z -d -w-pia -ID:\TC\INCLUDE;D:\SRC D:\SRC\MUSDLG.C
if errorlevel 1 goto fail
D:\TC\TCC -c -ml -1 -O -Z -d -w-pia -ID:\TC\INCLUDE;D:\SRC D:\SRC\MUSIC.C
if errorlevel 1 goto fail
D:\TC\TCC -c -ml -1 -O -Z -d -w-pia -ID:\TC\INCLUDE;D:\SRC D:\SRC\MUSUI.C
if errorlevel 1 goto fail
D:\TC\TCC -c -ml -1 -O -Z -d -w-pia -ID:\TC\INCLUDE;D:\SRC D:\SRC\NOTEPAD.C
if errorlevel 1 goto fail
D:\TC\TCC -c -ml -1 -O -Z -d -w-pia -ID:\TC\INCLUDE;D:\SRC D:\SRC\PAINT.C
if errorlevel 1 goto fail
D:\TC\TCC -c -ml -1 -O -Z -d -w-pia -ID:\TC\INCLUDE;D:\SRC D:\SRC\PAINT2.C
if errorlevel 1 goto fail
D:\TC\TCC -c -ml -1 -O -Z -d -w-pia -ID:\TC\INCLUDE;D:\SRC D:\SRC\PROGMAN.C
if errorlevel 1 goto fail
D:\TC\TCC -c -ml -1 -O -Z -d -w-pia -ID:\TC\INCLUDE;D:\SRC D:\SRC\REVERSI.C
if errorlevel 1 goto fail
D:\TC\TCC -c -ml -1 -O -Z -d -w-pia -ID:\TC\INCLUDE;D:\SRC D:\SRC\SNDREC.C
if errorlevel 1 goto fail
D:\TC\TCC -c -ml -1 -O -Z -d -w-pia -ID:\TC\INCLUDE;D:\SRC D:\SRC\SOL.C
if errorlevel 1 goto fail
D:\TC\TCC -c -ml -1 -O -Z -d -w-pia -ID:\TC\INCLUDE;D:\SRC D:\SRC\SOL2.C
if errorlevel 1 goto fail
D:\TC\TCC -c -ml -1 -O -Z -d -w-pia -ID:\TC\INCLUDE;D:\SRC D:\SRC\SOUND.C
if errorlevel 1 goto fail
D:\TC\TCC -c -ml -1 -O -Z -d -w-pia -ID:\TC\INCLUDE;D:\SRC D:\SRC\SYSINFO.C
if errorlevel 1 goto fail
D:\TC\TCC -c -ml -1 -O -Z -d -w-pia -ID:\TC\INCLUDE;D:\SRC D:\SRC\UTIL.C
if errorlevel 1 goto fail
D:\TC\TCC -c -ml -1 -O -Z -d -w-pia -ID:\TC\INCLUDE;D:\SRC D:\SRC\WINFILE.C
if errorlevel 1 goto fail
D:\TC\TCC -c -ml -1 -O -Z -d -w-pia -ID:\TC\INCLUDE;D:\SRC D:\SRC\WINFILE2.C
if errorlevel 1 goto fail
D:\TC\TCC -c -ml -1 -O -Z -d -w-pia -ID:\TC\INCLUDE;D:\SRC D:\SRC\WINMINE.C
if errorlevel 1 goto fail
D:\TC\TCC -c -ml -1 -O -Z -d -w-pia -ID:\TC\INCLUDE;D:\SRC D:\SRC\WM.C
if errorlevel 1 goto fail
D:\TC\TLINK /c /x @LINK.RSP
if errorlevel 1 goto fail
echo Done. Type C:\WRLD to start the new build.
goto end
:fail
echo Build failed.
:end
