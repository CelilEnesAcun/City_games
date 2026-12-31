# Launch two copies of the Win64 Development binary on this PC only.
[CmdletBinding()]
param(
    [Parameter(Mandatory)]
    [string]$GameExe,
    [ValidateRange(1, 65535)]
    [int]$Port = 17883
)

$ErrorActionPreference = 'Stop'
$exe = Get-Item -LiteralPath $GameExe
if ($exe.PSIsContainer -or $exe.Name -ne 'CityGames.exe' -or $exe.Directory.Name -ne 'Win64') {
    throw 'Use the Development binary under CityGames\Binaries\Win64, not the bootstrapper.'
}
$folder = Join-Path $PSScriptRoot ('..\Saved\CityGamesLogs\' + [guid]::NewGuid().ToString('N'))
$out = [IO.Directory]::CreateDirectory($folder).FullName
Write-Output "Local CU10 reports: $out"

function Start-CityPeer([string]$Role, [string]$Target) {
    $gameArgs = @($Target, '-dx11', '-MULTIHOME=127.0.0.1', '-NoSteam', '-unattended',
                  '-nosound', '-NoCrashDialog', '-NoSplash', '-windowed', '-ResX=640', '-ResY=360',
                  "-CityLanAutoRole=$Role", ('-CityLanLogOut="' + $out + '\' + $Role + '.txt"'),
                  ('-abslog="' + $out + '\' + $Role + '.log"'))
    if ($Role -eq 'host') { $gameArgs += "-port=$Port" }
    Start-Process -FilePath $exe.FullName -WorkingDirectory $exe.DirectoryName -ArgumentList $gameArgs -WindowStyle Hidden -PassThru
}

$server = $null
$client = $null
try {
    $server = Start-CityPeer 'host' '/Game/Maps/CityBoardMap?listen?Name=LanHost'
    $log = Join-Path $out 'host.log'
    $deadline = [DateTime]::UtcNow.AddSeconds(45)
    while ($true) {
        if ($server.HasExited) { throw "Host exited before listening. Check $log" }
        if (Test-Path -LiteralPath $log) {
            $listener = Select-String -LiteralPath $log -Pattern 'IpNetDriver listening on port (\d+)' | Select-Object -First 1
            if ($listener) {
                if ([int]$listener.Matches[0].Groups[1].Value -ne $Port) {
                    throw "Host selected a different port. Check $log and retry with a free port."
                }
                break
            }
        }
        if ([DateTime]::UtcNow -ge $deadline) { throw "Host PID $($server.Id) did not start listening. Check $log" }
        Start-Sleep -Milliseconds 250
    }
    $client = Start-CityPeer 'client' ('127.0.0.1:' + $Port + '?Name=LanClient')
    foreach ($peer in @($server, $client)) {
        if (!$peer.WaitForExit(60000)) { throw "Timed out waiting for PID $($peer.Id). Check $out" }
        if ($peer.ExitCode -ne 0) { throw "Game exited with code $($peer.ExitCode). Check $out" }
    }
} finally {
    foreach ($peer in @($client, $server)) {
        if ($peer -and !$peer.HasExited) {
            Stop-Process -Id $peer.Id -Force -ErrorAction SilentlyContinue
        }
    }
}

$hostReport = Get-Content -LiteralPath (Join-Path $out 'host.txt') -Raw -Encoding UTF8
$clientReport = Get-Content -LiteralPath (Join-Path $out 'client.txt') -Raw -Encoding UTF8
if ($hostReport -cne $clientReport) {
    throw "Reports differ. Run Scripts/compare_lan.py on host.txt and client.txt in $out"
}
. (Join-Path $PSScriptRoot 'CityLanReport.ps1')
Assert-CityLanReport $hostReport $out
Write-Output 'Local CU10 passed. Three turns matched, P0 owns tile 3, balances are 652 and 488.'
