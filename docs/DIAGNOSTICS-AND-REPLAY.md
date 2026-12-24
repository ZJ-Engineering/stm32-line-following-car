# 实车架空诊断、黑匣子 Trace 导出与首跑验收指南

> **数据来源声明**：仓库中 `tests/course-demo.csv` 与 `tests/diag-replay-sample.csv` 均为**软件模拟测试序列（非实车采集数据）**，用于验证控制逻辑与回放工具链；实车跑车采集的数据建议命名保存为 `real-run-YYYYMMDD.csv` 以便区分。

---

## 一、架空验车诊断流程（`Modules/BenchDiag`）

上车第一天**先把车轮架空离开地面**，利用 `BenchDiag` 模块在不跑循迹的情况下逐项排查传感器与四轮接线：

1. **显式进入诊断**：在待机停车态通过你设定的按键入口（如非 L/R 模式下长按 K2）调用 `BenchDiag_Enter(&diag, now)`，默认进入第 1 步 `BENCH_SENSORS`，四轮占空比强制为 `0`。
2. **第 1 步：核对七路灰度（`DIAG: 7 SENSORS`）**
   - 用黑色电工胶带从**车头最左移到车头最右**：OLED 第 4 行 `S:` 应依次从 `1000000` → `0100000` → `0010000` → `0001000` → `0000100` → `0000010` → `0000001` 变化，偏差 `E` 由正（`+100`）变 `0` 再变负（`-100`）。
   - 若黑白相反（白底全 1、黑线变 0）：改 `Hardware/TrackConfig.h` 中 `GRAY_SENSOR_BLACK_LEVEL` 为 `0`。
   - 若左右相反：对调排线或改 `Hardware/GraySensor.h` 引脚映射。
3. **第 2~5 步：四轮逐个低占空比点动（`K1 短按` 依次切轮，`K2 短按` 重发一次脉冲）**
   - `DIAG: A L-FRONT`（左前轮 A）→ `DIAG: B R-FRONT`（右前轮 B）→ `DIAG: C L-REAR`（左后轮 C）→ `DIAG: D R-REAR`（右后轮 D）。
   - 每次点动仅输出低占空比（默认 `25%`）并在 `1.5 s` 后自动停转保护。
   - **检查 2 件事**：① 轮子对应位置有没有接串；② 车轮是否朝**车头正前方**旋转（哪个轮往后转，就把 `Hardware/motor.h` 对应的 `CORRECT_MOTOR_*_DIR` 改成 `1`）。
4. **退出诊断**：任意时刻按**双键急停（K1+K2）**或**长按 K2**，四轮立刻归零并退出诊断。

---

## 二、黑匣子 `Trace` 与停车后串口 CSV 导出字段说明

`System/Trace` 在 RAM 中维护最近 `128` 帧环形记录，停车时调用 `Trace_Freeze()` 定格现场。**严禁在 10 ms 运行循环里整表打印串口**，应在停车后通过 `Trace_FormatCSVHeader` + 循环 `Trace_Read` / `Trace_FormatCSVRow` + `SerialIO_SendText` 一次性导出到蓝牙或电脑串口助手：

| CSV 列名 | 类型 / 单位 | 含义与排障用途 |
| --- | --- | --- |
| `tick_ms` | `uint32` (ms) | 采样时刻毫秒时间戳（看相邻帧间隔是否稳定 10 ms） |
| `action` | `uint8` | 当前 `Steps` 动作编号（定位在哪一步出的问题，基础循迹为 `0`） |
| `raw_hex` / `filt_hex` | 十六进制 `00..7F` | 7 路灰度滤波前 / 滤波后位图（看是否有单帧地面反光噪点） |
| `phase` | `uint8` | `Tracker` 阶段（1=正常循迹, 2=十字, 3=鱼骨侧枝, 4=短断线桥接, 5=找线, 9=已停车） |
| `err` | `int8` (`-100..100`) | 加权横向位置偏差（正=黑线偏左需左转，负=偏右需右转） |
| `l_pwm` / `r_pwm` | `int8` (`-100..100`) | 最终发给左右电机的占空比指令 |
| `stop` | `uint8` | 停车原因（`TrackingStopReason` 或 `SafetyReason` 编码） |
| `fault` | `uint8` | `RuntimeFault`（1=超过 50ms 周期死线，2=刚发生看门狗复位） |
| `rst` | `uint8` | 上电复位源（1=POR掉电复位, 2=NRST引脚复位, 4=IWDG看门狗复位——**一发车就变 1 或 4 说明电池压降拉塌了单片机！**） |
| `l_mms` / `r_mms` | `int16` (mm/s) | 左右编码器实测有符号轮速（未接编码器为 `0`；对比左右轮同 PWM 下是否跑偏） |
| `yaw_x10` | `int16` (`0.1°`) | 陀螺仪累计航向角 × 10（如 `-125` 表示 `-12.5°`，未接为 `0`） |
| `dist_mm` | `uint32` (mm) | 累计里程（未接编码器为 `0`） |
| `vbat_mv` | `uint16` (mV) | 可选电池电压（如 `7850` = `7.85 V`，待 ADC 分压接线确认后启用，默认填 `0`） |

