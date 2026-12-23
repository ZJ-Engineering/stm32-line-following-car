# 硬件接线总表、同时接入共存配置、互斥矩阵与 5 分钟实车标定卡

> **动力组合满充电流校核与「一台车首购 / 备件和双车 / 视觉扩展」三表分级采购清单**：见 **[电赛小车硬件定型校核与三表分级采购方案（PURCHASE-CHECKLIST.md）](PURCHASE-CHECKLIST.md)**。

本工程按**“基础车零改线直接跑 + 完整保留 `PA6/PA7` STBY 硬件故障关断 + 扩展按需共存选配”**设计。所有扩展外设的引脚、波特率、有效电平与中断优先级全部集中在 `Ports/F103/*.h` 顶部宏中，并由 [BoardPins.h](../Ports/F103/BoardPins.h) 提供编译期引脚冲突防呆检查。

> 电气安全红线：
> 1. 所有接入 STM32 GPIO 的信号必须为 **`3.3 V` 逻辑电平** 并与 STM32 **可靠共地（GND 相连）**，尤其 `PC13/PC14/PC15` 非 5V 容忍，`HJ-XJ7` 灰度传感器必须接 `3.3 V` 供电；
> 2. **永久保留 `PA6/PA7` 由 STM32 控制 `TB6612FNG` 的 `STBY`**，确保看门狗/HardFault/50 ms 超时时 `Runtime_DisableDrive()` 能硬件级切断全部电机输出，切勿将 `STBY` 焊死在 `3.3 V`；
> 3. **驱动与满充电流匹配**：若选用主力 `7.4 V MG310 (1:20)` 电机配 `2S` 动力锂电（满充 `8.4 V` 堵转电流约 `1.7 ~ 2.27 A`，超单通道 `TB6612` 的 `1.2 A` 连续额定值），标准接法是用 **4 块原装 `TB6612FNG` 每块 `A+B` 双通道硬并联（单轮连续 `2.4 A` / 峰值 `6.4 A`，左两块 `STBY` 接 `PA6`、右两块接 `PA7`）**；若只装 2 块 `TB6612` 不并联，则须改配 `6V 1:50 N20` 电机并加 `XL4015 5A` 稳压 `6.0 V` 供 `VM`。电机 `VM`、核心板逻辑 `5 V` 与视觉/舵机外设 `5 V` 分域供电，调试新接线前先架空车轮！

---

## 一、三表分级硬件与软件模块速查表

| 采购分表 | 核心硬件配置（型号规格详见 `PURCHASE-CHECKLIST.md`） | 对应工程模块与组合示例 |
| --- | --- | --- |
| **表 1｜一台车首购** | • **动力**：同批次 `MG310 (7.4V 1:20 13线)` ×4 + 原装 `TB6612FNG` ×4（单板双通道硬并联 `2.4A`/轮）+ `2S 2200mAh 20C` 锂电 ×1 + 平衡充 + 逻辑域 `5V 3A` DC-DC ×1 + `1000uF` 电容/开关保险丝<br>• **传感与调参**：复用现车 `HJ-XJ7`（`3.3V`）+ `MPU6050` ×1 + `DFRobot URM09 (SEN0304 I2C)` ×1 + `HC-05` 蓝牙 ×1 + `CP2102` USB-TTL ×1 + 蜂鸣器/LED/光电开关各 1 + 扩展底板线材 | `GraySensor` + `Line7` + `Tracker` + `Marker` + `Turn` + `EncoderIO` + `Odom` + `WheelPI` + `Travel` + `SpeedTrack` + `SoftBus` + `Mpu6050` + `Gyro` + `Heading` + `GyroCruise` + `Urm09` + `RangeGate` + `SafetyArbiter` + `SerialIO` + `CmdTune` + `SignalIO` + `SwitchIn` + `RouteRunner` + `BlindTravelRunner` |
| **表 2｜备件和双车** | 同批次第 5 套 `MG310` + 备用 `TB6612` ×2 + 轮换第 2 组 `2S` 电池 + 低零漂维特 `JY61P` ×1 + 备用 `MPU6050` ×1 + 备用 `HJ-XJ7` & `C8T6` 核心板 + 双车第 2 套 `HC-05` & `URM09` | `WitImu`（低零漂多圈盲走升级）、`SerialLink`（双车主从蓝牙配对通信）、`RangeGate`（后车防撞跟车） |
| **表 3｜视觉扩展** | `OpenMV4 H7 / H7 Plus`（或 `K210 / MaixCam`）×1 + 俯仰支架 + `5V` 漫射补光灯 + 外设域独立 `5V 3A` DC-DC ×1 + 按瞄准题选配 `MG90S` 金属齿舵机 ×2 | `SerialIO` / `VisionRx` + `Vision`（`0xAA 0x55` 8 字节视觉帧解包）+ `SerialLink` + `ServoIO` + `Servo` |

