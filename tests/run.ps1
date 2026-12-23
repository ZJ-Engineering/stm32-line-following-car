param(
    [string]$VisualStudio = 'C:\Program Files\Microsoft Visual Studio\2022\Community',
    [switch]$AllBlackStop,
    [string]$ReplayInput
)
$ErrorActionPreference = 'Stop'
Push-Location (Split-Path $PSScriptRoot -Parent)
$savedInclude = $env:INCLUDE
$savedLib = $env:LIB
try {
    $msvc = Get-ChildItem -LiteralPath "$VisualStudio/VC/Tools/MSVC" -Directory | Sort-Object Name -Descending | Select-Object -First 1
    $sdkRoot = 'C:\Program Files (x86)\Windows Kits\10'
    $sdk = Get-ChildItem -LiteralPath "$sdkRoot/Include" -Directory | Sort-Object Name -Descending | Select-Object -First 1
    $env:INCLUDE = "$($msvc.FullName)/include;$($sdk.FullName)/ucrt;$($sdk.FullName)/shared;$($sdk.FullName)/um"
    $env:LIB = "$($msvc.FullName)/lib/x64;$sdkRoot/Lib/$($sdk.Name)/ucrt/x64;$sdkRoot/Lib/$($sdk.Name)/um/x64"
    $compiler = "$($msvc.FullName)/bin/Hostx64/x64/cl.exe"
    New-Item -ItemType Directory -Force -Path Build | Out-Null
    $courseOptions = @()
    $name = 'test_control'
    $motorName = 'test_motor_calibration'
    if ($AllBlackStop) { $courseOptions += '/DTRACK_ALL_BLACK_IS_STOP=1'; $name += '_stop'; $motorName += '_stop' }
    & $compiler /nologo /std:c11 /W3 /wd4244 /wd4267 /D_CRT_SECURE_NO_WARNINGS @courseOptions /Itests/host /IHardware /ISystem /IModules "tests/test_control.c" "/FoBuild/$name.obj" "/FeBuild/$name.exe"
    if ($LASTEXITCODE -ne 0) { throw 'Host test compilation failed' }
    if ($ReplayInput) {
        & "./Build/$name.exe" $ReplayInput 'Build/replay-output.csv'
        if ($LASTEXITCODE -ne 0) { throw 'Replay failed' }
        Write-Output 'Replay: Build/replay-output.csv (software sequence replay, not a vehicle physics simulation)'
    } else {
        & "./Build/$name.exe"
        if ($LASTEXITCODE -ne 0) { throw 'Host tests failed' }
        & $compiler /nologo /std:c11 /W3 /Itests/host /IHardware /DMOTOR_A_GAIN_PERCENT=80 /DMOTOR_B_GAIN_PERCENT=120 /DMOTOR_C_MIN_DUTY=20 /DMOTOR_D_MIN_DUTY=30 tests/test_motor_calibration.c "/FoBuild/$motorName.obj" "/FeBuild/$motorName.exe"
        if ($LASTEXITCODE -ne 0) { throw 'Motor calibration test compilation failed' }
        & "./Build/$motorName.exe"
        if ($LASTEXITCODE -ne 0) { throw 'Motor calibration tests failed' }
        $moduleBuild = "Build/modules-$name"
        New-Item -ItemType Directory -Force -Path $moduleBuild | Out-Null
        $sources = @(Get-ChildItem -LiteralPath Modules -Filter '*.c' -File | ForEach-Object { $_.FullName })
        $sources += 'System/PID.c'
        & $compiler /nologo /utf-8 /std:c11 /O2 /W4 /WX @courseOptions /IHardware /ISystem /IModules /IExamples @sources Examples/UseModules.c Examples/ContestCombos.c tests/test_modules.c "/Fo$moduleBuild/" "/Fe$moduleBuild/test_modules.exe"
        if ($LASTEXITCODE -ne 0) { throw 'Module compilation failed' }
        & "./$moduleBuild/test_modules.exe"
        if ($LASTEXITCODE -ne 0) { throw 'Module tests failed' }
        & $compiler /nologo /utf-8 /std:c11 /W4 /WX /IModules tests/test_sensors.c Modules/Mpu6050.c Modules/Urm09.c "/Fo$moduleBuild/" "/Fe$moduleBuild/test_sensors.exe"
        if ($LASTEXITCODE -ne 0) { throw 'Sensor test compilation failed' }
        & "./$moduleBuild/test_sensors.exe"
        if ($LASTEXITCODE -ne 0) { throw 'Sensor tests failed' }
    }
} finally {
    $env:INCLUDE = $savedInclude
    $env:LIB = $savedLib
    Pop-Location
}
