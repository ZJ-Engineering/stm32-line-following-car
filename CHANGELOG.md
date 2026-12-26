# Changelog / 更新日志

All notable changes to this project will be documented in this file.

## [v0.4.0] - 2026-12-26

> **状态说明 / Release Note**：`v0.4.0` 为公开仓库新增 **开源硬件载板 PCB 与 3D 整车机械结构包**（`hw-design/`），所有固件源码与 `v0.3.0` 逻辑保持不变。PCB Gerber 连通性/间距、网表一致性、CAD 静态零干涉（`146` 引用 / `0` 干涉）与 `11/11` 3D 打印 STL 流形校验均已通过；**实物打样、焊接、3D 打印试装、通电与赛道实跑尚未执行（Not Verified）**。

### Added / 新增
- **Carrier PCB manufacturing package (`hw-design/pcb/`)**: Added verified 2-layer `94.996 × 84.9884 mm` carrier board Gerber ZIP (`SHA-256: 572b000e85c39d33db66490a237455217f3b7bf438024a304f2a5a6d199e9639`), schematic PDF, 1:1 A4 drill test sheet (`50.00 mm` calibration rulers, `188` drills matched), CPL reference CSV, HD board previews, wiring orientation diagram, and safety/bring-up README.
- **Full-car 3D mechanical CAD package (`hw-design/cad/`)**: Added `11` single-solid manifold 3D-printable STL parts (`1.59 MB` total, covering Stage 1 chassis/clamps/KCD1 switch box/Mini fuse clip/WAGO 221-413 holder and Stage 4–6 expansion mounts/top deck/compact 2-DOF gimbal), `3 mm` deck & fork fabrication DXFs, 1:1 A4 deck/fork drill sheet, `HJ-XJ7` 9-pin anti-reverse crossover diagram, dual/triple-UBEC power harness diagram, real multi-core wire / zip-tie assembly views, and CAD/STL documentation.
- **Documentation updates**: Updated `README.md` (CN/EN overview, previews, directory tree), `ROADMAP.md` (reflecting digital PCB & CAD completion), and `TEST_RESULTS.md` (new Section 4 static PCB/CAD verification summary). Large editable `.STEP` sources are packaged externally for GitHub Release attachment rather than committed into Git history.

## [v0.3.0] - 2026-12-24

> **状态说明 / Release Note**：`v0.3.0` 是本公开仓库（`ZJ-Engineering/stm32-line-following-car`）的实车调试准备正式版本。所有软件级回归测试、7 项编译期引脚冲突负例、Node.js `12/12` 离线诊断测试与隔离目录 ARMCC 5 多配置编译均已通过；**实体小车硬件采购、组装、接线、烧录与赛道实跑尚未执行（Not Verified）**。