---

## 二、STM32F103C8T6 完整引脚总表、共存边界与互斥矩阵

### 1. 原车永久保留引脚（含 STBY 故障关断，所有扩展配置均不侵占）

| 功能 | STM32 引脚 | 说明 |
| --- | --- | --- |
| 左前电机 A（PWM / IN1 / IN2） | `PA2` / `PA4` / `PA5` | `TIM2_CH3`，严禁将 `PA2` 用作 LED（并联驱动板 #1 的 `PWMA+B` / `AIN1+BIN1` / `AIN2+BIN2`） |
| 右前电机 B（PWM / IN1 / IN2） | `PA8` / `PB3` / `PB4` | `TIM1_CH1`；`PB3/PB4` 已释放 JTAG（并联驱动板 #2） |
| 左后电机 C（PWM / IN1 / IN2） | `PA3` / `PB8` / `PB9` | `TIM2_CH4`（并联驱动板 #3） |
| 右后电机 D（PWM / IN1 / IN2） | `PA11` / `PB12` / `PB13` | `TIM1_CH4`（并联驱动板 #4） |
| **电机驱动 STBY 硬件关断** | **`PA6`、`PA7`** | **永久保留给 `Motor` 使能与 `Runtime_DisableDrive()` 硬件故障关断** |
| OLED 屏幕（SCL / SDA） | `PB6` / `PB7` | 软件 I2C，独立于传感器总线 |
| 按键 K1 / K2 | `PB5`（高有效） / `PB10`（低有效） | 配合 `Buttons`、`TaskSelect` 选关菜单与 `BenchDiag` 架空诊断 |
| 七路灰度 1~6（右 0 → 左 5） | `PB11`、`PC15`、`PC14`、`PC13`、`PA12`、`PA15` | `PC13~15` 非 5V 容忍，必须使用 `3.3 V` 逻辑 |
| 七路灰度 7（最左 6，默认） | `PA10` | 启用 `USART1` 时自动重映射到无冲突空闲脚（见下表） |
| SWD 下载调试 | `PA13`（SWDIO）/ `PA14`（SWCLK） | 永久保留，不复用 |

### 2. `Examples/MainLoopTemplate.c` 实测链接通过的「单相编码器 + 串口调参」共存引脚表与两处边界

48 脚 `STM32F103C8T6` 除去原车保留脚后共有 **7 个空闲脚（`PA0, PA1, PA9, PB0, PB1, PB14, PB15`）**。
`tests/check-arm.ps1` 已用 **`-DXC_USART1_FULL_DUPLEX=1 -DXC_COEXIST_ENCODER_UART=1 -DXC_TEMPLATE_AS_MAIN=1`** 将完整模板实编并 `armlink` 链接为 `Build/template-link/MainLoopTemplate.axf`：

| 功能模块 | 实际引脚 | 共存工作方式与使用边界 |
| --- | --- | --- |
| 四轮电机 + **`STBY` 硬件关断** | `PA2/3/4/5/8/11`、`PB3/4/8/9/12/13`、**`PA6/PA7`** | 完整保留四路独立 PWM 与硬件故障断电能力 |
| **左右单相编码器 `EncoderIO`（模式 0）** | **`PA0`（左 A 相, `EXTI0`）、`PA1`（右 A 相, `EXTI1`）** | **边界 ①**：单相脉冲靠 `Odom_UpdateWithDir` 结合电机输出指令推断正反方向，适合常规巡航与单向定距；练 `2017 L` 频繁前进/倒车泊车题时，请切为 `-DXC_USART1_RX=1 -DENCODER_IO_MODE=2`（B 相接 `PB0/PB1`，硬件四象限判向） |
| **全双工串口 `SerialIO`（`USART1`）** | **`PA9`（TX）、`PA10`（RX）** | **边界 ②**：蓝牙调参与视觉板共用此串口（4P 插座换插）。默认模板在 `SerialIO_Pop` 喂给 `CmdTune_Push` 调参协议；**换插 OpenMV/K210 时必须把接收循环切为 `Vision_PushByte`（接 `JY61P` 则切为 `WitImu_PushByte`）** |
| **七路灰度（探头 1~6 + 重映射探头 7）** | `PB11`、`PC15`、`PC14`、`PC13`、`PA12`、`PA15` + **`PB1`** | 开启 `XC_COEXIST_ENCODER_UART=1` 后，最左探头 7 自动迁至 `PB1`，释放 `PA0` 给左轮编码器 |
| **单脚同步声光提示 `SignalIO`** | **`PB0`**（蜂鸣器控制端，可并联限流指示灯） | 开启 `XC_COEXIST_ENCODER_UART=1` 后，`SIGNAL_USE_LED_PIN` 自动置 `0`，绝不触碰 `PB1` |
| **软件 I2C `SoftBus`（陀螺仪 + 超声波）** | **`PB14`（SCL）、`PB15`（SDA）** | 同时并联 **`MPU6050 (0x68)`** 与 **`URM09 (0x11)`** |

