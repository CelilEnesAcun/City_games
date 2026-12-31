# Compare deterministic CU10 fields, ignoring display names and free-form messages.
function Assert-CityLanReport {
    param([string]$Report, [string]$Label)
    if ($Report.Length -gt 0 -and $Report[0] -eq [char]0xFEFF) {
        $Report = $Report.Substring(1)
    }
    $repoRoot = Split-Path $PSScriptRoot -Parent
    $expectedPath = Join-Path (Join-Path (Join-Path $repoRoot 'Docs') 'Evidence') 'cu10-lan-host-log.txt'
    $expected = @(Get-Content -LiteralPath $expectedPath -Encoding UTF8)
    $trimmed = $Report -replace '(\r?\n)$', ''
    if ([string]::IsNullOrEmpty($trimmed)) {
        throw "Unexpected CU10 report length. Check $Label"
    }
    $actual = @($trimmed -split '\r?\n')
    if ($actual.Count -ne $expected.Count) {
        throw "Unexpected CU10 report length. Check $Label"
    }
    for ($i = 0; $i -lt $expected.Count; $i++) {
        $reference = $expected[$i]
        $line = $actual[$i]
        if ($reference -match '^P\d+ ') {
            if ($line -cnotmatch '^P\d+ \[[^\r\n]*\] \| Kare=') {
                throw "Unexpected CU10 player line format on line $($i + 1). Check $Label"
            }
            $reference = $reference -replace '^(P\d+) \[.*\] \| Kare=', '$1 | Kare='
            $line = $line -replace '^(P\d+) \[.*\] \| Kare=', '$1 | Kare='
        } elseif ($reference.StartsWith('SonZar: ')) {
            $refParts = $reference -split ' \| Bilgi: ', 2
            $lineParts = $line -split ' \| Bilgi: ', 2
            if ($lineParts.Count -ne 2 -or [string]::IsNullOrWhiteSpace($lineParts[1])) {
                throw "Unexpected CU10 dice line format on line $($i + 1). Check $Label"
            }
            $reference = $refParts[0]
            $line = $lineParts[0]
        } elseif ($reference.StartsWith('Tur ')) {
            # Six structured fields through Owners, followed by non-empty localized text.
            $refParts = $reference -split ' \| ', 7
            $lineParts = $line -split ' \| ', 7
            if ($lineParts.Count -ne 7 -or [string]::IsNullOrWhiteSpace($lineParts[6])) {
                throw "Unexpected CU10 turn line format on line $($i + 1). Check $Label"
            }
            $reference = $refParts[0..5] -join ' | '
            $line = $lineParts[0..5] -join ' | '
        }
        if ($line -cne $reference) {
            throw "Unexpected CU10 result on line $($i + 1). Check $Label"
        }
    }
}
