@echo off
rem Takes the Frame Generation Mod out of the game again; it has its own files back.
if not exist "%~dp0install.ps1" echo Unpack the whole zip into a folder first, then start this file there.& pause & exit /b 1
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0install.ps1" remove
set result=%errorlevel%
if not defined QUIET pause
exit /b %result%
