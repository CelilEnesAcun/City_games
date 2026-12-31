# Capture the same board in each renderer. A successful exit alone can hide a black board.
[CmdletBinding()]
param(
    [Parameter(Mandatory)]
    [string]$GameExe,
    [ValidateRange(1, 5)]
    [int]$Runs = 1
)

$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing
$exe = (Get-Item -LiteralPath $GameExe -ErrorAction Stop).FullName
if ([IO.Path]::GetFileName($exe) -ne 'CityGames.exe' -or [IO.Path]::GetFileName([IO.Path]::GetDirectoryName($exe)) -ne 'Win64') {
    throw 'Use the Development binary under CityGames\Binaries\Win64, not the bootstrapper.'
}
$folder = Join-Path $PSScriptRoot ('..\Saved\GraphicsQA\' + [guid]::NewGuid().ToString('N'))
$out = [IO.Directory]::CreateDirectory($folder).FullName
Write-Output "Capture directory: $out"

function Measure-CityBoard([string]$ImagePath) {
    $bitmap = [System.Drawing.Bitmap]::new($ImagePath)
    try {
        if ($bitmap.Width -lt 320 -or $bitmap.Height -lt 180) { throw 'Invalid capture size' }
        # Use the center of the board, away from player names, UI panels and labels.
        $visible = 0
        for ($x = 35; $x -le 65; $x += 3) {
            for ($y = 30; $y -le 70; $y += 4) {
                $rgb = $bitmap.GetPixel([int]($bitmap.Width * $x / 100), [int]($bitmap.Height * $y / 100))
                if (($rgb.R + $rgb.G + $rgb.B) -gt 45) { $visible++ }
            }
        }
        return $visible
    } finally {
        $bitmap.Dispose()
    }
}

$results = foreach ($i in 1..$Runs) {
    foreach ($api in 11, 12) {
        $stem = Join-Path $out "dx$api-$i"
        $pic = "$stem.png"
        $log = "$stem.log"
        $gameArgs = @("-dx$api", '-windowed', '-ResX=1280', '-ResY=720', '-nosound',
                      '-unattended', '-NoSplash', '-NoCrashDialog', '-CityCaptureMode=pawns_five',
                      ('-CityCaptureOut="' + $pic + '"'), ('-abslog="' + $log + '"'))
        $p = $null
        try {
            $p = Start-Process -FilePath $exe -WorkingDirectory (Split-Path -Parent $exe) -ArgumentList $gameArgs -WindowStyle Hidden -PassThru
            if (!$p.WaitForExit(90000)) { throw "Capture timed out. Check PID $($p.Id) and $log" }
            if ($p.ExitCode -ne 0 -or !(Test-Path -LiteralPath $pic)) { throw "Missing capture or failed launch. Check $log" }
        } finally {
            if ($p -and !$p.HasExited) {
                Stop-Process -Id $p.Id -Force -ErrorAction SilentlyContinue
            }
        }
        if (!(Select-String -LiteralPath $log -SimpleMatch "Using Forced RHI: D3D$api" -Quiet)) {
            throw "Could not verify D3D$api in $log"
        }
        $samples = Measure-CityBoard $pic
        [pscustomobject]@{ Run = $i; Renderer = "DX$api"; Visible = $samples; Total = 121; Passed = $samples -ge 100 }
    }
}
$results | Export-Csv -LiteralPath (Join-Path $out 'results.csv') -NoTypeInformation -Encoding UTF8
$results
if ($results | Where-Object { !$_.Passed }) { throw "Dark board detected. Inspect captures under $out" }
