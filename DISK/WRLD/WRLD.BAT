@echo off
set WRLDBAT=1
C:
cd \WRLD
WRLD.EXE %1 %2 %3
:check
if errorlevel 2 goto runapp
goto done
:runapp
call C:\WRLD\RUNAPP.BAT
C:
cd \WRLD
WRLD.EXE /RESUME %WRLDSCR%
goto check
:done
set WRLDBAT=