### Added / 新增
- **Non-blocking `Trace` serial CSV export**: Integrated `Ports/F103/SerialIO` (`SerialIO_TrySendByte`) with `System/Trace` into `User/main.c` (`TRACE` / `DUMP` commands while stopped). Exports the exact 16-column CSV schema compatible with `tools/diagnostics/index.html`; aborts cleanly on run start or TX stall (`200 ms`) without blocking control or corrupting frozen samples.
- **Extended `BenchDiag` signed single-wheel/side jog**: Added `BENCH_REMOTE`, `BenchDiag_Command`, `BenchDiag_Heartbeat`, `BenchDiag_StopMotors`, and `BenchDiag_SetCommTimeout` (preserving existing button API). Supports `L/R/A/B/C/D` forward/reverse/stop via serial (`BENCH ON/OFF/STOP/PING/<W><+|->[duty]`), off by default, duty cap (`XC_BENCH_TEST_DUTY`, default `25%`, hard max `50%`), pulse limit (`1200 ms`), and comm-timeout stop (`1500 ms`).
- **Integrated `CmdTune` online tuning**: Added `RESET`/`DEFAULT`, `TRACE`/`DUMP`, `BENCH`, and runtime `locked` guard (stopped-only tuning by default) in `Modules/CmdTune`, plus `Tracker_SetPIDGains`/`GetPIDGains`/`ResetPIDDefaults` and `GraySensor_*` wrappers (resets PID state on gain change, rejects `NaN`/`Inf`/out-of-range/overflow, no Flash writes).
- **Optional 2S Battery ADC module & encoder extension interface**: Added `Ports/F103/BatteryAdc.h/.c` (disabled by default via `XC_ENABLE_BATTERY_ADC=0`; sized for `2S 7.4 V` / `8.4 V` full charge with `20 kΩ / 10 kΩ + 0.1 μF` divider on `PB0/ADC1_IN8`; `BATTERY_ADC_UNDERVOLT_MV=0` by default to avoid inventing cutoff thresholds) and `Modules/SpeedLoopIf.h` (open-loop to future encoder closed-loop interface without changing base open-loop PWM).
- **Safe debug mode & legacy compatibility macros**: Added `XC_SAFE_DEBUG_MODE` (`45%` max duty cap), `XC_LEGACY_PA10_GRAY7` (preserves legacy `PA10` sensor 7 with serial disabled), and compile-time `#error` guards in `Ports/F103/BoardPins.h` (auto-included by `Hardware/GraySensor.h`), plus `build.ps1 -ExtraDefines`.
- **Tests & Docs**: Added `tests/test_v03_integration.c`, 7 compile-time GPIO conflict negative tests in `tests/run.ps1`, real firmware-Trace CSV parsing test in `tests/diagnostics.test.cjs` (`12/12`), `ROADMAP.md`, and updated `docs/HARDWARE.md`, `docs/PURCHASE-CHECKLIST.md`, `docs/DIAGNOSTICS-AND-REPLAY.md`, and `README.md`.

### Changed / 变更（含源码核对差异）
- **Pin default**: Moved GraySensor 7 default from `PA10` to `PB1` (`XC_ENABLE_SERIAL_CONSOLE=1`, `XC_COEXIST_ENCODER_UART=1`) to resolve `USART1_RX` conflict while preserving `PA0/PA1` for encoders and `PB0` for optional ADC; legacy `PA10` remains supported via `-DXC_LEGACY_PA10_GRAY7=1`.
- **Motor `STBY` hardening**: Added `Motor_EnableStandby`, `Motor_DisableStandby`, and `Motor_IsStandbyEnabled`. `Motor_Init()` now leaves `PA6/PA7` (`STBY`) **LOW** (disabled) until explicit start, and every stop/e-stop/timeout/fault path pulls `STBY` LOW (hardware external `10 kΩ` pull-down resistors remain mandatory for MCU reset window).
- **`Trace` same-ms deduplication**: `Trace_RecordEx` updates the latest slot in-place when called twice within the same `tick_ms` (e.g. `App_ControlStep` + `StopCar`), ensuring strictly monotonic timestamps for `tools/diagnostics/analysis.js`.
- **`BoardPins.h` macro linkage fix**: Fixed `BoardPins.h` PA0 conflict check so `GraySensor.h` setting `GRAY_SENSOR_7_ALT_PIN=GPIO_Pin_0` no longer silences the `PA0` encoder conflict `#error`; wrapped `App_QueueSerialText` under `#if XC_ENABLE_SERIAL_CONSOLE` to remove unused-function warning in legacy builds, and enlarged `serial_tx_buf` to append-mode `256 B` so consecutive replies are not overwritten.
- **Keil project**: Added `BenchDiag.c`, `CmdTune.c`, `SerialIO.c`, `BatteryAdc.c`, `BoardPins.h`, `SpeedLoopIf.h`, and `.\Ports\F103` include path to `Project.uvprojx`.
- **Discrepancies vs initial spec**: Reused existing `Modules/BenchDiag` (extended for reverse/serial/timeout rather than rewriting), existing `Modules/CmdTune` (extended for `RESET`/`TRACE`/`BENCH`/lock), and existing `docs/HARDWARE.md` & `docs/PURCHASE-CHECKLIST.md` (completed in place rather than duplicating). Kept `Hardware/CountSensor.c` excluded because it targets `PB14` and reconfigures global NVIC grouping.

## [v0.2.0] - 2026-12-23

