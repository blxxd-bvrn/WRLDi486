@echo off
rem Starts WRLDi486 in DOSBox-X (C: = DISK, D: = this folder)
cd /d "%~dp0"
start "" "tools\dosbox-x\dosbox-x.exe" -conf "tools\run.conf" -nolog
