# Test & Verification Results / 测试与验证记录

## Verification Boundary / 验证边界声明

- **软件验证已通过（Software Verification: PASS）**：已完成 v1.0.1 公开版基线验证及 v0.2 诊断分支（`feature/v0.2-diagnostics`）的全部软件级验证，包括默认模式与全黑停车模式两套本机 MSVC C11 回归测试、离线诊断 CSV 解析 Node.js 测试、190 帧与 14 帧软件序列回放逐字节一致性核对、隔离恢复外部依赖后的 Keil MDK ARMCC 5 固件构建与 Intel HEX 校验，以及 Chrome 断网 `file://` 桌面与 390 px 模拟窄屏界面测试。
- **执行与复核说明（Execution & Audit Provenance）**：下表中 v0.2 阶段四的主机回归、Node.js 测试、软件回放、ARMCC 5 隔离构建与 Chrome 浏览器测试由 **Codex** 执行并产出日志与截图，由 **Antigravity** 接手逐项核查原始日志、回放文件 SHA-256 及截图，未重复宣称由 Antigravity 重跑上述继承测试。
- **真实硬件未实跑（Physical Hardware & Track Run: NOT VERIFIED）**：当前**尚未执行任何实体小车硬件实验**；基础车体无编码器，速度指令为开环 PWM 占空比，所有离线诊断与 CSV 回放均不构成实车或竞赛验证结论。

---

## 1. Historical Baseline Verification (v1.0.1, commit `bc88d0a`, 2026-12-23)

Target: `Visual Studio 2022 MSVC (C11)` (pure-MIT tree, zero external vendor files) + `Target 1 / STM32F103C8 / Keil MDK ARMCC 5` (after local restoration via `restore-external-deps.ps1`) on Windows:

| Verification Layer / 验证层 | Command / 命令 | Status / 结果 | Details / 实测详情 |
| --- | --- | --- | --- |
| Clean public tree: default host regressions | `.\tests\run.ps1` | **PASS** (exit 0) | `test_control.c`, `test_motor_calibration.c`, `test_modules.c` (`/W4 /WX`), `test_sensors.c` (`/W4 /WX`) passed using `tests/host/stm32f10x.h` |
| Clean public tree: all-black-stop host regressions | `.\tests\run.ps1 -AllBlackStop` | **PASS** (exit 0) | All suites passed with `TRACK_ALL_BLACK_IS_STOP=1` and zero external vendor files |
| Clean public tree: 190-frame CSV sequence replay | `.\tests\run.ps1 -ReplayInput tests\course-demo.csv` | **PASS** (exit 0) | Generated `Build/replay-output.csv` (190 frames, final `stop=1`); software sequence replay only |
| Pre-flight external dependency guard | `.\build.ps1` (before restore) | **PASS** (expected block) | Cleanly blocks build and points to `restore-external-deps.ps1` and `EXTERNAL_DEPENDENCIES.md` |
| Baseline ARMCC 5 firmware rebuild (local restore) | `.\restore-external-deps.ps1` → `.\build.ps1` | **PASS** (exit 0) | Built `Build/Project.axf` and `Build/Project.hex`; RO `16716 B`, RW `6744 B`, ROM `16784 B (16.39 kB)` |
| Baseline Intel HEX verification | `.\verify-hex.ps1` | **PASS** (exit 0) | `16784` data bytes; `SP=0x20001A58`; `reset=0x080001DD`; `SHA256=6378CF5C556BF58485AD1663BD21AD792EFAF02F90F009AB71DE3290E04D1E8A` |
| Pure-MIT license & redistribution audit | Automated tree scan | **PASS** | Zero ST SPL / ARM CMSIS / ST template (`stm32f10x_conf.h`, `stm32f10x_it.*`) / `OLED_Font.h` / `DebugConfig` files in Git history |

---

## 2. v0.2 Diagnostics Branch Software Verification (`feature/v0.2-diagnostics`, 2026-12-23)

> 以下 5 类 v0.2 软件验证均由 **Codex** 执行，由 **Antigravity** 逐项复核原始日志、哈希与截图证据；收尾阶段仅同步文档，未改动任何 C/JS/HTML/CSS 源码。

