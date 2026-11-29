@echo off
rem Starts WRLDi486 at the speed of a real 486DX2/66
cd /d "%~dp0"
start "" "tools\dosbox-x\dosbox-x.exe" -conf "tools\run486.conf" -nolog
