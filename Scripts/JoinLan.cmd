@echo off
setlocal EnableExtensions DisableDelayedExpansion
set "PROJECT=%~dp0..\CityGames.uproject"
if not exist "%PROJECT%" (
    echo Missing CityGames.uproject in repository root. 1>&2
    exit /b 1
)

set "HOST_IP=%~1"
if not defined HOST_IP (
    echo Kullanim: Scripts\JoinLan.cmd ^<HostIP^> [Port] [UE_5.6_Klasoru] 1>&2
    exit /b 1
)

set "PORT=%~2"
if not defined PORT set "PORT=7777"

powershell -NoProfile -NonInteractive -Command "if ($env:HOST_IP -notmatch '^[A-Za-z0-9][A-Za-z0-9.-]*$') { exit 1 }"
if errorlevel 1 (
    echo Invalid host address. Expected a hostname or IPv4 address using only A-Z, 0-9, '.', or '-'. 1>&2
    exit /b 1
)
powershell -NoProfile -NonInteractive -Command "if ($env:PORT -notmatch '^[1-9][0-9]{0,4}$' -or [int]$env:PORT -gt 65535) { exit 1 }"
if errorlevel 1 (
    echo Invalid port. Expected an integer between 1 and 65535 without leading zeros. 1>&2
    exit /b 1
)

set "UE_ROOT=%~3"
if not defined UE_ROOT set "UE_ROOT=%UE_5_6_ROOT%"
if not defined UE_ROOT (
    for /f "tokens=2,*" %%A in ('reg query "HKLM\SOFTWARE\EpicGames\Unreal Engine\5.6" /v InstalledDirectory 2^>nul') do (
        if /i "%%A"=="REG_SZ" set "UE_ROOT=%%B"
    )
)
if not defined UE_ROOT set "UE_ROOT=%ProgramFiles%\Epic Games\UE_5.6"

set "EDITOR=%UE_ROOT%\Engine\Binaries\Win64\UnrealEditor.exe"
if not exist "%EDITOR%" (
    echo UE 5.6.1 UnrealEditor.exe not found at "%EDITOR%". Supply UE_5.6 path as 3rd argument. 1>&2
    exit /b 2
)

for %%P in ("%PROJECT%") do set "PROJECT=%%~fP"
echo ==========================================================
echo CityGames LAN CLIENT baglaniyor: %HOST_IP%:%PORT%
echo.
echo Oyun ici konsol komutlari (~ tusu):
echo   CityRoll                    (Zar at)
echo   CityBuy                     (Mulk satin al)
echo   CityPass                    (Satin almadan gec)
echo   CityExportLog client.txt    (Saved\CityGamesLogs\client.txt)
echo ==========================================================

start "" "%EDITOR%" "%PROJECT%" "%HOST_IP%:%PORT%?Name=LanClient" -game -windowed -ResX=1280 -ResY=720 -log
exit /b 0
