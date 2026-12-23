param(
    [string]$StSplRoot,
    [string]$OledFontPath,
    [string]$LocalBackupRoot
)
$ErrorActionPreference = 'Stop'
Push-Location $PSScriptRoot
try {
    if ($LocalBackupRoot) {
        if (!(Test-Path -LiteralPath $LocalBackupRoot -PathType Container)) {
            throw "LocalBackupRoot not found: $LocalBackupRoot"
        }
        foreach ($dir in @('Library', 'Start')) {
            $srcDir = Join-Path $LocalBackupRoot $dir
            if (!(Test-Path -LiteralPath $srcDir -PathType Container)) { throw "Missing directory in LocalBackupRoot: $dir" }
            New-Item -ItemType Directory -Force -Path $dir | Out-Null
            Copy-Item -Path (Join-Path $srcDir '*') -Destination $dir -Recurse -Force
        }
        foreach ($rel in @('User\stm32f10x_conf.h', 'User\stm32f10x_it.c', 'User\stm32f10x_it.h', 'Hardware\OLED_Font.h')) {
            $srcFile = Join-Path $LocalBackupRoot $rel
            if (!(Test-Path -LiteralPath $srcFile -PathType Leaf)) { throw "Missing file in LocalBackupRoot: $rel" }
            Copy-Item -LiteralPath $srcFile -Destination $rel -Force
        }
        Write-Output 'Restored external dependencies from LocalBackupRoot.'
    } elseif ($StSplRoot) {
        if (!(Test-Path -LiteralPath $StSplRoot -PathType Container)) {
            throw "StSplRoot not found: $StSplRoot"
        }
        $splInc = Join-Path $StSplRoot 'Libraries\STM32F10x_StdPeriph_Driver\inc'
        $splSrc = Join-Path $StSplRoot 'Libraries\STM32F10x_StdPeriph_Driver\src'
        $cmsisCore = Join-Path $StSplRoot 'Libraries\CMSIS\CM3\CoreSupport'
        $cmsisDev = Join-Path $StSplRoot 'Libraries\CMSIS\CM3\DeviceSupport\ST\STM32F10x'
        $cmsisStartup = Join-Path $cmsisDev 'startup\arm'
        $tplDir = Join-Path $StSplRoot 'Project\STM32F10x_StdPeriph_Template'

        foreach ($reqDir in @($splInc, $splSrc, $cmsisCore, $cmsisDev, $cmsisStartup, $tplDir)) {
            if (!(Test-Path -LiteralPath $reqDir -PathType Container)) {
                throw "Expected STSW-STM32054 directory not found: $reqDir"
            }
        }

        New-Item -ItemType Directory -Force -Path 'Library', 'Start' | Out-Null
        Copy-Item -Path (Join-Path $splInc '*.h') -Destination 'Library' -Force
        Copy-Item -Path (Join-Path $splSrc '*.c') -Destination 'Library' -Force

        Copy-Item -Path (Join-Path $cmsisCore 'core_cm3.*') -Destination 'Start' -Force
        Copy-Item -Path (Join-Path $cmsisDev 'stm32f10x.h') -Destination 'Start' -Force
        Copy-Item -Path (Join-Path $cmsisDev 'system_stm32f10x.*') -Destination 'Start' -Force
        Copy-Item -Path (Join-Path $cmsisStartup 'startup_stm32f10x_*.s') -Destination 'Start' -Force

        Copy-Item -LiteralPath (Join-Path $tplDir 'stm32f10x_conf.h') -Destination 'User\stm32f10x_conf.h' -Force
        Copy-Item -LiteralPath (Join-Path $tplDir 'stm32f10x_it.h') -Destination 'User\stm32f10x_it.h' -Force

        # Patch User/stm32f10x_it.c with the 7 project fault/SysTick hooks
        $itContent = Get-Content -LiteralPath (Join-Path $tplDir 'stm32f10x_it.c') -Raw
        if ($itContent -notmatch '#include "Delay\.h"') {
            $itContent = $itContent -replace '(#include "stm32f10x_it\.h")', "`$1`r`n#include `"Delay.h`"`r`n#include `"Runtime.h`""
        }
        foreach ($handler in @('HardFault_Handler', 'MemManage_Handler', 'BusFault_Handler', 'UsageFault_Handler')) {
            $pattern = "(void\s+$handler\s*\(void\)\s*\r?\n\{\s*\r?\n)"
            if ($itContent -match $pattern) {
                $itContent = $itContent -replace $pattern, "`$1  Runtime_DisableDrive();`r`n"
            }
        }
        $itContent = $itContent -replace '(void\s+SysTick_Handler\s*\(void\)\s*\r?\n\{)[\s\S]*?(\r?\n\})', "`$1`r`n    Delay_Tick();`r`n    Runtime_Tick(Delay_GetTick());`$2"
        [IO.File]::WriteAllText((Join-Path $PWD 'User\stm32f10x_it.c'), $itContent)

        if ($OledFontPath) {
            if (!(Test-Path -LiteralPath $OledFontPath -PathType Leaf)) { throw "OledFontPath not found: $OledFontPath" }
            Copy-Item -LiteralPath $OledFontPath -Destination 'Hardware\OLED_Font.h' -Force
        }
        Write-Output 'Restored ST SPL V3.5.0, ARM CMSIS, and patched User/stm32f10x_it.c.'
    } else {
        Write-Output 'Usage:'
        Write-Output '  .\restore-external-deps.ps1 -StSplRoot "<path-to-STM32F10x_StdPeriph_Lib_V3.5.0>" [-OledFontPath "<path-to-OLED_Font.h>"]'
        Write-Output '  .\restore-external-deps.ps1 -LocalBackupRoot "<path-to-local-complete-project>"'
        Write-Output 'See EXTERNAL_DEPENDENCIES.md for details.'
        exit 1
    }

    $required = @(
        'Library\stm32f10x_gpio.c',
        'Start\stm32f10x.h',
        'Start\core_cm3.c',
        'Start\startup_stm32f10x_md.s',
        'User\stm32f10x_conf.h',
        'User\stm32f10x_it.c',
        'User\stm32f10x_it.h',
        'Hardware\OLED_Font.h'
    )
    $missing = @($required | Where-Object { !(Test-Path -LiteralPath $_ -PathType Leaf) })
    if ($missing.Count -gt 0) {
        Write-Warning ("Still missing external file(s): " + ($missing -join ', '))
        Write-Output 'See EXTERNAL_DEPENDENCIES.md for providing Hardware/OLED_Font.h or ST SPL files.'
        exit 2
    }
    Write-Output 'All external firmware dependencies verified. You can now run .\build.ps1 and .\verify-hex.ps1.'
} finally {
    Pop-Location
}