### 2.1 本轮主机软件回归（Host C & Node.js Regressions）

| Verification Layer / 验证层 | Command / 命令 | Status / 结果 | Details / 核实详情（Codex 执行，Antigravity 复核日志） |
| --- | --- | --- | --- |
| MSVC host regressions (default mode) | `.\tests\run.ps1` | **PASS** | `test_control.c`（含新增 `TestPIDNonFinite`：拒绝非有限输入、配置值与项溢出并在有效配置下复位恢复）、`test_motor_calibration.c`、`test_modules.c`、`test_sensors.c` 全部 PASS |
| MSVC host regressions (all-black-stop mode) | `.\tests\run.ps1 -AllBlackStop` | **PASS** | 全套 4 组 C 回归在 `TRACK_ALL_BLACK_IS_STOP=1` 下全部 PASS，含 `TestPIDNonFinite` |
| Offline diagnostics CSV parser tests | `node --test tests/diagnostics.test.cjs` | **PASS** (`11/11`, `72.2 ms`) | 覆盖导出契约、真实样例 `tests/course-demo.csv` 与 `tests/diag-replay-sample.csv`、基础/扩展回放输出、`uint32` Trace 时间戳回绕、空值与 `0` 严格区分、非法表头/列数/范围/时序拒收 |

### 2.2 本轮软件回放（Deterministic Software Sequence Replay）

| Replay Input / 回放输入 | Output Size / 字节数 | Determinism Check / 逐字节一致性（Antigravity 复核 SHA-256） | Notes / 说明 |
| --- | --- | --- | --- |
| `tests/course-demo.csv`（190 帧基础回放输入） | `8459 B` | **PASS**（基线、重复运行与 PID 非有限保护修复后逐字节一致，`SHA256=DDCA8B6C22D1CA6E7DBE83D6698D5648B852415000733A8081ECD71FC9022C60`） | 仅验证确定性软件序列控制输出，非车辆物理仿真 |
| `tests/diag-replay-sample.csv`（14 帧扩展回放输入） | `1018 B` | **PASS**（基线、重复运行与 PID 非有限保护修复后逐字节一致，`SHA256=EB2CAA9507D4B71AA530E4C0375C89BF5291ACF6D35BB274FF6ADF9B27B815FF`） | 样例为软件模拟输入，非实车采集数据 |

### 2.3 本轮固件构建与 Intel HEX 校验（Isolated ARMCC 5 Firmware Build & HEX Check）

| Verification Layer / 验证层 | Status / 结果 | Details / 核实详情（Codex 隔离构建，Antigravity 复核日志） |
| --- | --- | --- |
| Keil MDK ARMCC 5 隔离恢复依赖并构建 | **PASS** | 成功生成 `Build/Project.axf` 与 `Build/Project.hex`（在仓库外隔离副本中恢复外部依赖构建，公开仓库未混入任何外部厂商库或构建产物） |
| Intel HEX 校验（`verify-hex.ps1`） | **PASS** | `17124` data bytes；`SP=0x20001A58`；`reset=0x080001DD`；`SHA256=9B96618031A8B92E05465F1B7FAFD9FA9F4D3D470211B42FE1D36C02A65168F0`（较 v1.0.1 基线 `16784 B` 增加 `340 B`，对应 `System/PID.c` 新增非有限值与溢出保护逻辑） |

### 2.4 本轮浏览器及模拟窄屏测试（Offline Browser & 390 px Mobile Layout）

| Verification Layer / 验证层 | Environment / 环境 | Status / 结果 | Details / 核实详情（Codex 执行，Antigravity 复核日志与截图） |
| --- | --- | --- | --- |
| 离线 `file://` 诊断页面端到端测试 | Chrome `159.0.8154.108`（断网 `file://`） | **PASS**（零控制台/页面异常） | 验证导入真实原始输入与回放输出 CSV、误差/有符号 PWM/PID 原始分量 SVG 图表、坏 CSV 解析错误隔离（不破坏已有视图）、合成 Trace `uint32` 时间戳回绕告警、双文件同类对比及 `390 px` 模拟窄屏布局 |

