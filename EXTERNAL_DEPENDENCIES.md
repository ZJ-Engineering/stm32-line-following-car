# External Dependencies & Firmware Build Restoration / 外部依赖恢复与固件编译说明

[中文说明](#中文说明) | [English Instructions](#english-instructions)

---

## 中文说明

本公开仓库采用纯粹的 **MIT 许可证**，仅包含原创控制代码、可复用 C 模块库、PC 端单元测试、构建脚本与文档。

- **无需任何外部依赖即可运行**：PC 端全套 C 单元测试与 CSV 回放（`.\tests\run.ps1`、`.\tests\run.ps1 -AllBlackStop`、`.\tests\run.ps1 -ReplayInput tests\course-demo.csv`）使用原创桩头文件 `tests/host/stm32f10x.h`，拉取仓库后可直接运行。
- **仅在编译 STM32F103C8 目标固件（Keil MDK / `.\build.ps1`）时需要**：以下非 OSI 或尚未确认再分发许可的第三方文件已从仓库剥离并列入 `.gitignore`，请按下方步骤在本地恢复后再编译固件。

### 1. 外部依赖清单（已列入 `.gitignore`，不会污染 Git 历史）

| 本地路径 | 来源与说明 | 排除原因 |
| --- | --- | --- |
| `Library/*` | ST 官方 `STSW-STM32054`（STM32F10x SPL V3.5.0）的 `Libraries/STM32F10x_StdPeriph_Driver/src` 与 `inc` | ST 专有免费许可（MCD-ST Liberty / SLA0044），非 OSI 开源协议 |
| `Start/*` | ST 官方 `STSW-STM32054` 的 CMSIS CoreSupport（`core_cm3.c/.h`）与 DeviceSupport（`stm32f10x.h`、`system_stm32f10x.c/.h`、`startup/arm/startup_stm32f10x_*.s`） | ARM CMSIS V1.30（2009）与 ST 头文件均非 OSI 开源协议 |
| `User/stm32f10x_conf.h`、`User/stm32f10x_it.h`、`User/stm32f10x_it.c` | ST 官方 `STSW-STM32054` 的 `Project/STM32F10x_StdPeriph_Template/` 模板（其中 `stm32f10x_it.c` 需接入本项目 7 行中断钩子） | 原文件带 `COPYRIGHT 2011 STMicroelectronics` 模板声明 |
| `Hardware/OLED_Font.h` | 8×16 ASCII 点阵字模表（定义 `const uint8_t OLED_F8x16[][16]`） | 常见教学字模表缺少明确版权与再分发授权，需由用户本地提供或自制 |

### 2. 从 ST 官方包恢复步骤（推荐）

1. 前往 ST 官网下载官方标准外设库 V3.5.0：**`STSW-STM32054`**（https://www.st.com/en/embedded-software/stsw-stm32054.html ）并解压得到 `STM32F10x_StdPeriph_Lib_V3.5.0` 目录。
2. 准备一份兼容的 `OLED_Font.h` 字模文件（接口格式见第 4 节）。
3. 在本仓库根目录运行内置恢复脚本（自动复制 ST 官方库、CMSIS 与模板文件，并自动向 `User/stm32f10x_it.c` 注入本项目的 7 行安全停机/节拍钩子）：
   ```powershell
   powershell -NoProfile -ExecutionPolicy Bypass -File .\restore-external-deps.ps1 `
     -StSplRoot "C:\path\to\STM32F10x_StdPeriph_Lib_V3.5.0" `
     -OledFontPath "C:\path\to\OLED_Font.h"
   ```
   *(若本地已有原完整工程备份，也可用 `-LocalBackupRoot "<本地备份目录>"` 一键恢复上述外部文件。)*
4. 运行完整 STM32 固件编译与 Intel HEX 校验：
   ```powershell
   powershell -NoProfile -ExecutionPolicy Bypass -File .\build.ps1
   powershell -NoProfile -ExecutionPolicy Bypass -File .\verify-hex.ps1
   ```
   或直接用 Keil uVision 5 打开 `Project.uvprojx`（目标 `Target 1`）执行 Rebuild。

### 3. `User/stm32f10x_it.c` 需接入的本项目原创中断钩子（共 7 处调用）

如果手动从 `STSW-STM32054/Project/STM32F10x_StdPeriph_Template/stm32f10x_it.c` 复制，仅需增加以下本项目原创逻辑（`restore-external-deps.ps1` 会自动完成此步骤）：

1. 在 `#include "stm32f10x_it.h"` 下方添加：
   ```c
   #include "Delay.h"
   #include "Runtime.h"
   ```
2. 在 `HardFault_Handler`、`MemManage_Handler`、`BusFault_Handler`、`UsageFault_Handler` 四个异常处理函数进入 `while (1)` 前各添加一行安全关断驱动调用：
   ```c
   Runtime_DisableDrive();
   ```
3. 在 `SysTick_Handler` 中添加 1 ms 系统节拍与运行监控钩子：
   ```c
   void SysTick_Handler(void)
   {
       Delay_Tick();
       Runtime_Tick(Delay_GetTick());
   }
   ```

### 4. `Hardware/OLED_Font.h` 接口规范

`Hardware/OLED.c` 通过以下数组绘制 ASCII 可见字符（`' '` `0x20` 到 `'~'` `0x7E`，共 95 个字符）：

```c
#ifndef __OLED_FONT_H
#define __OLED_FONT_H

#include <stdint.h>

/* 95 printable ASCII glyphs (' ' to '~'), 8x16 pixels each:
 * bytes 0..7:  upper 8 rows (8 columns, LSB = top pixel)
 * bytes 8..15: lower 8 rows (8 columns, LSB = top pixel)
 */
static const uint8_t OLED_F8x16[95][16] = {
    /* ... 95 entries ... */
};

#endif
```

用户可使用任意开源/公有领域 8×16 ASCII 点阵字体（或 PCtoLCD2002 按列行式阴码低位在前生成）保存为 `Hardware/OLED_Font.h` 后即可完成编译。

---

## English Instructions

This public repository is strictly **MIT-licensed** and excludes third-party vendor files that do not carry OSI-approved open-source redistribution licenses.

- **PC host unit tests (`.\tests\run.ps1`)** run out of the box with zero external dependencies using the original mock header `tests/host/stm32f10x.h`.
- **STM32F103C8 Keil firmware builds (`.\build.ps1` / `Project.uvprojx`)** require restoring the excluded external dependencies locally (all listed in `.gitignore`):
  1. Download **STSW-STM32054** (STM32F10x Standard Peripheral Library V3.5.0) from [st.com](https://www.st.com/en/embedded-software/stsw-stm32054.html) and extract it.
  2. Supply a compatible 8×16 ASCII font header `Hardware/OLED_Font.h` implementing `OLED_F8x16[95][16]` (column-major, upper 8 rows in bytes `0..7`, lower 8 rows in bytes `8..15`, LSB at top).
  3. Run `.\restore-external-deps.ps1 -StSplRoot "<path-to-STM32F10x_StdPeriph_Lib_V3.5.0>" -OledFontPath "<path-to-OLED_Font.h>"` to populate `Library/`, `Start/`, `User/stm32f10x_conf.h`, `User/stm32f10x_it.h`, `User/stm32f10x_it.c` (automatically applying the 7 project fault/SysTick hooks), and `Hardware/OLED_Font.h`.
  4. Build and verify firmware with `.\build.ps1` and `.\verify-hex.ps1` (requires Keil MDK ARMCC 5).
