# Test & Verification Results / 测试与验证记录

## Verification Boundary / 验证边界声明

- **软件验证已通过（Software Verification: PASS）**：2026-12-23 已在剥离外部非 OSI 依赖后的纯 MIT 公开版仓库内，验证无外部依赖状态下的全套本机 MSVC C11 回归测试（默认模式、全黑停车模式、190 帧 CSV 序列回放），并在本地通过 `restore-external-deps.ps1` 恢复外部依赖后完成 Keil MDK ARMCC 5 固件完整重编与 Intel HEX 逐字节一致性校验，全部通过。
- **真实硬件未实跑（Physical Hardware & Track Run: NOT VERIFIED）**：当前尚未完成 STM32F103C8 实车烧录、地面灰度阈值标定、赛道实跑调参与竞赛成绩验证；基础车体无编码器，速度控制为开环 PWM 占空比，不宣称任何实车或比赛验证结果。

## Latest Local Verification Record (2026-12-23, Public Pure-MIT Tree)

Target: `Visual Studio 2022 MSVC (C11)` (no external vendor files) + `Target 1 / STM32F103C8 / Keil MDK ARMCC 5` (after local restoration via `restore-external-deps.ps1`) on Windows:

| Verification Layer / 验证层 | Command / 命令 | Status / 结果 | Details / 实测详情 |
| --- | --- | --- | --- |
| Clean public tree: default host regressions (zero external vendor files) | `.\tests\run.ps1` | **PASS** (exit 0) | `test_control.c`, `test_motor_calibration.c`, `test_modules.c` (`/W4 /WX`), `test_sensors.c` (`/W4 /WX`) all passed using `tests/host/stm32f10x.h` |
| Clean public tree: all-black-stop host regressions (`TRACK_ALL_BLACK_IS_STOP=1`) | `.\tests\run.ps1 -AllBlackStop` | **PASS** (exit 0) | All control, motor calibration, module, and sensor suites passed without external vendor files |
| Clean public tree: 190-frame CSV sequence replay | `.\tests\run.ps1 -ReplayInput tests\course-demo.csv` | **PASS** (exit 0) | Generated `Build/replay-output.csv` (190 frames, final lost-line stop `stop=1`); software sequence replay only, not vehicle physics simulation |
| Pre-flight external dependency guard | `.\build.ps1` (before restore) | **PASS** (expected error) | Cleanly blocks build and directs user to `restore-external-deps.ps1` and `EXTERNAL_DEPENDENCIES.md` |
| Full ARMCC 5 firmware rebuild (after local restore of external deps) | `.\restore-external-deps.ps1` → `.\build.ps1` | **PASS** (exit 0) | Built `Build/Project.axf` and `Build/Project.hex`; RO: `16716 B (16.32 kB)`, RW: `6744 B (6.59 kB)`, ROM: `16784 B (16.39 kB)` |
| Intel HEX integrity & bit-for-bit equivalence check | `.\verify-hex.ps1` | **PASS** (exit 0) | `16784` data bytes; `SP=0x20001A58`; `reset=0x080001DD`; `SHA256=6378CF5C556BF58485AD1663BD21AD792EFAF02F90F009AB71DE3290E04D1E8A` (bit-for-bit identical to original project `VALIDATION.txt`, confirming zero behavioral change) |
| License & redistribution audit (public Git tree) | Automated scan | **PASS** | Zero ST SPL / ARM CMSIS / ST template (`stm32f10x_conf.h`, `stm32f10x_it.*`) / `OLED_Font.h` / `DebugConfig` files in Git history; 100% original MIT files |
| Hardware flashing & physical track run | — | **Not yet verified (真实硬件未实跑)** | No physical MCU flashing, ground calibration, road test, or competition run has been performed |

## How to Run Tests Locally / 本地运行测试方法

```powershell
# 1. Run PC host C tests directly out of the box (requires Visual Studio 2022 MSVC, no external vendor files needed)
.\tests\run.ps1
.\tests\run.ps1 -AllBlackStop
.\tests\run.ps1 -ReplayInput tests\course-demo.csv

# 2. Restore external vendor dependencies locally (see EXTERNAL_DEPENDENCIES.md), then build STM32 firmware (Keil MDK ARMCC 5)
.\restore-external-deps.ps1 -StSplRoot "<path-to-STM32F10x_StdPeriph_Lib_V3.5.0>" -OledFontPath "<path-to-OLED_Font.h>"
.\build.ps1
.\verify-hex.ps1
```