### 2.5 本轮收尾隐私、许可与差异核查（Antigravity 本轮执行）

| Check / 核查项 | Status / 结果 | Details / 说明 |
| --- | --- | --- |
| 隐私、绝对路径、第三方库与构建产物扫描 | **PASS** | 零个人邮箱/本地绝对路径/外部 CDN 链接；无 `Library/`、`Start/`、`OLED_Font.h`、`stm32f10x_conf.h`、`stm32f10x_it.*`、`Build/`、固件二进制、截图或私有日志混入暂存区 |
| Git 空白与暂存差异检查 | **PASS** | `git diff --check` 与 `git diff --cached --check` 无异常 |

---

## 3. v0.3 Bench-Readiness Branch Verification (`feature/v0.3-bench-readiness`, 2026-12-24)

> 以下 v0.3 全部软件级验证均由 **Antigravity** 在原生 Windows 环境下实跑产出（Visual Studio 2022 MSVC C11 + Node.js + Keil MDK ARMCC 5 隔离临时副本），公开仓库未混入任何外部厂商库或构建产物。

### 3.1 Host Regressions, Pin-Conflict Guards, Replay & Node Diagnostics

| Verification Layer / 验证层 | Command / 命令 | Status / 结果 | Details / 实测详情 |
| --- | --- | --- | --- |
| Default MSVC host regressions | `.\tests\run.ps1` | **PASS** (exit 0) | 涵盖默认、`XC_LEGACY_PA10_GRAY7=1`、`XC_SAFE_DEBUG_MODE=1` 三套 `test_control.c`（含 `TestV03Integration`：上电 `STBY` 拉低、无自动启动、按键/串口 `BenchDiag` 正反转与超时停机、`CmdTune` `NaN/Inf`/越界/超长拒收与运行态锁定、`Trace` 同毫秒去重与非阻塞分片导出、TX 卡死超时中止、`BatteryAdc` 2S 分压核算与默认禁用欠压阈值）、`test_motor_calibration.c`、`test_modules.c` (`/W4 /WX`)、`test_sensors.c` (`/W4 /WX`) |
| All-black-stop host regressions | `.\tests\run.ps1 -AllBlackStop` | **PASS** (exit 0) | 全套 3 组控制测试 + 7 项冲突负例 + 模块/传感器测试在 `TRACK_ALL_BLACK_IS_STOP=1` 下全部 PASS |
| Compile-time GPIO pin conflict guards | Embedded in `.\tests\run.ps1` | **PASS** (`7/7` rejected) | 7 组冲突配置（`PA10` 旧版+串口、`PA10` 旧版+`USART1_RX`、全双工+仅 RX、`PA0` 灰度 7+单相编码器、`PB1` 灰度 7+AB 双相、`PB0` ADC+`SignalIO`、`PB1` ADC+灰度 7 `PB1`）全部按预期触发 `#error` 编译失败 |
| 190-frame replay determinism | `.\tests\run.ps1 -ReplayInput tests/course-demo.csv` | **PASS** (exit 0) | `8459 B`，`SHA256=DDCA8B6C22D1CA6E7DBE83D6698D5648B852415000733A8081ECD71FC9022C60`（与 v0.2 基线逐字节一致；软件模拟序列，非实车数据） |
| 14-frame extended replay determinism | `.\tests\run.ps1 -ReplayInput tests/diag-replay-sample.csv` | **PASS** (exit 0) | `1018 B`，`SHA256=EB2CAA9507D4B71AA530E4C0375C89BF5291ACF6D35BB274FF6ADF9B27B815FF`（与 v0.2 基线逐字节一致；软件模拟序列，非实车数据） |
| Node diagnostics CSV tests (incl. v0.3 firmware Trace dump) | `node --test tests/diagnostics.test.cjs` | **PASS** (`12/12`, `72.76 ms`) | 新增第 12 项实测：直接解析 `test_v03_integration.c` 运行时由固件 `Trace` + `SerialIO` 导出的 `Build/v03-firmware-trace.csv` 并通过契约/时序/停车汇总校验 |