### 3. 各扩展外设单独选配与互斥矩阵（`BoardPins.h` 编译期自动校验）

| 扩展模块 / 模式 | 占用引脚 | 所需宏 / 配置 | 共存与互斥边界 |
| --- | --- | --- | --- |
| **`SoftBus`（MPU6050 + URM09）** | `PB14`（SCL）、`PB15`（SDA） | 无特殊宏 | **零冲突**，可与下方任意一种合法配置同时启用 |
| **共存模式：`SerialIO` + `EncoderIO(单相)` + `SignalIO(单脚)`** | `PA9/10`(串口) + `PA0/1`(编码器) + `PB0`(声光) + `PB1`(灰度7) | `-DXC_USART1_FULL_DUPLEX=1`<br>`-DXC_COEXIST_ENCODER_UART=1` | **主力推荐共存组合**；`PB1` 已给灰度探头 7，不可同时开 `PB0/1` 双舵机或 AB 双相 B 相 |
| **仅 `SerialIO`（不接编码器，留双脚声光）** | `PA9/10`(串口) + `PA0`(灰度7) + `PB0/1`(蜂鸣器+独立LED) | 仅定义 `-DXC_USART1_FULL_DUPLEX=1` | `PA0` 给灰度探头 7，剩余 `PA1` 可直接挂 `SwitchIO` 药盘开关 |
| **`VisionRx`（仅单向收串口 RX）** | `PA10`(RX) + `PA9`(灰度7) | `-DXC_USART1_RX=1` | **省出 `PA0/1` 与 `PB0/1` 全部 4 个脚**：可配 **AB 双相正交编码器（`PA0/1+PB0/1`）**，或 **单相编码器（`PA0/1`）+ 双路云台舵机（`PB0/1`）** |
| **`EncoderIO` 模式 1 / 2（AB 双相 1x/2x）** | `PA0/1`（左右 A 相）+ `PB0/1`（左右 B 相） | `ENCODER_IO_MODE=1` 或 `2` | 保留 `PA6/PA7` STBY；与占用 `PB0/PB1` 的 `SignalIO`、`ServoIO` 及共存探头 7（`PB1`）互斥，串口改用单向 `VisionRx` 或不用串口 |
| **`ServoIO`（TIM3 双路 50 Hz 舵机）** | `PB0`（CH3）、`PB1`（CH4） | `SERVO_IO_PIN_GROUP=0`（默认） | 保留 `PA6/PA7` STBY；与 `PB0/PB1` 的 `SignalIO`、AB 双相 B 相及共存探头 7（`PB1`）互斥 |
| **`SwitchIO`（外部装卸开关）** | 默认 `PA1`（可在 `SwitchIO.h` 改任意空闲脚） | 改 `SWITCH_IO_*` 宏 | 默认 `PA1` 与 `EncoderIO` 右轮 A 相互斥 |

---

## 三、全局 NVIC 中断优先级分配表（移植必核对）

**铁律**：全局中断分组 `NVIC_PriorityGroupConfig(NVIC_PriorityGroup_2)` **只在板级入口（`User/main.c` 的 `main()` 或 `Examples/MainLoopTemplate.c` 最开头）统一调用一次**；任何外设驱动（`EncoderIO`、`SerialIO`、`VisionRx`）内部**绝不改写全局分组**，只设置自身通道优先级！

