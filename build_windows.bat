@echo off
REM ===== PitchLock RT - build VST3 + setup.exe on Windows =====
REM Requirements: Visual Studio 2022 (Desktop development with C++), CMake, Git, Inno Setup 6
setlocal
cd /d "%~dp0"

where cmake >nul 2>nul || (echo [ERROR] CMake not found. Install from https://cmake.org/download & exit /b 1)
where git   >nul 2>nul || (echo [ERROR] Git not found. Install from https://git-scm.com & exit /b 1)

cmake -B build -G "Visual Studio 17 2022" -A x64 || exit /b 1
cmake --build build --config Release --parallel || exit /b 1

set ISCC="%ProgramFiles(x86)%\Inno Setup 6\ISCC.exe"
if not exist %ISCC% set ISCC="%ProgramFiles%\Inno Setup 6\ISCC.exe"
if not exist %ISCC% (echo [ERROR] Inno Setup 6 not found. Install from https://jrsoftware.org/isdl.php & exit /b 1)

%ISCC% installer\installer.iss || exit /b 1
echo.
echo DONE: dist\PitchLockRT_Setup_1.0.0.exe
pause
