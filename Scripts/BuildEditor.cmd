@echo off
setlocal EnableExtensions DisableDelayedExpansion
set "PROJECT=%~dp0..\CityGames.uproject"
if not exist "%PROJECT%" (
    echo Missing CityGames.uproject in repository root. 1>&2
    exit /b 1
)

set "OPEN_EDITOR="
if /i "%~1"=="--open" (
    set "OPEN_EDITOR=1"
    shift
)
rem Use the folder argument, environment, Launcher registry or default installation path.
set "UE_ROOT=%~1"
if not defined UE_ROOT set "UE_ROOT=%UE_5_6_ROOT%"
if not defined UE_ROOT (
    for /f "tokens=2,*" %%A in ('reg query "HKLM\SOFTWARE\EpicGames\Unreal Engine\5.6" /v InstalledDirectory 2^>nul') do (
        if /i "%%A"=="REG_SZ" set "UE_ROOT=%%B"
    )
)
if not defined UE_ROOT set "UE_ROOT=%ProgramFiles%\Epic Games\UE_5.6"

set "BUILD=%UE_ROOT%\Engine\Build\BatchFiles\Build.bat"
set "EDITOR=%UE_ROOT%\Engine\Binaries\Win64\UnrealEditor.exe"
set "VERSION_FILE=%UE_ROOT%\Engine\Build\Build.version"
if not exist "%VERSION_FILE%" (
    echo UE 5.6.1 not found at "%UE_ROOT%". Install it or supply the UE_5.6 folder. 1>&2
    exit /b 2
)

rem Epic's Build.version contains one property per line.
set "MAJOR="
set "MINOR="
set "PATCH="
for /f "usebackq tokens=1,2 delims=:,	 " %%A in ("%VERSION_FILE%") do (
    if /i "%%~A"=="MajorVersion" set "MAJOR=%%B"
    if /i "%%~A"=="MinorVersion" set "MINOR=%%B"
    if /i "%%~A"=="PatchVersion" set "PATCH=%%B"
)
if not "%MAJOR%.%MINOR%.%PATCH%"=="5.6.1" (
    echo Expected UE 5.6.1, found %MAJOR%.%MINOR%.%PATCH%. Check "%VERSION_FILE%". 1>&2
    exit /b 3
)
if not exist "%BUILD%" goto incomplete
if not exist "%EDITOR%" goto incomplete

for %%P in ("%PROJECT%") do set "PROJECT=%%~fP"
call "%BUILD%" CityGamesEditor Win64 Development -Project="%PROJECT%" -WaitMutex
if not "%errorlevel%"=="0" exit /b %errorlevel%
if defined OPEN_EDITOR start "" "%EDITOR%" "%PROJECT%"
exit /b 0

:incomplete
echo Missing Build.bat or UnrealEditor.exe. Verify UE 5.6.1 in Epic Games Launcher. 1>&2
exit /b 4
