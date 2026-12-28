@echo off
rem Double-click me. Everything happens in Tools\setup_windows.ps1.
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0Tools\setup_windows.ps1" %*
pause
