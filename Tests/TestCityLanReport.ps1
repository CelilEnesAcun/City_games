$ErrorActionPreference = 'Stop'
$repoRoot = Split-Path $PSScriptRoot -Parent
. (Join-Path (Join-Path $repoRoot 'Scripts') 'CityLanReport.ps1')
$source = Join-Path (Join-Path $repoRoot 'Docs') 'Evidence'
$sample = Get-Content -LiteralPath (Join-Path $source 'cu10-lan-host-log.txt') -Raw -Encoding UTF8
$client = Get-Content -LiteralPath (Join-Path $source 'cu10-lan-client-log.txt') -Raw -Encoding UTF8
Assert-CityLanReport $sample 'host'
Assert-CityLanReport $client 'client'
Assert-CityLanReport ($sample.Replace('[LanHost]', '[Other name]')) 'renamed'
Assert-CityLanReport ([char]0xFEFF + $sample) 'utf8-bom'
Assert-CityLanReport ($sample + "`n") 'trailing-lf'
Assert-CityLanReport ($sample + "`r`n") 'trailing-crlf'
$cases = @(
    $sample.Replace('Bakiye=652', 'Bakiye=651'),
    $sample.Replace('Kare 3 -> Oyuncu 0', 'Kare 3 -> Oyuncu 1'),
    $sample.Replace('P0@3:$452', 'P0@3:$451'),
    $sample.Replace('Tur 2 |', 'Tur 1 |'),
    $sample.Replace('Kopuk=0', 'Kopuk=1'),
    $sample.Replace('Zar=(1,1)', 'Zar=(2,2)'),
    $sample.Replace('Owners=[-1,', 'Owners=[0,'),
    ($sample -split 'Tur 3 \|')[0],
    '',
    $sample.Replace('P0 [LanHost] | Kare=', 'P0 | Kare='),
    $sample.Replace(' | Bilgi: ', ' - Bilgi: '),
    ($sample -replace '(?m)^(SonZar: .* \| Bilgi: ).*$', '$1'),
    ($sample -replace '(?m)^(SonZar: .* \| Bilgi: ).*$', '$1   '),
    $sample.Replace(' | Liman Yolu mulku 60 karsiliginda satin alindi.', ''),
    $sample.Replace(' | Liman Yolu mulku 60 karsiliginda satin alindi.', ' |    '),
    $sample.Replace("`nP1 [", "`n`nP1 ["),
    ($sample + "`r`n`r`n")
)
foreach ($case in $cases) {
    try { Assert-CityLanReport $case 'test' }
    catch {
        if ($_.Exception.Message -like 'Unexpected CU10*') { continue }
        throw
    }
    throw 'Malformed report was accepted'
}
Write-Output "CU10 checks passed: 6 valid, $($cases.Count) invalid."
