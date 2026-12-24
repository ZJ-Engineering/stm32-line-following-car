param(
    [string]$Toolchain = 'C:\Keil_v5\ARM\ARMCC\bin',
    [string[]]$ExtraDefines = @()
)
$ErrorActionPreference = 'Stop'
Push-Location $PSScriptRoot
try {
    $externalRequired = @(
        'Library\stm32f10x_gpio.c',
        'Start\stm32f10x.h',
        'Start\core_cm3.c',
        'Start\startup_stm32f10x_md.s',
        'User\stm32f10x_conf.h',
        'User\stm32f10x_it.c',
        'User\stm32f10x_it.h',
        'Hardware\OLED_Font.h'
    )
    $missingExternal = @($externalRequired | Where-Object { !(Test-Path -LiteralPath $_ -PathType Leaf) })
    if ($missingExternal.Count -gt 0) {
        throw ("Missing external firmware dependencies (" + ($missingExternal -join ', ') + "). Restore them locally via .\restore-external-deps.ps1 first; see EXTERNAL_DEPENDENCIES.md.")
    }
    New-Item -ItemType Directory -Force -Path Build | Out-Null
    [xml]$project = Get-Content -LiteralPath Project.uvprojx -Raw
    $target = @($project.Project.Targets.Target | Where-Object { $_.TargetName -eq 'Target 1' })
    if ($target.Count -ne 1) { throw 'Expected exactly one Target 1' }
    $objects = @()
    $objectIndex = 0
    foreach ($file in $target[0].Groups.Group.Files.File) {
        if ($file.FileType -notin @('1', '2')) { continue }
        $source = [string]$file.FilePath
        if ([IO.Path]::IsPathRooted($source)) { throw "Project source must be relative: $source" }
        $resolved = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot $source))
        if (!$resolved.StartsWith($PSScriptRoot + [IO.Path]::DirectorySeparatorChar, [StringComparison]::OrdinalIgnoreCase)) {
            throw "Project source escapes xc: $source"
        }
        if (!(Test-Path -LiteralPath $resolved -PathType Leaf)) { throw "Missing source: $source" }
        if ([IO.Path]::GetFileName($source) -in @('Timer.c', 'CountSensor.c')) { throw "Template must not be compiled: $source" }
        $objectIndex++
        $object = 'Build/' + $objectIndex + '_' + [IO.Path]::GetFileNameWithoutExtension($source) + '.o'
        if ($file.FileType -eq '1') {
            $defineArgs = @('-DSTM32F10X_MD', '-DUSE_STDPERIPH_DRIVER')
            foreach ($d in $ExtraDefines) {
                foreach ($item in ($d -split ',')) {
                    $trimmed = $item.Trim()
                    if ($trimmed) { $defineArgs += ('-D' + $trimmed) }
                }
            }
            & "$Toolchain/armcc.exe" --cpu Cortex-M3 --c99 --apcs=interwork -g -O1 --split_sections @defineArgs -Istart -Ilibrary -Iuser -ISystem -Ihardware -IModules -IPorts/F103 -c $source -o $object
        } else {
            & "$Toolchain/armasm.exe" --cpu Cortex-M3 --apcs=interwork -g $source -o $object
        }
        if ($LASTEXITCODE -ne 0) { throw "Compilation failed: $source" }
        $objects += ('"' + $object + '"')
    }
    $scatter = @'
LR_IROM1 0x08000000 0x00010000 {
  ER_IROM1 0x08000000 0x00010000 {
    *.o (RESET, +First)
    *(InRoot$$Sections)
    .ANY (+RO)
  }
  RW_IRAM1 0x20000000 0x00005000 {
    .ANY (+RW +ZI)
  }
}
'@
    [IO.File]::WriteAllText((Join-Path $PWD 'Build/Project.sct'), $scatter + "`n")
    [IO.File]::WriteAllLines((Join-Path $PWD 'Build/objects.txt'), $objects)
    & "$Toolchain/armlink.exe" --cpu Cortex-M3 --strict --scatter Build/Project.sct --via Build/objects.txt --map --info sizes --list Build/Project.map -o Build/Project.axf
    if ($LASTEXITCODE -ne 0) { throw 'Link failed' }
    & "$Toolchain/fromelf.exe" --i32combined --output Build/Project.hex Build/Project.axf
    if ($LASTEXITCODE -ne 0) { throw 'HEX generation failed' }
    Write-Output 'Build succeeded: Build/Project.axf and Build/Project.hex'
} finally {
    Pop-Location
}

