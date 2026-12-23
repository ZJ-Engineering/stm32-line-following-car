# Changelog / 更新日志

All notable changes to this project will be documented in this file.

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
