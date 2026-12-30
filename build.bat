@echo off
rem Makes build\amd_fidelityfx_dx12.dll. Needs Visual Studio with the C++ tools and a Windows SDK, Python 3, and NVIDIA's Streamline SDK (see README.md).
setlocal
set VSWHERE="%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist %VSWHERE% echo Visual Studio was not found.& exit /b 1
for /f "usebackq delims=" %%i in (`%VSWHERE% -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set VS=%%i
if not defined VS echo Visual Studio has no C++ tools.& exit /b 1
call "%VS%\VC\Auxiliary\Build\vcvars64.bat" >nul 2>nul || exit /b 1
cd /d "%~dp0"
python tools\build.py || exit /b 1
