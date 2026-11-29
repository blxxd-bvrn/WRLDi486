@echo off
rem Rebuilds WRLDi486 (Turbo C 2.01 inside a hidden DOSBox-X). Options: -Target wrld|wolf|stub  -Clean
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0tools\build.ps1" %*