| 中断源 / 异常 | 抢占优先级 | 子优先级 | 设置位置 | 职责与调度说明 |
| --- | --- | --- | --- | --- |
| `HardFault / MemManage / BusFault / UsageFault` | 硬件最高（不可屏蔽） | — | `User/stm32f10x_it.c` | 立刻调用 `Runtime_DisableDrive()` 拉低 `PA6/PA7` 切断电机 |
| **`SysTick_IRQn`** | **0（最高可屏蔽）** | **0** | `System/Delay.c`（`Delay_Init`） | 1 ms 时钟 `Delay_Tick()` + 50 ms 超时停机监控 `Runtime_Tick()`，优先于全部外设中断 |
| **`EXTI0_IRQn` / `EXTI1_IRQn`** | **1** | **0 / 1** | `Ports/F103/EncoderIO.c` | 左右轮编码器脉冲计数，可抢占串口接收防高速丢脉冲 |
| **`USART1_IRQn`** | **2** | **0** | `Ports/F103/SerialIO.c` / `VisionRx.c` | 串口收字节并打毫秒时间戳入环形队列 |

---

## 四、新硬件到手 5 分钟实车标定速查卡

新买的编码器电机、陀螺仪、超声波装上车后，按这 4 步标定并把实测数填入对应模块宏即可开跑（以下均需实车最终验证）：

### 第 1 步：标定编码器正反方向与每米脉冲数 `ppm`（1 分钟）
1. 烧录调用 `EncoderIO_Init()` + OLED 显示计数器的测试循环（电机断电）。
2. 用手推着小车沿直尺**笔直向前推恰好 1.00 米**（AB 双相模式下再往回推验证反转递减）：
   - AB 双相模式下若向前推时某侧读数为负，把 `EncoderIO.h` 中对应的 `ENCODER_LEFT_INVERT` 或 `ENCODER_RIGHT_INVERT` 改成 `1`；
   - 记录左右两侧的绝对脉冲数（例如 `MG310` `1:20` `13线` 单相上升沿配 `65 mm` 轮理论约 `1273` 脉冲/米，以实推读数为准），替换 `Odom_Init` / `Odom_InitSigned` 里的 `ppm`！（若切到 `AB_2X` 模式，`ppm` 为单相/`AB_1X` 的 2 倍，左右同倍率。）

### 第 2 步：测轮速前馈系数 `feedforward`（1 分钟）
1. 在平整赛道上以固定 `50%` PWM 直线跑 2 秒，读取稳定后的 `enc.signed_mm_s`（假设为 `625 mm/s`）。
2. 计算前馈：`feedforward = 50.0f / 625.0f = 0.08f`，填入 `WHEEL_CONFIG_DEFAULT`。
3. 微调 `kp`（`0.03 -> 0.08`）和 `ki`（`0.10 -> 0.25`），使设定 `400 mm/s` 时实测紧贴目标且无抖动。

### 第 3 步：核对陀螺仪安装方向与零漂（1 分钟）
1. 静置等待 `Gyro` 校准 1 秒进入 `GYRO_READY`（维特 `WitImu` 上电收到首帧即就绪）。
2. 观察 `total_yaw_deg` 静置 10 秒，正常漂移应小于 `0.5°`。
3. **逆时针（车头向左）转动小车 90°**：读数应变为 **`+90°`**；若为 `-90°`，在传入 `dps`（或 `WitImu` 角度符号）前取反。

### 第 4 步：整定四轮原地差速转弯与超声波刹车距离（2 分钟）
1. 单独测试 `Turn_Start(&turn, &cfg, +1, now)`（默认 `TURN_CONFIG_90_SKID`：`duty = 55, inner_duty = -50`）：拧不动则同增 `duty / |inner_duty|`，冲过头则降 `duty` 或增大 `settle_ms`；配陀螺仪时换用 `Turn_UpdateWithGyro(..., turned_deg, 60.0f, &l, &r)`。
2. 超声波实车刹车距离标定：默认 `median3 = 1` 在 URM09 60 ms 采样周期下最多引入 **1 个采样周期（60 ms）** 刹车延迟；按实车巡航速度留足 `stop_mm` 制动余量（例如 `0.5 m/s` 车速 60 ms 采样延迟约 30 mm 加上机械滑行距离，建议起调 `stop_mm >= 180 ~ 220 mm`）。
