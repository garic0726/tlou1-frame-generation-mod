@echo off
rem Puts the Frame Generation Mod into the game. NVIDIA's zip may be dropped on this file.
if not exist "%~dp0install.ps1" echo Unpack the whole zip into a folder first, then start this file there.& pause & exit /b 1
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0install.ps1" install -Nvidia "%~1"
set result=%errorlevel%
if not defined QUIET pause
exit /b %result%
