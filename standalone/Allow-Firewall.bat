@echo off
REM ==========================================================
REM  Lets Yuri AirPlay through Windows Firewall.
REM  Right-click -> "Run as administrator".
REM
REM  Removes any "Block" rules Windows created when the firewall
REM  prompt was dismissed, then allows the program on Private and
REM  Domain networks (not Public ones).
REM ==========================================================
setlocal
chcp 65001 >nul
set "AP_EXE=%~dp0YuriAirPlay.exe"

net session >nul 2>&1
if errorlevel 1 (
    echo Please right-click this file and choose "Run as administrator".
    echo กรุณาคลิกขวาที่ไฟล์นี้ แล้วเลือก "Run as administrator"
    pause
    exit /b 1
)

if not exist "%AP_EXE%" (
    echo YuriAirPlay.exe was not found next to this script.
    pause
    exit /b 1
)

powershell -NoProfile -Command "Get-NetFirewallApplicationFilter -Program $env:AP_EXE -ErrorAction SilentlyContinue | Get-NetFirewallRule | Remove-NetFirewallRule"
netsh advfirewall firewall add rule name="Yuri AirPlay" dir=in action=allow program="%AP_EXE%" enable=yes profile=private,domain >nul
if errorlevel 1 (
    echo Failed to add the firewall rule.
    pause
    exit /b 1
)

echo.
echo Done: Yuri AirPlay is allowed on private networks.
echo เรียบร้อย: อนุญาต Yuri AirPlay ผ่านไฟร์วอลล์แล้ว
echo.
echo If your Wi-Fi is set to "Public network", switch it to "Private" in
echo Windows Settings ^> Network ^& internet ^> Wi-Fi ^> (your network).
pause
