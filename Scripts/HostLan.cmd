@echo off
setlocal EnableExtensions DisableDelayedExpansion
set "PROJECT=%~dp0..\CityGames.uproject"
if not exist "%PROJECT%" (
    echo Missing CityGames.uproject in repository root. 1>&2
    exit /b 1
)

set "PORT=%~1"
if not defined PORT set "PORT=7777"
for /f "delims=0123456789" %%C in ("%PORT%") do (
    echo Invalid port "%PORT%". Expected an integer between 1 and 65535. 1>&2
    exit /b 1
)
if %PORT% LSS 1 (
    echo Invalid port "%PORT%". Expected an integer between 1 and 65535. 1>&2
    exit /b 1
)
if %PORT% GTR 65535 (
    echo Invalid port "%PORT%". Expected an integer between 1 and 65535. 1>&2
    exit /b 1
)

set "UE_ROOT=%~2"
if not defined UE_ROOT set "UE_ROOT=%UE_5_6_ROOT%"
if not defined UE_ROOT (
    for /f "tokens=2,*" %%A in ('reg query "HKLM\SOFTWARE\EpicGames\Unreal Engine\5.6" /v InstalledDirectory 2^>nul') do (
        if /i "%%A"=="REG_SZ" set "UE_ROOT=%%B"
    )
)
if not defined UE_ROOT set "UE_ROOT=%ProgramFiles%\Epic Games\UE_5.6"

set "EDITOR=%UE_ROOT%\Engine\Binaries\Win64\UnrealEditor.exe"
if not exist "%EDITOR%" (
    echo UE 5.6.1 UnrealEditor.exe not found at "%EDITOR%". Supply UE_5.6 path as 2nd argument. 1>&2
    exit /b 2
)

for %%P in ("%PROJECT%") do set "PROJECT=%%~fP"
echo ==========================================================
echo CityGames LAN HOST baslatiliyor (Port: %PORT%)
echo Yerel IPv4 adresleriniz:
for /f "tokens=2 delims=:" %%I in ('ipconfig ^| findstr /i "IPv4"') do echo   %%I
echo.
echo Oyun ici konsol komutlari (~ tusu):
echo   CityStartMatch 500 40       (Lobi oyununu baslat)
echo   CityRoll                    (Zar at)
echo   CityBuy                     (Mulk satin al)
echo   CityPass                    (Satin almadan gec)
echo   CityExportLog host.txt      (Saved\CityGamesLogs\host.txt)
echo ==========================================================

start "" "%EDITOR%" "%PROJECT%" "/Game/Maps/CityBoardMap?listen?Name=LanHost" -game -windowed -ResX=1280 -ResY=720 -port=%PORT% -log
exit /b 0
