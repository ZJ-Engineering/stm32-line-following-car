# Changelog / 更新日志

All notable changes to this project will be documented in this file.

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
