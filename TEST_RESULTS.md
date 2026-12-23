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

## 3. Unverified Physical Hardware Test Plan / 尚未执行的真实硬件实验（全部待实测）

以下实体小车实验**均未执行**，须在实际烧录与安全架空环境下逐项完成并另行记录：

| 序号 | 硬件实验项目 | 当前状态 |
| :---: | --- | --- |
| 1 | STM32F103C8T6 固件烧录与上电复位源核对 | **待实测（Not Verified）** |
| 2 | 架空车轮逐轮点动（`BenchDiag`）检查电机位置与正反转方向 | **待实测（Not Verified）** |
| 3 | 双键急停（K1+K2）与离地/丢线自动停车功能检查 | **待实测（Not Verified）** |
| 4 | 实际赛道地面黑白对比度下的七路灰度传感器阈值标定 | **待实测（Not Verified）** |
| 5 | 低速赛道直线与弯道试跑验证 | **待实测（Not Verified）** |
| 6 | 实体小车 PID 参数（Kp / Kd / Ki）逐步调试与记录 | **待实测（Not Verified）** |
| 7 | 停车后导出真实固件 `Trace` CSV 并使用 `tools/diagnostics/index.html` 分析 | **待实测（Not Verified）** |

---

## 4. How to Run Tests Locally / 本地运行测试方法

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