### 主机回放命令
```powershell
# 基础两列回放（time_ms,pattern）
.\tests\run.ps1 -ReplayInput tests/course-demo.csv

# 扩展八列回放（含动作号、轮速、航向、里程、电压）
.\tests\run.ps1 -ReplayInput tests/diag-replay-sample.csv
```

---

### 快速上手 / Quick Start（本地离线诊断页）

打开 / Open: `tools/diagnostics/index.html`（浏览器本地打开，离线，无依赖 / local, offline, no dependencies）。

```powershell
.\tests\run.ps1 -ReplayInput tests/course-demo.csv
Copy-Item Build/replay-output.csv Build/course-demo-output.csv
.\tests\run.ps1 -ReplayInput tests/diag-replay-sample.csv
Copy-Item Build/replay-output.csv Build/diag-sample-output.csv
```

- 两条命令覆盖同一个 `Build/replay-output.csv`，**对比前先复制**。 / Both write the same `Build/replay-output.csv`; **copy before comparing**.
- **来源 / Source**：两个样例 CSV 为软件模拟，非实车数据。 / The two sample CSVs are simulated, not hardware captures.
- **列区别 / Columns**：回放 INPUT = 原始图样（`time_ms,pattern[,action,left_mm_s,right_mm_s,yaw_x10,dist_mm,vbat_mv]`）；回放 OUTPUT 另含 `p,i,d` 与带符号 `left_pwm/right_pwm`；Trace 导出**无** PID 项。 / Replay INPUT = raw patterns; replay OUTPUT adds `p,i,d` and signed PWM; Trace has no PID terms. `time_ms`/`tick_ms` 为 `uint32` ms，PWM 为占空比百分点。
- 全 0 图样只是提示，不是停车原因（看 `stop`）；`|PWM|=100` 仅是 ±100 指令上限，不是实测饱和；指标仅在受控一致条件下可比。 / An all-zero pattern is advisory, not a stop reason; `|PWM|=100` is the ±100 command limit, not measured saturation; compare metrics only under controlled, identical conditions.

```text
7 sensors -> filter / error -> PID + Tracker -> motor PWM
                 \-> Trace (no PID terms)
Steps actions (action modes only) -> motor PWM
```

**调参 / Tuning**：Ki=Kd=0 起步，先加 Kp 到轻微摆动后回退；过冲加 Kd；仅持续单边偏差时少量加 Ki；每次改一个参数、条件一致。 / Start Ki=Kd=0, raise Kp to slight oscillation then back off; Kd for overshoot; small Ki only for persistent offset; one change at a time.

**许可 / License**：MIT；外部厂商依赖见 `EXTERNAL_DEPENDENCIES.md`、`THIRD_PARTY_NOTICES.md`，本工具不需要。 / MIT; vendor dependencies are listed there and not needed by this tool.

**PID 异常保护 / PID Guard**：`PID_Compute` 遇到非有限输入、配置值或中间项溢出时清空 PID 状态并返回零修正量（`0.0f`），**不等同于电机关断**（停转仍由基础速度、`Tracker` 停车逻辑与 `SafetyArbiter` 控制）；软件验证结果见 `TEST_RESULTS.md`，实车实验待实测。 / `PID_Compute` resets PID state and returns zero steering correction (`0.0f`) on nonfinite inputs, config, or overflow — **not motor shutoff** (stopping remains governed by base drive, `Tracker`, and `SafetyArbiter`); see `TEST_RESULTS.md` for software verification; hardware tests remain pending.

---