### 3.2 Isolated Keil MDK ARMCC 5 Multi-Config Firmware Builds & HEX Verification

所有编译均在仓库外的临时隔离副本中恢复本地外部依赖后完成，结束后已删除临时目录。

| Config / 配置 | Build Defines | ROM / RAM (vs 64 kB / 20 kB) | `verify-hex.ps1` / 结果 |
| --- | --- | --- | --- |
| **Config 1: v0.3 Default**（串口 + `PB1` 灰度 7 + `BenchDiag` + `CmdTune` + `Trace`，ADC 关） | 默认（无额外宏） | RO `29924 B`, RW+ZI `7824 B (7.64 kB)`, ROM **`30008 B (29.30 kB)`** | **PASS**；`SP=0x20001E90`; `reset=0x080001F9`; `SHA256=3C3DD41CE2AFF1FD90EE57474E09A030A2E4B8A49A1538BEB24D8C6D62322813` |
| **Config 2: Legacy `PA10` Compatibility**（保留旧接线、关串口） | `XC_LEGACY_PA10_GRAY7=1` | RO `18720 B`, RW+ZI `7552 B (7.38 kB)`, ROM **`18804 B (18.36 kB)`** | **PASS**（0 warnings, 0 errors）；`SP=0x20001D80`; `reset=0x080001DD`; `SHA256=DC2E87D66E4D4A6572D7005A352FD584DDA2E1E51363321FA83476D4965F0DB0` |
| **Config 3: Safe Debug + Battery ADC Enabled**（限速 `45%` + 2S ADC `PB0`） | `XC_SAFE_DEBUG_MODE=1,XC_ENABLE_BATTERY_ADC=1` | RO `31140 B`, RW+ZI `7848 B (7.66 kB)`, ROM **`31224 B (30.49 kB)`** | **PASS**；`SP=0x20001EA8`; `reset=0x080001F9`; `SHA256=B3A76351D8781369DB5CA33EAE0B181B6766336B8A922CCFA6DD5A71769C3636` |
| **Config 4: Full Module Suite (`tests/check-arm.ps1`)** | 共存模板 / 单 TB6612 | 40 源码 + 3 编码器模式 PASS；`MainLoopTemplate` ROM `28752 B (28.08 kB)` / RW+ZI `7776 B (7.59 kB)`；`BaseSingleTB6612` ROM `18184 B (17.76 kB)` / RW+ZI `6904 B (6.74 kB)` | **PASS** |
| **Config 5: ARMCC 5 Pin Conflict Guard** | `XC_LEGACY_PA10_GRAY7=1,XC_ENABLE_SERIAL_CONSOLE=1` | — | **PASS**（按预期失败，exit `1`，报错 `Pin conflict on PA10`） |

---

## 4. v0.4 Open-Source Hardware PCB & CAD Static Verification (`feature/v0.4-hardware-cad`, 2026-12-26)

> 本节仅记录静态数字制造文件与 CAD 几何校验结果；**实物打样、焊接、3D 打印试装、通电与赛道实跑均尚未执行（Not Verified）**。

