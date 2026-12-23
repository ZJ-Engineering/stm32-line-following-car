param([string]$Path = (Join-Path $PSScriptRoot 'Build\Project.hex'))
$ErrorActionPreference = 'Stop'
$baseAddress = 0L
$eof = $false
$memory = @{}
$lineNo = 0
foreach ($line in [IO.File]::ReadAllLines($Path)) {
    $lineNo++
    if ([string]::IsNullOrWhiteSpace($line)) { continue }
    if ($eof) { throw "HEX data after EOF: $lineNo" }
    if ($line -notmatch '^:([0-9A-Fa-f]{2})+$') { throw "Invalid HEX line: $lineNo" }
    $bytes = @()
    for ($i = 1; $i -lt $line.Length; $i += 2) { $bytes += [Convert]::ToInt32($line.Substring($i, 2), 16) }
    if ($bytes.Count -ne $bytes[0] + 5) { throw "HEX length mismatch: $lineNo" }
    $sum = 0
    foreach ($b in $bytes) { $sum += $b }
    if (($sum -band 255) -ne 0) { throw "HEX checksum mismatch: $lineNo" }
    $offset = $bytes[1] * 256 + $bytes[2]
    switch ($bytes[3]) {
        0 {
            for ($i = 0; $i -lt $bytes[0]; $i++) {
                $address = $baseAddress + $offset + $i
                if ($address -lt 0x08000000 -or $address -ge 0x08010000) { throw "HEX exceeds STM32F103C8 flash: $address" }
                if ($memory.ContainsKey($address)) { throw "Overlapping HEX data: $address" }
                $memory[$address] = $bytes[4 + $i]
            }
        }
        1 { if ($bytes[0] -ne 0 -or $offset -ne 0) { throw 'Invalid EOF' }; $eof = $true }
        4 { if ($bytes[0] -ne 2 -or $offset -ne 0) { throw 'Invalid address record' }; $baseAddress = ($bytes[4] * 256L + $bytes[5]) * 65536L }
        5 { if ($bytes[0] -ne 4 -or $offset -ne 0) { throw 'Invalid entry record' } }
        default { throw "Unsupported HEX record type: $($bytes[3])" }
    }
}
if (!$eof -or $memory.Count -eq 0) { throw 'HEX lacks data or EOF' }
for ($i = 0; $i -lt 8; $i++) {
    if (!$memory.ContainsKey(0x08000000L + $i)) { throw 'HEX lacks vector table' }
}
$sp = 0L; $pc = 0L
for ($i = 0; $i -lt 4; $i++) {
    $sp += $memory[0x08000000L + $i] * [long][Math]::Pow(256, $i)
    $pc += $memory[0x08000004L + $i] * [long][Math]::Pow(256, $i)
}
if ($sp -le 0x20000000 -or $sp -gt 0x20005000 -or ($sp -band 7) -ne 0) { throw 'Initial stack is outside 20KB SRAM or not aligned' }
if (($pc -band 1) -eq 0 -or !$memory.ContainsKey($pc - 1L)) { throw 'Reset vector is invalid' }
Write-Output ("HEX verified: {0} data bytes; SP=0x{1:X8}; reset=0x{2:X8}; SHA256={3}" -f $memory.Count, $sp, $pc, (Get-FileHash -LiteralPath $Path -Algorithm SHA256).Hash)