## 三、v0.3 串口在线调参、架空点动与非阻塞导出命令速查（`115200 8N1`）

默认固件已集成 `SerialIO`（`PA9/PA10`，第 7 路灰度迁至 `PB1`）+ `CmdTune` + `BenchDiag` + 非阻塞 `Trace` CSV 分片导出。所有指令**不区分大小写**，以 `\n` 或 `\r\n` 结尾：

| 指令 | 允许状态 | 行为与回复说明 |
| --- | --- | --- |
| `?` / `LIST` | 任意 | 查询 `KP/KI/KD/SPD/TRACE/VBAT/RUN/BENCH/FAULT` |
| `KP=<v>` / `KI=<v>` / `KD=<v>` | 仅停车（默认） | 安全范围：`KP/KI` `0..5`，`KD` `0..0.5`；拒绝 `NaN`/`Inf`/越界/超长行（返回 `ERR INVALID`）；更新后**自动清空 PID 历史**，**默认不写 Flash**；行驶中返回 `ERR LOCKED` |
| `SPD=<v>` | 仅停车（默认） | 范围 `30..100`（`XC_SAFE_DEBUG_MODE=1` 时上限 `45`） |
| `RESET` / `DEFAULT` | 仅停车（默认） | 恢复默认 PID 增益与 `TRACK_DEFAULT_SPEED` |
| `STOP` | 任意 | 立即刹车、**拉低 `STBY`**、退出 `BenchDiag`、冻结 `Trace`、返回 `OK STOP` |
| `GO` | 无故障且 `BenchDiag` 关闭 | 确认无锁存故障后重置 `Trace` 与追踪状态并发车，返回 `OK GO` |
| `TRACE` / `DUMP` | 仅停车且 `Trace` 非空 | 冻结后通过 `SerialIO_TrySendByte()` **非阻塞分片导出**完整 16 列 CSV（兼容 `tools/diagnostics/index.html`）；**发车或串口堵死超时（200 ms）立即中止发送，绝不影响电机安全与冻结数据** |
| `BENCH ON` / `BENCH OFF` | `ON` 须停车无故障 | 显式进入/退出架空调试模式（进入时四轮为 0、`STBY` 为低） |
| `BENCH STOP` / `BENCH PING` | 需已 `BENCH ON` | 立即停转保持诊断态 / 刷新通信心跳（不突破单次 `pulse_ms` 上限） |
| `BENCH <W><+|->[duty]` | 需已 `BENCH ON` 且无故障 | `<W>`：`L` 左双轮、`R` 右双轮、`A/B/C/D` 单轮；`+` 正转、`-` 反转、`0` 停止；可选占空比上限 `XC_BENCH_TEST_DUTY`（默认 `25%`，硬上限 `50%`）；单次最长 `1200 ms`、通信超时 `1500 ms` 自动停机并拉低 `STBY` |

> 同毫秒内的 `StopCar()` 终态快照会原地覆盖最新 `Trace` 槽位，确保导出 CSV 的 `tick_ms` 严格单调递增，直接导入网页诊断工具不会报错。

---

## 四、从上电到低速首跑的一页式验收表

| 序号 | 验收阶段 | 操作步骤 | 合格判据 | 状态 |
| --- | --- | --- | --- | --- |
| 1 | 供电与复位源 | 打开总电源，不按发车键 | OLED 亮，显示 `RESET: POWER`（非 `WATCHDOG`），电机静止无异响 | `[待实车测]` |
| 2 | 灰度极性与顺序 | 进入传感器监视，黑线从左扫到右 | `S:` 从 `1000000` 平滑移至 `0000001`，居中为 `0001000`，白底 `0000000` | `[待实车测]` |
| 3 | 四轮架空点动 | 逐轮 `25%` 点动 A/B/C/D | 位置无错位，四轮均向车头正前方转；双键按下立刻刹死 | `[待实车测]` |
| 4 | 地面低速直线（45%） | 把基础占空比降到 `45%`，放直线上长按 K2 发车 | 起步瞬间 OLED 不闪烁重启，直线无明显偏向一侧或剧烈画龙 | `[待实车测]` |
| 5 | 弯道与离地保护 | 跑过一个普通弯后将车提起悬空（模拟冲出赛道全白） | 约 `0.8 s` 内自动刹停并显示 `LOST: STOPPED`，放回黑线不会自行乱冲 | `[待实车测]` |
