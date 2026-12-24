param([string]$Toolchain = 'C:\Keil_v5\ARM\ARMCC\bin')
$ErrorActionPreference = 'Stop'
Push-Location (Split-Path $PSScriptRoot -Parent)
try {
    New-Item -ItemType Directory -Force -Path Build/module-arm, Build/template-link, Build/single-tb6612-link | Out-Null

    # 1. 独立编译全部模块、F103 驱动与示例源码
    $files = @(Get-ChildItem -Path Modules, Ports/F103, Examples -Filter *.c -File)
    $files += Get-Item System/PID.c
    foreach ($f in $files) {
        & "$Toolchain/armcc.exe" --cpu Cortex-M3 --c99 --apcs=interwork -O1 --split_sections -DSTM32F10X_MD -DUSE_STDPERIPH_DRIVER -DXC_USART1_FULL_DUPLEX=1 -DXC_COEXIST_ENCODER_UART=1 -IStart -ILibrary -IUser -ISystem -IHardware -IModules -IPorts/F103 -c $f.FullName -o "Build/module-arm/$($f.BaseName).o"
        if ($LASTEXITCODE -ne 0) { throw "ARM module compilation failed: $f" }
    }

    # 2. 独立验证 3 种左右对称编码器模式宏（0=单相, 1=AB 1x, 2=AB 2x）
    foreach ($mode in @(0, 1, 2)) {
        & "$Toolchain/armcc.exe" --cpu Cortex-M3 --c99 --apcs=interwork -O1 --split_sections -DSTM32F10X_MD -DUSE_STDPERIPH_DRIVER -DENCODER_IO_MODE=$mode -IStart -ILibrary -IUser -ISystem -IHardware -IModules -IPorts/F103 -c Ports/F103/EncoderIO.c -o "Build/module-arm/EncoderIO_m$mode.o"
        if ($LASTEXITCODE -ne 0) { throw "EncoderIO mode $mode compilation failed" }
    }

    # 3. 用同一套配置 (-DXC_USART1_FULL_DUPLEX=1 -DXC_TEMPLATE_AS_MAIN=1) 完整编译并链接 MainLoopTemplate.c 成真实 STM32F103C8 镜像
    $tplSources = @(
        'Start/core_cm3.c',
        'Start/system_stm32f10x.c',
        'Library/misc.c',
        'Library/stm32f10x_gpio.c',
        'Library/stm32f10x_exti.c',
        'Library/stm32f10x_rcc.c',
        'Library/stm32f10x_tim.c',
        'Library/stm32f10x_iwdg.c',
        'Library/stm32f10x_usart.c',
        'System/Delay.c',
        'System/PID.c',
        'System/Runtime.c',
        'System/Trace.c',
        'Hardware/PWM.c',
        'Hardware/motor.c',
        'Hardware/Key.c',
        'Hardware/OLED.c',
        'Hardware/GraySensor.c',
        'User/stm32f10x_it.c',
        'Modules/Buttons.c',
        'Modules/Line7.c',
        'Modules/Tracker.c',
        'Modules/Marker.c',
        'Modules/Turn.c',
        'Modules/Odom.c',
        'Modules/Drive.c',
        'Modules/Gyro.c',
        'Modules/Heading.c',
        'Modules/GyroCruise.c',
        'Modules/RangeGate.c',
        'Modules/SafetyArbiter.c',
        'Modules/BenchDiag.c',
        'Modules/Pulse.c',
        'Modules/Steps.c',
        'Modules/TaskSelect.c',
        'Modules/CmdTune.c',
        'Modules/Mpu6050.c',
        'Modules/Urm09.c',
        'Ports/F103/EncoderIO.c',
        'Ports/F103/SoftBus.c',
        'Ports/F103/SignalIO.c',
        'Ports/F103/SerialIO.c',
        'Examples/MainLoopTemplate.c'
    )
    $tplObjs = @()
    & "$Toolchain/armasm.exe" --cpu Cortex-M3 --apcs=interwork -g Start/startup_stm32f10x_md.s -o Build/template-link/startup.o
    if ($LASTEXITCODE -ne 0) { throw "Template startup assembly failed" }
    $tplObjs += '"Build/template-link/startup.o"'

    $idx = 0
    foreach ($src in $tplSources) {
        $idx++
        $obj = "Build/template-link/${idx}_$([IO.Path]::GetFileNameWithoutExtension($src)).o"
        & "$Toolchain/armcc.exe" --cpu Cortex-M3 --c99 --apcs=interwork -O1 --split_sections -DSTM32F10X_MD -DUSE_STDPERIPH_DRIVER -DXC_USART1_FULL_DUPLEX=1 -DXC_COEXIST_ENCODER_UART=1 -DXC_TEMPLATE_AS_MAIN=1 -IStart -ILibrary -IUser -ISystem -IHardware -IModules -IPorts/F103 -c $src -o $obj
        if ($LASTEXITCODE -ne 0) { throw "Template compilation failed: $src" }
        $tplObjs += ('"' + $obj + '"')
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
    [IO.File]::WriteAllText((Join-Path $PWD 'Build/template-link/template.sct'), $scatter + "`n")
    [IO.File]::WriteAllLines((Join-Path $PWD 'Build/template-link/objects.txt'), $tplObjs)
    & "$Toolchain/armlink.exe" --cpu Cortex-M3 --strict --scatter Build/template-link/template.sct --via Build/template-link/objects.txt --map --info sizes --list Build/template-link/MainLoopTemplate.map -o Build/template-link/MainLoopTemplate.axf
    if ($LASTEXITCODE -ne 0) { throw "MainLoopTemplate link failed" }

    $sizeLines = @((Select-String -LiteralPath Build/template-link/MainLoopTemplate.map -Pattern 'Total RO  Size|Total RW  Size|Total ROM Size').Line)
    Write-Output "PASS: ARMCC standalone compilation of $($files.Count) sources + 3 symmetric encoder modes"
    Write-Output "PASS: MainLoopTemplate full coexistence link (-DXC_USART1_FULL_DUPLEX=1 -DXC_COEXIST_ENCODER_UART=1 -DXC_TEMPLATE_AS_MAIN=1) -> Build/template-link/MainLoopTemplate.axf"
    foreach ($l in $sizeLines) { Write-Output ("  " + $l.Trim()) }

    # 4. 完整编译并链接单块双路 TB6612 + 旧版 PA10 灰度兼容配置 (-DXC_TB6612_SINGLE_2CH=1 -DXC_LEGACY_PA10_GRAY7=1)
    $base2chSources = @(
        'Start/core_cm3.c',
        'Start/system_stm32f10x.c',
        'Library/misc.c',
        'Library/stm32f10x_gpio.c',
        'Library/stm32f10x_exti.c',
        'Library/stm32f10x_rcc.c',
        'Library/stm32f10x_tim.c',
        'Library/stm32f10x_iwdg.c',
        'System/Delay.c',
        'System/PID.c',
        'System/Runtime.c',
        'System/Trace.c',
        'Hardware/PWM.c',
        'Hardware/motor.c',
        'Hardware/Key.c',
        'Hardware/OLED.c',
        'Hardware/GraySensor.c',
        'User/stm32f10x_it.c',
        'User/main.c',
        'Modules/Buttons.c',
        'Modules/Line7.c',
        'Modules/Tracker.c',
        'Modules/BenchDiag.c',
        'Modules/CmdTune.c',
        'Ports/F103/BatteryAdc.c'
    )
    $b2Objs = @('"Build/template-link/startup.o"')
    $bIdx = 0
    foreach ($src in $base2chSources) {
        $bIdx++
        $obj = "Build/single-tb6612-link/${bIdx}_$([IO.Path]::GetFileNameWithoutExtension($src)).o"
        & "$Toolchain/armcc.exe" --cpu Cortex-M3 --c99 --apcs=interwork -O1 --split_sections -DSTM32F10X_MD -DUSE_STDPERIPH_DRIVER -DXC_TB6612_SINGLE_2CH=1 -DXC_LEGACY_PA10_GRAY7=1 -IStart -ILibrary -IUser -ISystem -IHardware -IModules -IPorts/F103 -c $src -o $obj
        if ($LASTEXITCODE -ne 0) { throw "Single-TB6612 compilation failed: $src" }
        $b2Objs += ('"' + $obj + '"')
    }
    [IO.File]::WriteAllLines((Join-Path $PWD 'Build/single-tb6612-link/objects.txt'), $b2Objs)
    & "$Toolchain/armlink.exe" --cpu Cortex-M3 --strict --scatter Build/template-link/template.sct --via Build/single-tb6612-link/objects.txt --map --info sizes --list Build/single-tb6612-link/BaseSingleTB6612.map -o Build/single-tb6612-link/BaseSingleTB6612.axf
    if ($LASTEXITCODE -ne 0) { throw "BaseSingleTB6612 link failed" }
    Write-Output "PASS: Base car single-TB6612 2-channel link (-DXC_TB6612_SINGLE_2CH=1) -> Build/single-tb6612-link/BaseSingleTB6612.axf"
} finally { Pop-Location }
