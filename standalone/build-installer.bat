@echo off
REM Builds the program (build.bat), then the installer
REM dist\YuriAirPlay-Setup-<version>.exe with Inno Setup 6.
setlocal
cd /d "%~dp0"

call "%~dp0build.bat" || exit /b 1

set "ISCC=%ProgramFiles(x86)%\Inno Setup 6\ISCC.exe"
if not exist "%ISCC%" set "ISCC=%LOCALAPPDATA%\Programs\Inno Setup 6\ISCC.exe"
if not exist "%ISCC%" (
    echo Inno Setup 6 was not found. Install it with:
    echo   winget install JRSoftware.InnoSetup
    exit /b 1
)

REM Version comes from CMakeLists.txt: project(... VERSION x.y.z ...)
for /f "tokens=3" %%v in ('findstr /r /c:"^project(airplay-receiver VERSION" CMakeLists.txt') do set "APP_VERSION=%%v"
if not defined APP_VERSION set "APP_VERSION=1.0.0"

"%ISCC%" /Q "/DAppVersion=%APP_VERSION%" installer\YuriAirPlay.iss || exit /b 1

REM Release files with fixed names, and update.txt for in-app updates
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0tools\make-release.ps1" -Version %APP_VERSION% || exit /b 1
echo.
echo Done: %~dp0dist\YuriAirPlay-Setup-%APP_VERSION%.exe
