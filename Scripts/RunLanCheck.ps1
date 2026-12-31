# Run the existing three-turn CU10 scenario in a packaged Development build.
[CmdletBinding()]
param(
    [Parameter(Mandatory)]
    [ValidateSet('host', 'client')]
    [string]$Role,

    [Parameter(Mandatory)]
    [string]$GameExe,

    [string]$ServerAddress,

    [ValidateRange(1, 65535)]
    [int]$Port = 7777,

    [switch]$Preview
)

$ErrorActionPreference = 'Stop'
$Role = $Role.ToLowerInvariant()
if ($Role -eq 'client') {
    $address = $null
    if ($ServerAddress -notmatch '^\d{1,3}(\.\d{1,3}){3}$' -or
        ![System.Net.IPAddress]::TryParse($ServerAddress, [ref]$address) -or
        $address.ToString() -ne $ServerAddress) {
        throw 'Supply the IPv4 address of the host with -ServerAddress.'
    }
    $target = "$ServerAddress" + ":$Port" + '?Name=LanClient'
} else {
    if ($ServerAddress) { throw 'Only the client should specify -ServerAddress.' }
    $target = '/Game/Maps/CityBoardMap?listen?Name=LanHost'
}

$exe = [IO.Path]::GetFullPath($ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($GameExe))
if ([IO.Path]::GetFileName($exe) -ne 'CityGames.exe') {
    throw 'Select CityGames.exe from the extracted Win64 Development package.'
}

$folder = Join-Path $PSScriptRoot '..\Saved\CityGamesLogs'
$stamp = Get-Date -Format 'yyyyMMdd-HHmmss-fff'
$report = [IO.Path]::GetFullPath((Join-Path $folder "$Role-$stamp.txt"))
$gameArgs = @($target, '-dx11', '-windowed', '-ResX=1280', '-ResY=720',
              "-CityLanAutoRole=$Role", ('-CityLanLogOut="' + $report + '"'))
if ($Role -eq 'host') { $gameArgs += "-port=$Port" }

if ($Preview) {
    return $gameArgs
}
if (!(Test-Path -LiteralPath $exe -PathType Leaf)) { throw "Missing game executable: $exe" }
[IO.Directory]::CreateDirectory($folder) | Out-Null
if (Test-Path -LiteralPath $report) { throw "Report already exists: $report" }

$process = Start-Process -FilePath $exe -ArgumentList $gameArgs -WorkingDirectory (Split-Path -Parent $exe) -Wait -PassThru
if ($process.ExitCode -ne 0) { throw "CityGames exited with code $($process.ExitCode)." }
if (!(Test-Path -LiteralPath $report -PathType Leaf)) { throw "No CU10 report written: $report" }
$lines = Get-Content -LiteralPath $report -Encoding UTF8
$turns = @($lines | Where-Object { $_ -match '^Tur \d+ \|' })
if ($turns.Count -ne 3 -or $lines[1] -notmatch 'Tur: 3/40 \|') {
    throw "Incomplete LAN scenario. Inspect $report"
}
Write-Output "CU10 report saved. Compare both machines' reports: $report"