> **版本说明 / Versioning Note**：`v0.2.0` 是本公开仓库（`ZJ-Engineering/stm32-line-following-car`）的离线诊断工具与 PID 异常保护升级发布版本；下方保留的历史固件记录 `[1.0.1]`（纯 MIT 公开版基线 `bc88d0a`）与 `[1.0.0]`（原始嵌入式工程基线）原样保留，二者分属历史固件工程版本号，避免版本含义混淆。
> `v0.2.0` is the public repository release introducing the offline diagnostics toolkit and PID nonfinite guard; historical firmware engineering entries `[1.0.1]` and `[1.0.0]` are preserved below verbatim to avoid version-numbering ambiguity.

### Added / 新增
- Zero-dependency offline local diagnostics viewer (`tools/diagnostics/index.html`, `analysis.js`, `ui.js`, `style.css`) supporting project replay input, replay output, and firmware Trace CSVs with strict missing-value (`null`) handling, provenance distinction, `uint32` tick wrap handling, and comparable two-file metric deltas.
- Node.js CSV parser & summary unit tests (`tests/diagnostics.test.cjs`, 11 test cases) integrated into GitHub Actions (`.github/workflows/host-tests.yml`) alongside both MSVC host C test suites.
- Bilingual quick start, CSV source/column distinctions, control data-flow diagram, and PID tuning notes in `README.md` and `docs/DIAGNOSTICS-AND-REPLAY.md`, plus structured v0.2 software verification records and pending physical hardware test plan in `TEST_RESULTS.md`.

### Changed / 变更
- `System/PID.c` & `System/PID.h`: added nonfinite/overflow guard in `PID_Compute` (clears PID state and returns zero steering correction — not motor shutoff — when error, limit, configuration, or intermediate P/I/D terms are nonfinite) with host regression `TestPIDNonFinite` in `tests/test_control.c`. Software regressions and isolated ARMCC 5 firmware build/HEX verification passed (see `TEST_RESULTS.md`); all 7 physical hardware experiments remain unverified.

## [1.0.1] - 2026-12-23

### Changed / 变更
- Prepared clean pure-MIT public release: removed compiled artifacts (`Build/`, `Objects/`, `Listings/`, `release/`), user-specific Keil GUI session files (`*.uvguix.*`), Keil DFP debug config (`DebugConfig/`), and non-OSI / unverified-redistribution external files (`Library/`, `Start/`, ST template files `User/stm32f10x_conf.h`, `User/stm32f10x_it.c`, `User/stm32f10x_it.h`, and `Hardware/OLED_Font.h`) while keeping all car control logic unchanged.
- Added `EXTERNAL_DEPENDENCIES.md` and `restore-external-deps.ps1` with clear local restoration and Keil firmware build instructions, plus a pre-flight dependency check in `build.ps1`.
- Sanitized hardcoded local Windows absolute paths across Markdown and HTML documentation files to relative repository paths.
- Added bilingual (Chinese / English) `README.md`, `LICENSE` (pure MIT), `THIRD_PARTY_NOTICES.md`, `.gitignore`, `TEST_RESULTS.md`, and GitHub Actions MSVC host test workflow (`.github/workflows/host-tests.yml`).

## [1.0.0] - 2026-12-20

### Added / 新增
- Complete STM32F103C8 four-wheel line-following firmware using dual TB6612FNG drivers, 7-channel HJ-XJ7 digital grayscale sensors, 128×64 OLED incremental refresh, and two-key control.
- Full PID controller (`System/PID.c`) with dt clamping, low-pass filtered derivative, integration window, and conditional anti-windup, plus runtime watchdog/fault latching (`System/Runtime.c`) and 128-frame trace recording (`System/Trace.c`).
- Reusable modular C library (`Modules/`) covering tracking, heading/gyro, MPU6050, URM09, WitIMU, odometry, wheel PI, vision frame parsing, servo, serial tuning, and safety arbiter, accompanied by `Examples/` and `docs/`.
- Host C unit test suite (`tests/run.ps1`) and Keil ARMCC 5 automated build/verification scripts (`build.ps1`, `verify-hex.ps1`, `release.ps1`).
