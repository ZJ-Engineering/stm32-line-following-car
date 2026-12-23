# 小车通用模块速用手册（29 核心模块 + 8 组 F103 板级接口）

双击打开 `release/modules.html`，支持顶部**按分类一键筛选**与关键词搜索，可查看中文调参说明、主循环拼装蓝图、最小调用示例并一键复制源码。独立压缩包 `release/xc-modules.zip` 解压后：
- `Core/`：29 个不依赖 STM32 的纯 C99 算法、安全仲裁、架空诊断与协议模块（换 MSPM0 / ESP32 / 其他芯片直接编译）；
- `F103/`：8 组 STM32F103 板级配置与标准外设库硬件接口（含 `BoardPins.h`，引脚、波特率、有效电平全部在 `.h` 顶部宏定义）。

> 主工程 `User/main.c` 保留原车纯循迹操作不动；拿到新题时按下方组合表挑出需要的模块，对照 `Examples/MainLoopTemplate.c` 拼进你的主循环即可，不要把 `xc-modules.zip` 重复解压加回本工程。

---

## 复制粘贴 4 步流程

1. **先看 `.h` 顶部注释和默认参数宏**：所有可改参数都有中文注释说明单位与推荐范围。
2. **复制对应的 `.h` 和 `.c`（及依赖文件）**：网页 `modules.html` 已自动列出所选模块的全部依赖；在 Keil 里把 `.c` 加进工程并确认头文件路径包含所在目录，不要在 `.c` 里 `#include "*.c"`。
3. **照 `Examples/MainLoopTemplate.c` 做分频调度**：串口随时取空、控制与陀螺仪 10 ms、超声波 60 ms、显示 100 ms，严禁在主循环里调用阻塞 `Delay_ms()`。
4. **单模块先标定再拼顺序表**：按 `docs/HARDWARE.md` 的《5 分钟实车标定速查卡》标好 `ppm` / `feedforward` / 陀螺仪方向，再把动作串进 `Steps` + `TaskSelect`。

---

## 常见任务模块组合速查

| 你想实现什么功能 | 复制哪些核心模块 | 配套 F103 驱动 | 上车先改什么参数 |
| --- | --- | --- | --- |
| 基础七路循迹（含鱼骨/交叉/短断线） | `Tracker`（自带 `Line7`、`TrackConfig.h`、`PID`） | 原车自带 | `TrackConfig.h` 基础占空比、PID、`TRACK_SHARP_INNER_PERCENT` |
| 左/右岔口与十字横线计圈、分段计时、声光 | `Line7` + `Marker` + `Stopwatch` + `Pulse` | `SignalIO` | 用 `Line7_JunctionType(bits)` 直接判路口方向，免手算位掩码 |
| 四轮 90° 路口转向 / 180° 原地掉头 | `Marker` + `Turn`（有陀螺仪加 `Gyro` 或 `WitImu`） | 原车自带 | `TURN_CONFIG_90_SKID` / `TURN_CONFIG_180_UTURN` 的 `inner_duty`（反转差速）与 `min_turn_ms` |
| 无黑线空白区锁航向直行 + 踩线切循迹 | `Gyro`（或 `WitImu`）+ `GyroCruise`（自带 `Heading`、`Drive`） | `SoftBus`+`Mpu6050` 或 `SerialIO` | `GYRO_CRUISE_CONFIG_DEFAULT` 的 `base_pwm`、`kp/kd`、`min_run_ms` |
| 精准定角转弯（±90°、180° 防过冲） | `Gyro`（或 `WitImu`）+ `Heading` + `Drive` | `SoftBus`+`Mpu6050` 或 `SerialIO` | `HEADING_CONFIG_DEFAULT` 的 `kp`、`kd`（D 阻尼）与 `min_pwm` |
| 精准定距停车（支持连续多段） | `Odom` + `WheelPI` + `Travel` | `EncoderIO` | 实车推 1 米测出的 `ppm`、`WHEEL_CONFIG_DEFAULT` 前馈值、`target_mm` |
| 闭环定速循迹 / 规定时间跑完全程 | `Line7` + `SpeedTrack` + `Odom` + `WheelPI` | `EncoderIO` | `SPEED_TRACK_CONFIG_DEFAULT` 差速增益与目标 `mm/s` 或剩余时间 |
| 超声波防撞限速 / 跟车保持距离 | `Urm09` + `RangeGate`（内置 3 点中值滤波） | `SoftBus` | 选 `RANGE_CONFIG_AVOID_DEFAULT`（空旷全速）或 `FOLLOW_DEFAULT` |
| 视觉识别 + 给 OpenMV 发切换指令 | `Vision` + `SerialLink` | `SerialIO` | 识别质量阈值、超时 `stale_ms`、自定义命令字节 |
| 手机蓝牙/串口免烧录在线调参 + 远程急停 | `CmdTune` | `SerialIO` | 在 `TuneParam` 表中注册变量指针与安全上下限 |
| 双车无线串口协同（发车/停车/让道） | `SerialLink` + `Steps` | `SerialIO` | 波特率（蓝牙常用 9600/115200）与 `cmd` 命令字约定 |
| 云台 / 探头扫描 / 简易舵机机构 | `Servo` | `ServoIO` | `SERVO_CONFIG_180_DEFAULT` 软限位角、零点微调 `trim_us` |
| 装卸物检测 / 接近开关触发 | `SwitchIn` | `SwitchIO` | 触发/释放防抖时间、引脚与有效电平宏 |
| 比赛现场免烧录按键选模式/改圈数 | `Buttons` + `TaskSelect` + `Steps` | 原车按键 | `TASK_SELECT_CONFIG_DEFAULT` 模式总数、参数范围、发车倒计时 |

---

## 验证说明

- `tests/run.ps1`：主机回归测试（覆盖原车 128 传感器组合 + 全部 29 个核心模块 + 外设故障仲裁/架空诊断/比赛组合模拟测试）。
- `tests/check-arm.ps1`：使用 Keil ARMCC 5 独立编译全部 39 份源码，验证 3 种对称编码器模式，并将 `MainLoopTemplate.c`（`XC_USART1_FULL_DUPLEX=1` + `XC_COEXIST_ENCODER_UART=1` 编码器与全双工串口全能共存配置）及单板 TB6612 备选配置完整链接为 `.axf`。
- `release.ps1`：自动执行双策略回归、190 帧基础与 14 帧扩展 CSV 回放、ARM 全量编译链接、HEX 校验并重新生成 `modules.html` 与 `xc-modules.zip`。
