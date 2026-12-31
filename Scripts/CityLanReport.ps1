# Compare deterministic CU10 fields, ignoring display names and free-form messages.
function Assert-CityLanReport {
    param([string]$Report, [string]$Label)
    $expected = Get-Content -LiteralPath (Join-Path $PSScriptRoot '..\Docs\Evidence\cu10-lan-host-log.txt') -Encoding UTF8
    $actual = @($Report -split '\r?\n' | Where-Object { $_.Trim() })
    if ($actual.Count -ne $expected.Count) {
        throw "Unexpected CU10 report length. Check $Label"
    }
    for ($i = 0; $i -lt $expected.Count; $i++) {
        $reference = $expected[$i]
        $line = $actual[$i]
        if ($reference -match '^P\d+ ') {
            $reference = $reference -replace '^(P\d+) \[.*\] \| Kare=', '$1 | Kare='
            $line = $line -replace '^(P\d+) \[.*\] \| Kare=', '$1 | Kare='
        } elseif ($reference.StartsWith('SonZar: ')) {
            $reference = ($reference -split ' \| Bilgi: ', 2)[0]
            $line = ($line -split ' \| Bilgi: ', 2)[0]
        } elseif ($reference.StartsWith('Tur ')) {
            # Six structured fields through Owners, followed by localized text.
            $reference = ($reference -split ' \| ', 7)[0..5] -join ' | '
            $line = ($line -split ' \| ', 7)[0..5] -join ' | '
        }
        if ($line -cne $reference) {
            throw "Unexpected CU10 result on line $($i + 1). Check $Label"
        }
    }
}
