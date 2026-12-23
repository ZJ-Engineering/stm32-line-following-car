param(
    [string]$Toolchain = 'C:\Keil_v5\ARM\ARMCC\bin',
    [string]$VisualStudio = 'C:\Program Files\Microsoft Visual Studio\2022\Community'
)
$ErrorActionPreference = 'Stop'
Push-Location $PSScriptRoot
try {
    New-Item -ItemType Directory -Force -Path Build,release | Out-Null
    # Do not replace the published firmware unless all checks have succeeded.
    & ./tests/run.ps1 -VisualStudio $VisualStudio | Tee-Object -FilePath Build/tests-default.log
    & ./tests/run.ps1 -VisualStudio $VisualStudio -AllBlackStop | Tee-Object -FilePath Build/tests-stop.log
    & ./tests/run.ps1 -VisualStudio $VisualStudio -ReplayInput tests/course-demo.csv | Tee-Object -FilePath Build/replay.log
    $replay = @(Import-Csv -LiteralPath Build/replay-output.csv)
    if ($replay.Count -ne 190 -or [int]$replay[-1].stop -ne 1 -or [int]$replay[-1].left_pwm -ne 0 -or [int]$replay[-1].right_pwm -ne 0) {
        throw 'Replay did not reach its expected lost-line stop'
    }
    & ./tests/run.ps1 -VisualStudio $VisualStudio -ReplayInput tests/diag-replay-sample.csv | Tee-Object -FilePath Build/replay-ext.log
    $replayExt = @(Import-Csv -LiteralPath Build/replay-output.csv)
    if ($replayExt.Count -ne 14 -or [int]$replayExt[0].vbat_mv -ne 7950) {
        throw 'Extended diagnostic replay verification failed'
    }
    & ./tests/check-arm.ps1 -Toolchain $Toolchain
    & ./pack-modules.ps1
    & ./build.ps1 -Toolchain $Toolchain | Tee-Object -FilePath Build/release-build.log
    & ./verify-hex.ps1 | Tee-Object -FilePath Build/hex-validation.log
    Copy-Item -LiteralPath Build/Project.hex -Destination release/car.hex -Force
    Copy-Item -LiteralPath Build/Project.axf -Destination release/car.axf -Force
    Copy-Item -LiteralPath Build/Project.map -Destination release/car.map -Force
    $hexHash = (Get-FileHash -LiteralPath Build/Project.hex -Algorithm SHA256).Hash
    if ((Get-FileHash -LiteralPath release/car.hex -Algorithm SHA256).Hash -ne $hexHash) { throw 'Published HEX mismatch' }
    $sourceDirs = @('Start','Library','System','Hardware','User','tests','docs','Modules','Ports','Examples')
    $rootFiles = @('Project.uvprojx','Project.uvoptx','AGENTS.md','build.ps1','verify-hex.ps1','release.ps1','README.md','START-HERE.md','PID-NOTES.md','RECOVERY.md','open-project.cmd','pack-modules.ps1')
    $sourceFiles = @($rootFiles | ForEach-Object { Get-Item -LiteralPath $_ })
    foreach ($dir in $sourceDirs) { $sourceFiles += Get-ChildItem -LiteralPath $dir -File -Recurse }
    $hashes = @($sourceFiles | Sort-Object FullName | ForEach-Object {
        [pscustomobject]@{
            Path = $_.FullName.Substring($PSScriptRoot.Length + 1).Replace('\','/')
            SHA256 = (Get-FileHash -LiteralPath $_.FullName -Algorithm SHA256).Hash
        }
    })
    $hashes | Export-Csv -LiteralPath release/SOURCE-SHA256.csv -NoTypeInformation -Encoding UTF8
    $compiler = (& "$Toolchain/armcc.exe" --vsn | Out-String).Trim()
    $mapSummary = @((Select-String -LiteralPath Build/Project.map -Pattern 'Total RO  Size|Total RW  Size|Total ROM Size').Line)
    $manifest = [ordered]@{
        GeneratedAt = [DateTimeOffset]::UtcNow.ToOffset([TimeSpan]::FromHours(8)).ToString('o')
        Target = 'Target 1'
        Device = 'STM32F103C8'
        Compiler = $compiler
        Firmware = 'car.hex'
        SHA256 = $hexHash
        AXF_SHA256 = (Get-FileHash -LiteralPath release/car.axf -Algorithm SHA256).Hash
        Memory = $mapSummary
        Checks = @('tests/run.ps1','tests/run.ps1 -AllBlackStop','190-frame basic + 14-frame extended CSV replay','SafetyArbiter fault injection + BenchDiag + RouteRunner & BlindTravel combos','Base 4-ch + Base 2-ch + Coexistence (Encoder+FullDuplex UART) MainLoopTemplate ARMCC build & link','HEX checksums/address/vector/EOF validation','Build/release HEX hash equality')
        HardwareTested = $false
        Sources = $hashes
    }
    $manifest | ConvertTo-Json -Depth 5 | Set-Content -LiteralPath release/manifest.json -Encoding UTF8
    $summary = @(
        'xc firmware software verification'
        "Target: Target 1 / STM32F103C8 / ARMCC 5"
        "Firmware SHA256: $hexHash"
        'Default and all-black-stop host regressions: PASS'
        '190-frame real-source CSV replay: PASS (final lost-line stop)'
        'Full ARM rebuild and Intel HEX checks: PASS'
        'release/car.hex is an exact copy of this Build/Project.hex.'
        'No hardware flashing, road run or national competition qualification has been verified.'
    ) + $mapSummary
    $summary | Set-Content -LiteralPath release/FIRMWARE-VALIDATION.txt -Encoding UTF8
    $summary | Set-Content -LiteralPath VALIDATION.txt -Encoding UTF8
    Compress-Archive -LiteralPath ($sourceDirs + $rootFiles) -DestinationPath release/xc-source.zip -CompressionLevel Optimal -Force
    Write-Output "Release ready: release/car.hex; SHA256=$hexHash"
} finally {
    Pop-Location
}