| Verification Layer / 验证层 | Target / 对象 | Status / 结果 | Details / 实测详情 |
| --- | --- | --- | --- |
| Carrier PCB netlist & schematic ERC | `hw-design/pcb/`（`30` 器件 / `141` 焊盘） | **PASS** | 原理图与 PCB 全部 141 个电气焊盘逐一匹配；ERC `0` 错误 / `2` 说明性警告（预留 `NRST`、占位编号）；PCB DRC `0` 错误 |
| Carrier PCB Gerber geometry & drills | `Gerber-STM32_LineCar_v03_Carrier.zip` | **PASS** | `94.996 × 84.9884 mm` 双层，`188` 孔（含 `4× 3.2004 mm` NPTH）；`0` 短路 / `0` 开路 / `0` 孤立铜片；顶/底层最小异网间距 `7.0017 / 7.0042 mil`；`SHA256=572b000e85c39d33db66490a237455217f3b7bf438024a304f2a5a6d199e9639` |
| Carrier PCB A4 1:1 drill sheet | `Drill-Test-1to1-A4.pdf` | **PASS** | 横纵 `50.00 mm` 标尺，188 孔中心与孔径匹配 Excellon 钻孔文件 |
| Full-car 3D CAD static interference | `LC_00_LineCar_v03`（含多芯彩线、扎带、紧凑云台） | **PASS** | `rebuild=True`、`total=146`、`top=7`、`unique=69`、`missing=0`、`errors=0`、**`interferences=0`**、`STEP ok=True (e=0, w=0)` |
| Chassis & fork DXF fabrication check | `01_Deck_3mm_rev2.dxf` / `02_HJXJ7_Fork_3mm_rev2.dxf` | **PASS** | 底盘 51 环（最小筋宽 `2.850 mm`）、前叉 9 环（最小筋宽 `2.450 mm`）、PCB 188 钻孔对照偏差 `0.0 mm` |
| 3D-printable STL manifold check | `hw-design/cad/3d-print-stl/*.stl`（11 件） | **PASS** (`11/11`) | 全部 `solids=1`、`manifold=True`、`non_manifold_edges=0`（总大小 `1.59 MB`） |

---

## 5. Unverified Physical Hardware Test Plan / 尚未执行的真实硬件实验（全部待实测）

以下实体小车实验**均未执行**，须在实际烧录与安全架空环境下逐项完成并另行记录：

| 序号 | 硬件实验项目 | 当前状态 |
| :---: | --- | --- |
| 1 | 空载稳压校准（6 V ≥4 A 电机稳压、5 V 逻辑稳压）与 `PA6/PA7` `10 kΩ` 下拉电阻核查 | **待实测（Not Verified）** |
| 2 | STM32F103C8T6 固件烧录（建议先用 `XC_SAFE_DEBUG_MODE=1`）与上电复位源核对 | **待实测（Not Verified）** |
| 3 | 架空车轮逐轮点动（`BenchDiag` 按键/串口正反转、限时与通信超时停机） | **待实测（Not Verified）** |
| 4 | 双键急停（K1+K2）、串口 `STOP` 与离地/丢线自动停车功能检查（含 `STBY` 实测拉低） | **待实测（Not Verified）** |
| 5 | 实际赛道地面黑白对比度下的七路灰度传感器（`3.3 V`，探头 7 `PB1`）阈值标定与安装尺寸实测 | **待实测（Not Verified）** |
| 6 | 低速赛道直线/弯道试跑、`CmdTune` 在线调参（含 `NaN/Inf`/越界拒收）及 PID 参数记录 | **待实测（Not Verified）** |
| 7 | 停车后通过 `TRACE` 导出真实固件 CSV 并使用 `tools/diagnostics/index.html` 分析 | **待实测（Not Verified）** |
| 8 | （可选）焊接 `20 kΩ / 10 kΩ + 0.1 μF` 分压电路后启用 `XC_ENABLE_BATTERY_ADC=1` 并万用表标定 | **待实测（Not Verified）** |

---

## 6. How to Run Tests Locally / 本地运行测试方法

```powershell
# 1. Run PC host C tests directly out of the box (requires Visual Studio 2022 MSVC, zero external vendor files)
.\tests\run.ps1
.\tests\run.ps1 -AllBlackStop
.\tests\run.ps1 -ReplayInput tests\course-demo.csv
.\tests\run.ps1 -ReplayInput tests\diag-replay-sample.csv

# 2. Run offline diagnostics CSV parser unit tests (requires Node.js 18+)
node --test tests/diagnostics.test.cjs

# 3. Open the offline diagnostics viewer locally in any modern browser (no network or build step required)
#    tools/diagnostics/index.html

# 4. Restore external vendor dependencies locally (see EXTERNAL_DEPENDENCIES.md), then build STM32 firmware (Keil MDK ARMCC 5)
.\restore-external-deps.ps1 -StSplRoot "<path-to-STM32F10x_StdPeriph_Lib_V3.5.0>" -OledFontPath "<path-to-OLED_Font.h>"
.\build.ps1
.\verify-hex.ps1
```
