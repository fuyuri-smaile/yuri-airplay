@echo off
REM ==========================================================
REM  Yuri AirPlay (standalone) - build script
REM
REM  Needs: Visual Studio 2022 (or Build Tools) with the
REM         "Desktop development with C++" workload, and Git for
REM         Windows (for Git Bash + curl used by fetch-deps.sh).
REM  Output: standalone\dist\YuriAirPlay\YuriAirPlay.exe
REM ==========================================================
setlocal
cd /d "%~dp0"

set "GITBASH=%ProgramFiles%\Git\bin\bash.exe"
if not exist "%GITBASH%" set "GITBASH=bash"
echo [1/4] Fetching dependencies...
"%GITBASH%" ./fetch-deps.sh || goto :fail

set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
for /f "usebackq tokens=*" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSDIR=%%i"
if not defined VSDIR (
    echo Visual Studio C++ build tools were not found.
    goto :fail
)
call "%VSDIR%\VC\Auxiliary\Build\vcvars64.bat" >nul || goto :fail

echo [2/4] Configuring...
REM Discord Rich Presence: defaults are in CMakeLists.txt; override with
REM DISCORD_CLIENT_ID / DISCORD_BUTTON_URL (see docs\DISCORD.md)
set "DISCORD_ARGS="
if defined DISCORD_CLIENT_ID set "DISCORD_ARGS=%DISCORD_ARGS% -DDISCORD_CLIENT_ID=%DISCORD_CLIENT_ID%"
if defined DISCORD_BUTTON_URL set "DISCORD_ARGS=%DISCORD_ARGS% -DDISCORD_BUTTON_URL=%DISCORD_BUTTON_URL%"
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release %DISCORD_ARGS% || goto :fail
echo [3/4] Compiling...
cmake --build build || goto :fail
echo [4/4] Collecting the program folder...
if exist dist\YuriAirPlay rmdir /s /q dist\YuriAirPlay
cmake --install build --prefix dist\YuriAirPlay || goto :fail

echo.
echo Done: %~dp0dist\YuriAirPlay\YuriAirPlay.exe
exit /b 0

:fail
echo.
echo Build failed.
exit /b 1
