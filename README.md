# STM32 四轮灰度循迹小车与模块化控制库 | STM32F103 Four-Wheel Line-Following Car & Modular Control Kit

[中文](#中文说明) | [English](#english-documentation)

---

## 中文说明

### 项目简介

本项目是一个基于 **STM32F103C8T6**（64 KB Flash / 20 KB SRAM）、标准外设库与 Keil MDK ARMCC 5 的四轮差速循迹小车工程，并附带一套可脱离硬件在 PC 端进行单元测试的模块化嵌入式 C 控制库（`Modules/`）。

### 硬件配置与默认接线

- **主控**：STM32F103C8T6（保留 SWD 调试接口，释放 JTAG 复用引脚 `PB3/PB4/PA15`）。
- **驱动**：两块 TB6612FNG 驱动四路直流电机，10 kHz PWM（TIM1 / TIM2），双路 `STBY` 硬件关断（`PA6/PA7`）。
- **循迹传感器**：HJ-XJ7 七路数字灰度传感器（默认深色/黑线输出高电平 `1`，可在 `Hardware/TrackConfig.h` 调整）。
- **交互**：128×64 I2C OLED（每次主循环最多刷新 1 个变化字符，防止阻塞 10 ms 控制周期）+ K1/K2 双按键。

| 功能 | 引脚 |
| --- | --- |
| A 左前：PWM / IN1 / IN2 | `PA2` / `PA4` / `PA5` |
| B 右前：PWM / IN1 / IN2 | `PA8` / `PB3` / `PB4` |
| C 左后：PWM / IN1 / IN2 | `PA3` / `PB8` / `PB9` |
| D 右后：PWM / IN1 / IN2 | `PA11` / `PB12` / `PB13` |
| 两块 TB6612 STBY | `PA6` / `PA7` |
| OLED SCL / SDA | `PB6` / `PB7` |
| K1（高有效）/ K2（低有效） | `PB5`（下拉）/ `PB10`（上拉） |
| 七路灰度 0～5（物理右到左） | `PB11`, `PC15`, `PC14`, `PC13`, `PA12`, `PA15` |
| 七路灰度 6（最左，v0.3 默认） | `PB1`（旧版兼容宏 `-DXC_LEGACY_PA10_GRAY7=1` 可切回 `PA10`） |
| 全双工串口 `USART1` TX / RX | `PA9` / `PA10`（3.3 V TTL，`115200 8N1`，接 `CP2102` / `HC-05`） |
| 预留电池 ADC（可选，默认关） | `PB0`（`ADC1_IN8`，`-DXC_ENABLE_BATTERY_ADC=1` 启用） |

> 完整连接框图、2S 7.4 V + 6 V 稳压供电、`STBY` 外接 `10 kΩ` 下拉电阻、灰度安装建议值与首次烧录操作手册见 [`docs/HARDWARE.md`](docs/HARDWARE.md)；分层采购清单（必买 / 推荐 / 可选）见 [`docs/PURCHASE-CHECKLIST.md`](docs/PURCHASE-CHECKLIST.md)；暂不实施项见 [`ROADMAP.md`](ROADMAP.md)。

### v0.3 实车调试准备特性

- **串口 Trace CSV 非阻塞导出**：停车后通过串口发送 `TRACE`（或 `DUMP`），按字节片导出与 `tools/diagnostics/index.html` 兼容的 16 列 CSV；同毫秒终态去重保证时间戳严格单调递增；发车或串口阻塞超时（200 ms）自动中止导出，不影响电机安全与冻结数据。
- **BenchDiag 单轮/单侧正反转架空调试**：默认关闭、须显式进入（`BENCH ON` 或按键入口）；支持左/右/单轮（`L/R/A/B/C/D`）正反转与停止、占空比硬上限（默认 `25%`）、单次脉冲限时（`1200 ms`）与通信超时（`1500 ms`）自动停机并拉低 `STBY`。
- **CmdTune 在线调参**：支持 `?`/`LIST`、`KP=`/`KI=`/`KD=`/`SPD=`、`RESET`/`DEFAULT`、`STOP`、`GO`；拒绝 `NaN`/`Inf`/越界/超长行，默认仅允许停车态改参，改参自动清空 PID 历史状态，默认不写 Flash。
- **GPIO 冲突编译期防呆 & STBY 启动保护**：`Ports/F103/BoardPins.h` 拦截 `PA10`、`PA0`、`PB0`、`PB1` 冲突配置（支持 `-DXC_LEGACY_PA10_GRAY7=1` 旧接线兼容）；`Motor_Init()` 后保持 `STBY` 拉低禁用，上电绝不自动行驶，并支持 `-DXC_SAFE_DEBUG_MODE=1` 低速调试预设（默认上限 `45%`）。
- **可选 2S 电池 ADC 与编码器闭环接口**：`Ports/F103/BatteryAdc.*` 面向 `2S 7.4 V`（满充 `8.4 V`）提供 `20 kΩ / 10 kΩ + 0.1 μF` 分压核算与滤波（默认关闭，不凭空假定欠压阈值）；`Modules/SpeedLoopIf.h` 预留未来编码器闭环接口，不改动基础车开环 PWM。

### v0.4 开源硬件载板与 3D 整车结构包

本项目现已从“纯固件仓库”扩展为 **固件 + 载板 PCB + 3D 机械结构** 完整开源工程（所有硬件设计均已完成静态数字校验，**实物打样、焊接、3D 打印试装与跑轨实测尚未执行**）：

| 载板 PCB（95 × 85 mm 双层） | 整车 3D 机械与线束（阶段 1–6） |
| :---: | :---: |
| ![PCB 合视图](hw-design/pcb/images/PCB-Combined-HD.png) | ![整车等轴测](hw-design/cad/views/LineCar_RealWire_isometric.png) |

- **载板 PCB 制造包**：[`hw-design/pcb/`](hw-design/pcb/README.md)（已通过 0 DRC / 0 短路断路复核的 Gerber、`188` 钻孔与原理图一致、原理图 PDF、1:1 A4 孔位试装图、CPL 与接线朝向图）。
- **整车 3D 机械与打印包**：[`hw-design/cad/`](hw-design/cad/README.md)（`146` 组件引用静态 **`0` 干涉**、**11/11** 单实体流形 3D 打印 STL、底盘/前叉加工 DXF、1:1 A4 试装图、`HJ-XJ7` 九芯防反接换序图、电源拓扑与 T1–T10 尼龙扎带理线表）。
- **完整 `.STEP` 交换模型**：因体积较大，全车与 11 件结构件 `.step` 源文件作为 GitHub Release 附件分发，保持 Git 仓库轻量清爽。

### 控制架构与核心特性

- **10 ms 非阻塞控制循环**（`User/main.c`）：真实毫秒节拍调度，不补发陈旧帧；按键防抖、运行故障锁存（`System/Runtime.c`）与 128 帧运行轨迹记录（`System/Trace.c`）。
- **完整 PID 控制器**（`System/PID.c`）：带超时重置（`max_interval_ms`）、微分一阶低通滤波、积分窗口与条件抗饱和（饱和时停止同向积分，允许反向退饱和）。
- **复杂路况规则**：三次快速采样 + 三帧多数滤波；短断线保持转向并限时寻线，超时自动停车；支持鱼骨主干优先、十字直行或全黑终点停车模式（`TRACK_ALL_BLACK_IS_STOP`）。
- **可扩展模块库**（`Modules/`）：包含 `Line7`、`Tracker`、`Drive`、`WheelPI`、`Odom`、`Gyro`、`Mpu6050`、`WitImu`、`Urm09`、`Vision`、`Servo`、`CmdTune`、`SafetyArbiter` 等独立 C 模块，附组合示例（`Examples/`）与详细手册（`docs/`）。

### 目录结构

```text
.
├── User/                    # 主入口 main.c 与中断处理
├── Hardware/                # 电机、PWM、七路灰度、OLED、按键驱动与配置
├── System/                  # PID、Delay、Runtime 监控与 Trace 记录
├── Modules/                 # 可复用模块化控制与传感器协议库
├── Examples/                # 模块调用与电赛组合模板
├── Ports/                   # 外设引脚与硬件适配层
├── tools/diagnostics/       # 零依赖离线 CSV 诊断可视化页（index.html / analysis.js / ui.js / style.css）
├── hw-design/                # v0.4 开源硬件：pcb/（双层载板 Gerber/原理图/1:1 孔位图）与 cad/（11 件 STL/DXF/接线图）
├── tests/                   # PC 端 C 单元测试（自带原创桩头 tests/host/stm32f10x.h）、CSV 回放、Node 诊断测试与 run.ps1
├── docs/                    # 调试手册、原理教学、硬件选型与采购清单
├── Project.uvprojx          # Keil MDK 工程文件（Target 1）
├── build.ps1 / verify-hex.ps1 / release.ps1 / restore-external-deps.ps1
├── .github/workflows/host-tests.yml
├── EXTERNAL_DEPENDENCIES.md # 外部厂商依赖（ST SPL / CMSIS / 字模）本地恢复与编译说明
├── TEST_RESULTS.md          # 真实编译与本机回归测试记录
├── THIRD_PARTY_NOTICES.md   # 外部第三方组件许可核查说明
├── CHANGELOG.md             # 版本变更日志
└── LICENSE                  # MIT 许可证（本公开仓库全部文件均为原创 MIT 代码与文档）
```

### 编译与测试

1. **PC 端本机 C 逻辑测试（开箱即跑，无需外部厂商库与硬件，需 Visual Studio 2022 MSVC）**：
   ```powershell
   .\tests\run.ps1
   .\tests\run.ps1 -AllBlackStop
   ```
   详细测试覆盖与固件占用见 [`TEST_RESULTS.md`](TEST_RESULTS.md)，快速接线与上手步骤见 [`START-HERE.md`](START-HERE.md)。
2. **Keil MDK 目标固件编译（需先按 [`EXTERNAL_DEPENDENCIES.md`](EXTERNAL_DEPENDENCIES.md) 在本地恢复外部依赖）**：
   - 因 ST STM32F10x 标准外设库 V3.5.0（`STSW-STM32054`）、ARM CMSIS V1.30、ST 模板文件（`stm32f10x_conf.h`/`stm32f10x_it.*`）及未确认许可的 `OLED_Font.h` 字模均非 OSI 开源协议，本公开仓库不直接再分发上述文件（已列入 `.gitignore`）。
   - 从 ST 官网下载 `STSW-STM32054` 并按 [`EXTERNAL_DEPENDENCIES.md`](EXTERNAL_DEPENDENCIES.md) 运行 `.\restore-external-deps.ps1` 恢复外部依赖后，即可用 Keil uVision 5 打开 `Project.uvprojx`（目标 `Target 1`）编译，或在 PowerShell 运行：
     ```powershell
     .\build.ps1
     .\verify-hex.ps1
     ```

### 离线诊断与 PID 调参快速上手（v0.2）

- **打开工具**：用浏览器直接打开本地文件 `tools/diagnostics/index.html`（离线、无需联网或安装依赖），选择一个 CSV 并手动标注来源。
- **生成回放输出**（两条命令都会覆盖同一个 `Build/replay-output.csv`，**对比前请先各自复制出来**）：
  ```powershell
  .\tests\run.ps1 -ReplayInput tests/course-demo.csv
  Copy-Item Build/replay-output.csv Build/course-demo-output.csv
  .\tests\run.ps1 -ReplayInput tests/diag-replay-sample.csv
  Copy-Item Build/replay-output.csv Build/diag-sample-output.csv
  node --test tests/diagnostics.test.cjs
  ```
- **CSV 来源**：`tests/course-demo.csv`、`tests/diag-replay-sample.csv` 为软件模拟序列，非实车采集；`Trace` 格式结构本身不证明实车采集，须结合实验记录确认来源。
- **列的区别**：回放**输入**只有原始图样（`time_ms,pattern[,action,...]`）；回放**输出**多出 `p,i,d` 与带符号 `left_pwm/right_pwm`；`Trace` 导出**不含** PID 各项（缺失字段在界面显示为“不可得”，绝不填 0）。时间为 `uint32` 毫秒，PWM 单位为占空比百分点，`pattern` 为 7 位十六进制。
- **注意**：全 0 图样只是“可能丢线”的提示，不等于停车原因（以 `stop` 列为准）；`|PWM|=100` 仅表示命令到达上限，不代表实测电机饱和；不同运行的指标仅在来源和类型一致且测试条件受控时才可比较。本工具与回放不含任何实车结论。
- **数据流**：
  ```text
  七路灰度 -> 滤波 / 误差 -> PID + Tracker -> 电机 PWM
                  \-> Trace 记录（不含 PID 项）
  Steps 动作（仅动作模式）-> 电机 PWM
  ```
- **PID 调参**：先 Ki=Kd=0，从小 Kp 起调到刚好跟线、开始轻微摆动，再回退一些；摆动或过冲时加 Kd；稳态长期偏向一侧再少量加 Ki（积分有窗口与限幅）。每次只改一个参数，并保持同样的线路、电量和速度后再比较。
- **许可与依赖**：全部文件为 [MIT](LICENSE)；ST SPL / CMSIS / 字模等外部依赖见 [`EXTERNAL_DEPENDENCIES.md`](EXTERNAL_DEPENDENCIES.md) 与 [`THIRD_PARTY_NOTICES.md`](THIRD_PARTY_NOTICES.md)，诊断工具与回放不需要它们。
- **PID 异常保护说明**：`PID_Compute` 遇到非有限输入、非法配置或中间项溢出（NaN/Inf）时会清空 PID 内部状态并返回零修正量（`0.0f`），在配置有效时于下一有效采样恢复；**注意：返回零修正量仅表示转向修正为 0，不等同于电机关断**（电机停转仍由基础速度、`Tracker` 停车逻辑与 `SafetyArbiter` 控制）。软件验证结果见 [`TEST_RESULTS.md`](TEST_RESULTS.md)，真实硬件实验尚未执行。

### 已知限制与未来计划

- **已知限制**：
  - 当前基础车体无编码器、摄像头与 IMU，速度数值为 PWM 占空比，非闭环真实车速。
  - 已完成 ARMCC 5 固件编译与 PC 端全套逻辑/模块/CSV 回放测试，**尚未完成实车烧录与赛道实跑验证**。
  - `Hardware/CountSensor.c` 与 `System/Timer.c` 为保留参考模板，未加入默认编译目标。
- **未来计划**：
  - 完整路线图与暂不实施项（IMU 闭环、编码器速度闭环、自动整定、PCB、GCC/CMake、原创字模、无线遥测）见 [`ROADMAP.md`](ROADMAP.md)。
  - 实车烧录、地面灰度阈值标定、架空点动与实跑 PID 参数记录（均待实测）。

### 开源协议与外部依赖声明

- 本公开仓库的全部源码、测试、脚本与文档均采用 [MIT License](LICENSE) 开源（Copyright © 2026 zj）。
- 非 OSI 许可的厂商外设库（ST STM32F10x SPL V3.5.0 / ARM CMSIS V1.30 / ST 模板文件）及未确认授权的 8×16 OLED 点阵字模表已作为外部依赖剥离，不随仓库再分发；本地恢复与编译步骤详见 [`EXTERNAL_DEPENDENCIES.md`](EXTERNAL_DEPENDENCIES.md) 与 [`THIRD_PARTY_NOTICES.md`](THIRD_PARTY_NOTICES.md)。

---

## English Documentation

### Overview

An **STM32F103C8T6** four-wheel differential-drive line-following car firmware (Keil MDK / ARMCC 5) paired with a portable, host-testable modular C library (`Modules/`) for robotics competitions and embedded control learning.

### Hardware & Key Features

- **MCU & Actuators**: STM32F103C8T6 (64 KB Flash / 20 KB SRAM), dual TB6612FNG motor drivers (10 kHz PWM + `PA6/PA7` STBY hardware cutoff kept LOW until explicit start; external `10 kΩ` pull-down required for power-up reset window), 7-channel HJ-XJ7 digital grayscale array (`3.3 V`, probe 7 remapped to `PB1` by default; `-DXC_LEGACY_PA10_GRAY7=1` preserves legacy `PA10`), 128×64 OLED, 2 push buttons, and `USART1` (`PA9/PA10`, `115200 8N1`).
- **v0.3 Bench-Readiness Features**: Non-blocking post-stop `TRACE` CSV export (compatible with `tools/diagnostics/index.html`), `BenchDiag` signed L/R/single-wheel jog with duty/pulse/comm-timeout caps (off by default), `CmdTune` stopped-only online PID/speed tuning with `NaN`/`Inf`/range rejection and `RESET` (no Flash write), compile-time GPIO conflict `#error` guards (`Ports/F103/BoardPins.h`), safe low-speed build flag (`-DXC_SAFE_DEBUG_MODE=1`), optional 2S `7.4 V` ADC battery divider module (`-DXC_ENABLE_BATTERY_ADC=1`, disabled by default with no invented cutoff threshold), and future encoder speed-loop interface (`Modules/SpeedLoopIf.h`). See [`docs/HARDWARE.md`](docs/HARDWARE.md), [`docs/PURCHASE-CHECKLIST.md`](docs/PURCHASE-CHECKLIST.md), and [`ROADMAP.md`](ROADMAP.md).
- **Control Architecture**: Deterministic 10 ms foreground control step (`User/main.c`), full PID with derivative low-pass filter and conditional anti-windup (`System/PID.c`), 3-frame majority sensor filtering, fault latching (`System/Runtime.c`), and 128-frame trace buffer (`System/Trace.c`).
- **Modular C Kit (`Modules/`)**: Independent, host-compiled modules for tracking, odometry, wheel PI, MPU6050/WitIMU, URM09 ultrasonic, binary vision framing, servo control, serial CLI tuning, and safety arbitration.

### Open-Source Carrier PCB & 3D CAD Package (v0.4)

The repository now includes both the **custom 2-layer carrier PCB** (`94.996 × 84.9884 mm`, DRC `0` errors, Gerber-verified `0` shorts/opens/islands, `188` drills) and the **full-car 3D mechanical CAD package** (`146` refs, `0` static interferences, `11/11` single-solid manifold STLs, DXF deck/fork drawings, 1:1 A4 drill sheets, `HJ-XJ7` 9-pin crossover diagram, and power harness / zip-tie guide):

- Carrier PCB package: [`hw-design/pcb/README.md`](hw-design/pcb/README.md)
- 3D Mechanical & STL package: [`hw-design/cad/README.md`](hw-design/cad/README.md)
- Full `.STEP` CAD sources are distributed via GitHub Release assets to keep the Git history lightweight.
- **Verification boundary**: All PCB/CAD checks are digital/static verifications; physical PCB fabrication, 3D printing, assembly, power-on, and track runs are **not yet verified**.

### Build & Host Unit Tests

- **Host C unit tests (out of the box, zero external vendor files, Visual Studio 2022 MSVC)**:
  ```powershell
  .\tests\run.ps1
  .\tests\run.ps1 -AllBlackStop
  ```
- **Firmware build (Keil MDK ARMCC 5)**: Non-OSI vendor dependencies (`Library/`, `Start/`, ST template files `User/stm32f10x_conf.h` / `stm32f10x_it.*`, and `Hardware/OLED_Font.h`) are intentionally excluded from this public repository. Follow [`EXTERNAL_DEPENDENCIES.md`](EXTERNAL_DEPENDENCIES.md) to restore them locally via `.\restore-external-deps.ps1`, then open `Project.uvprojx` (`Target 1`) or run `.\build.ps1` and `.\verify-hex.ps1`.
- See [`TEST_RESULTS.md`](TEST_RESULTS.md) for verified build footprint (16.39 kB ROM) and test coverage.

### Offline Diagnostics & PID Tuning Quick Start (v0.2)

- **Open the tool**: open `tools/diagnostics/index.html` locally in a browser (offline, no dependencies), pick a CSV and label its source manually.
- **Replay commands** (both overwrite the same `Build/replay-output.csv`; **copy each output before comparing**):
  ```powershell
  .\tests\run.ps1 -ReplayInput tests/course-demo.csv
  Copy-Item Build/replay-output.csv Build/course-demo-output.csv
  .\tests\run.ps1 -ReplayInput tests/diag-replay-sample.csv
  Copy-Item Build/replay-output.csv Build/diag-sample-output.csv
  node --test tests/diagnostics.test.cjs
  ```
- **CSV sources**: `tests/course-demo.csv` and `tests/diag-replay-sample.csv` are software-simulated sequences, not hardware captures; a `Trace` schema alone does not prove physical hardware capture and must be confirmed against bench/track notes.
- **Columns**: replay **INPUT** holds raw patterns only (`time_ms,pattern[,action,...]`); replay **OUTPUT** adds `p,i,d` and signed `left_pwm/right_pwm`; a **Trace** export has **no** PID terms (missing fields render as unavailable, never coerced to `0`). Time is `uint32` ms, PWM is duty-percent points, `pattern` is 7-bit hex.
- **Caveats**: an all-zero pattern is only an advisory, not a stop reason (see the `stop` column); `|PWM|=100` means the command reached its ±100 limit, not measured motor saturation; compare metrics across runs only for matching data kinds/sources under controlled, identical conditions. No hardware conclusions are made.
- **Data flow**:
  ```text
  7 sensors -> filter / error -> PID + Tracker -> motor PWM
                  \-> Trace record (no PID terms)
  Steps actions (action modes only) -> motor PWM
  ```
- **PID tuning**: start with Ki=Kd=0 and raise Kp until the car follows with slight oscillation, then back off; add Kd against overshoot; add a little Ki only for persistent one-sided offset (integral is windowed and limited). Change one parameter at a time under the same track, battery and speed.
- **License & dependencies**: all files are [MIT](LICENSE); vendor dependencies (ST SPL / CMSIS / font) are listed in [`EXTERNAL_DEPENDENCIES.md`](EXTERNAL_DEPENDENCIES.md) and [`THIRD_PARTY_NOTICES.md`](THIRD_PARTY_NOTICES.md); the diagnostics tool and replay do not need them.
- **PID nonfinite guard note**: `PID_Compute` resets internal PID state and returns zero steering correction (`0.0f`) on NaN/Inf inputs, nonfinite config, or intermediate term overflow, recovering on the next valid sample when config is valid. **Note: returning zero correction is not motor shutoff** (motor stopping remains governed by base speed, `Tracker` stop logic, and `SafetyArbiter`). See [`TEST_RESULTS.md`](TEST_RESULTS.md) for software verification status; physical hardware tests are not yet performed.

### Known Limitations & Roadmap

- **Limitations**: Open-loop PWM speed control on the base chassis (encoders are reserved via `Ports/F103/EncoderIO` + `Modules/SpeedLoopIf.h`); software builds, pin-conflict guards, and host regressions pass, while **on-hardware flashing and physical track runs are not yet verified**.
- **Roadmap**: See [`ROADMAP.md`](ROADMAP.md) for physical test milestones and deferred items (IMU control, encoder closed-loop PID, auto-tuning, custom PCB, GCC/CMake build, original OLED font, advanced telemetry).

### License & External Dependencies

- All files in this public repository are original work licensed under the [MIT License](LICENSE) (Copyright © 2026 zj).
- Non-OSI vendor libraries (STMicroelectronics STM32F10x SPL V3.5.0, ARM CMSIS V1.30, ST template files) and unverified OLED font bitmaps are excluded as external dependencies; see [`EXTERNAL_DEPENDENCIES.md`](EXTERNAL_DEPENDENCIES.md) and [`THIRD_PARTY_NOTICES.md`](THIRD_PARTY_NOTICES.md).
