#ifndef CAR_TRACK_CONFIG_H
#define CAR_TRACK_CONFIG_H

/* ============================================================================
 * 循迹核心参数总配置（TrackConfig.h）
 * ----------------------------------------------------------------------------
 * 调参时只需改这一个文件！所有 PWM 数值均为占空比百分比（0..100），非实测车速。
 * 提示：每次只改 1 个参数并在地面试跑观察效果。
 * ============================================================================ */

/* ---------- 1. 传感器基础设置 ---------- */
#ifndef GRAY_SENSOR_COUNT
#define GRAY_SENSOR_COUNT 7            /* 固定 7 路数字灰度探头 */
#endif

#ifndef GRAY_SENSOR_BLACK_LEVEL
#define GRAY_SENSOR_BLACK_LEVEL 1      /* 1=踩黑线输出高电平(HJ-XJ7默认)；黑白颠倒时改为 0 */
#endif

#ifndef GRAY_FILTER_SAMPLES
#define GRAY_FILTER_SAMPLES 3          /* 帧多数表决滤波窗口（奇数 1..15；越大抗噪越强但延迟越大） */
#endif

/* ---------- 2. 控制周期、基础速度与安全调试模式 ---------- */
#ifndef TRACK_CONTROL_PERIOD_MS
#define TRACK_CONTROL_PERIOD_MS 10UL   /* 主控制周期（ms），默认 10 ms（100 Hz） */
#endif

#ifndef XC_SAFE_DEBUG_MODE
#define XC_SAFE_DEBUG_MODE 0           /* 1=安全低速调试模式：限制最大循迹/手动占空比，适合首次落地 */
#endif

#ifndef XC_SAFE_DEBUG_MAX_DUTY
#define XC_SAFE_DEBUG_MAX_DUTY 45      /* 安全低速调试模式下的最大允许占空比（%） */
#endif

#ifndef TRACK_DEFAULT_SPEED
#if XC_SAFE_DEBUG_MODE
#define TRACK_DEFAULT_SPEED XC_SAFE_DEBUG_MAX_DUTY
#else
#define TRACK_DEFAULT_SPEED 60         /* 默认基础循迹占空比（30..100）；首次上车建议先开 XC_SAFE_DEBUG_MODE=1 */
#endif
#endif

#ifndef TRACK_MAX_ALLOWED_SPEED
#if XC_SAFE_DEBUG_MODE
#define TRACK_MAX_ALLOWED_SPEED XC_SAFE_DEBUG_MAX_DUTY
#else
#define TRACK_MAX_ALLOWED_SPEED 100
#endif
#endif

/* ---------- 2b. v0.3 串口调试、架空点动、在线调参与可选 ADC 开关 ---------- */
#ifndef XC_LEGACY_PA10_GRAY7
#define XC_LEGACY_PA10_GRAY7 0         /* 1=保留旧车第7路灰度接PA10的兼容配置（自动关闭USART1串口） */
#endif

#ifndef XC_ENABLE_SERIAL_CONSOLE
#if XC_LEGACY_PA10_GRAY7
#define XC_ENABLE_SERIAL_CONSOLE 0
#else
#define XC_ENABLE_SERIAL_CONSOLE 1     /* 默认开启 USART1(PA9/PA10) 串口调参、架空点动与 Trace CSV 导出 */
#endif
#endif

#if XC_ENABLE_SERIAL_CONSOLE
#ifndef XC_USART1_FULL_DUPLEX
#define XC_USART1_FULL_DUPLEX 1
#endif
#ifndef XC_COEXIST_ENCODER_UART
#define XC_COEXIST_ENCODER_UART 1      /* 默认将第7路灰度迁至 PB1，释放 PA9/PA10 给串口、保留 PA0/PA1 给编码器 */
#endif
#endif

#ifndef XC_BENCH_TEST_DUTY
#define XC_BENCH_TEST_DUTY 25          /* BenchDiag 单轮/单侧点动默认最大占空比（%，硬上限 50） */
#endif

#ifndef XC_BENCH_PULSE_MS
#define XC_BENCH_PULSE_MS 1200UL       /* BenchDiag 单次点动最长持续时间（ms，硬上限 3000） */
#endif

#ifndef XC_BENCH_COMM_TIMEOUT_MS
#define XC_BENCH_COMM_TIMEOUT_MS 1500UL /* 串口点动通信超时自动停机阈值（ms） */
#endif

#ifndef XC_CMD_ALLOW_TUNE_WHILE_RUNNING
#define XC_CMD_ALLOW_TUNE_WHILE_RUNNING 0 /* 默认 0：仅允许停车状态下修改 PID/速度参数 */
#endif

#ifndef XC_ENABLE_BATTERY_ADC
#define XC_ENABLE_BATTERY_ADC 0        /* 默认 0：未焊分压电路时零开销、不影响默认编译与运行 */
#endif

/* ---------- 3. 循迹 PID 参数 ---------- */
#ifndef TRACK_PID_KP
#define TRACK_PID_KP 0.70f             /* 比例增益：调大纠偏更猛；过大容易在直线上左右画龙 */
#endif

#ifndef TRACK_PID_KI
#define TRACK_PID_KI 0.15f             /* 积分增益（按秒）：消除弯道持续静差；震荡时可先设为 0 */
#endif

#ifndef TRACK_PID_KD
#define TRACK_PID_KD 0.002f            /* 微分增益（按秒）：抑制甩尾过冲；传感器抖动大时勿设太大 */
#endif

#ifndef TRACK_PID_I_LIMIT
#define TRACK_PID_I_LIMIT 15.0f        /* 积分项最大输出贡献（PWM 百分点） */
#endif

#ifndef TRACK_PID_I_WINDOW
#define TRACK_PID_I_WINDOW 50.0f       /* 积分分离窗口：仅在 |error| <= 50 时累加积分 */
#endif

#ifndef TRACK_PID_D_FILTER_MS
#define TRACK_PID_D_FILTER_MS 20UL     /* 微分项一阶低通滤波时间常数（ms） */
#endif

#ifndef TRACK_PID_MAX_INTERVAL_MS
#define TRACK_PID_MAX_INTERVAL_MS 50UL /* 控制周期超时上限（ms），超过则重置 PID 历史 */
#endif

/* ---------- 4. 加减速斜坡与急弯柔和度 ---------- */
#ifndef TRACK_SPEED_STEP
#define TRACK_SPEED_STEP 6             /* 每周期最大加速步长（PWM%）；调小起步更柔 */
#endif

#ifndef TRACK_DECEL_STEP
#define TRACK_DECEL_STEP 10            /* 每周期最大减速步长（PWM%） */
#endif

#ifndef TRACK_SHARP_INNER_PERCENT
#define TRACK_SHARP_INNER_PERCENT 0    /* 急弯/直角弯内侧轮保留比例（0..50，占基础占空比百分比）
                                        * 0 = 内侧轮立即刹停（默认，转弯半径最小）；
                                        * 15~25 = 大弯不顿挫、过渡更顺滑（高速圆弧赛道可尝试） */
#endif

/* ---------- 5. 断线、交叉口、鱼骨与终点停车规则 ---------- */
#ifndef TRACK_LOST_TIMEOUT_MS
#define TRACK_LOST_TIMEOUT_MS 800UL    /* 全白丢线超时停车时间（ms） */
#endif

#ifndef TRACK_BLACK_CONFIRM_MS
#define TRACK_BLACK_CONFIRM_MS 30UL    /* 全黑终点停车确认时间（ms，仅开启全黑停车时生效） */
#endif

#ifndef TRACK_ALL_BLACK_IS_STOP
#define TRACK_ALL_BLACK_IS_STOP 0      /* 0=全黑按交叉口直行通过（默认）；1=全黑直接当终点停车 */
#endif

#ifndef TRACK_WIDE_TIMEOUT_MS
#define TRACK_WIDE_TIMEOUT_MS 1200UL   /* 连续宽黑/交叉口超过此时间判异常保护停车（ms） */
#endif

#ifndef TRACK_GAP_BRIDGE_MS
#define TRACK_GAP_BRIDGE_MS 80UL       /* 短断线桥接时间（ms）：前 80 ms 保持原差速冲过缺口 */
#endif

#ifndef TRACK_BRANCH_CONFIRM_MS
#define TRACK_BRANCH_CONFIRM_MS 40UL   /* 鱼骨连接侧枝过滤时间（ms）：短于此时间的侧枝直行忽略 */
#endif

#ifndef TRACK_START_CONFIRM_MS
#define TRACK_START_CONFIRM_MS 30UL    /* 发车前看到窄黑线的确认时间（ms） */
#endif

#ifndef TRACK_START_TIMEOUT_MS
#define TRACK_START_TIMEOUT_MS 1000UL  /* 发车后迟迟未见有效黑线的超时停车时间（ms） */
#endif

#ifndef TRACK_REACQUIRE_CONFIRM_MS
#define TRACK_REACQUIRE_CONFIRM_MS 30UL/* 丢线/交叉后重新捕线的连续确认时间（ms） */
#endif

#ifndef TRACK_RECOVERY_MS
#define TRACK_RECOVERY_MS 120UL        /* 重新捕线后的降速恢复平稳期时长（ms） */
#endif

#ifndef TRACK_RECOVERY_PERCENT
#define TRACK_RECOVERY_PERCENT 70      /* 恢复平稳期占空比比例（%） */
#endif

#ifndef TRACK_REACQUIRE_PERCENT
#define TRACK_REACQUIRE_PERCENT 50     /* 重新确认期占空比比例（%） */
#endif

#ifndef TRACK_AMBIGUOUS_PERCENT
#define TRACK_AMBIGUOUS_PERCENT 40     /* 左右对称分叉（无确定主干）时的低速直行比例（%） */
#endif

#ifndef TRACK_AMBIGUOUS_TIMEOUT_MS
#define TRACK_AMBIGUOUS_TIMEOUT_MS 500UL /* 对称分叉持续超时保护停车时间（ms） */
#endif

/* ---------- 编译期参数合法性检查（防止误填非法参数） ---------- */
#if GRAY_SENSOR_COUNT != 7
#error This board mapping requires exactly seven sensors
#endif
#if GRAY_SENSOR_BLACK_LEVEL != 0 && GRAY_SENSOR_BLACK_LEVEL != 1
#error GRAY_SENSOR_BLACK_LEVEL must be zero or one
#endif
#if GRAY_FILTER_SAMPLES < 1 || GRAY_FILTER_SAMPLES > 15 || (GRAY_FILTER_SAMPLES % 2) == 0
#error GRAY_FILTER_SAMPLES must be odd and between one and fifteen
#endif
#if TRACK_CONTROL_PERIOD_MS == 0 || TRACK_REACQUIRE_CONFIRM_MS == 0 || TRACK_START_CONFIRM_MS == 0
#error Control and line confirmation intervals must be nonzero
#endif
#if TRACK_RECOVERY_PERCENT > 100 || TRACK_REACQUIRE_PERCENT > 100 || TRACK_AMBIGUOUS_PERCENT > 100
#error Duty percentages cannot exceed one hundred
#endif
#if TRACK_SHARP_INNER_PERCENT < 0 || TRACK_SHARP_INNER_PERCENT > 50
#error TRACK_SHARP_INNER_PERCENT must be between 0 and 50
#endif
#if TRACK_SPEED_STEP < 1 || TRACK_DECEL_STEP < 1
#error Slew steps must be positive
#endif
#if XC_SAFE_DEBUG_MAX_DUTY < 15 || XC_SAFE_DEBUG_MAX_DUTY > 60
#error XC_SAFE_DEBUG_MAX_DUTY must be between 15 and 60
#endif
#if XC_BENCH_TEST_DUTY < 10 || XC_BENCH_TEST_DUTY > 50
#error XC_BENCH_TEST_DUTY must be between 10 and 50 for safe bench testing
#endif
#if XC_BENCH_PULSE_MS < 100 || XC_BENCH_PULSE_MS > 3000
#error XC_BENCH_PULSE_MS must be between 100 and 3000 ms
#endif
#if XC_BENCH_COMM_TIMEOUT_MS < 200 || XC_BENCH_COMM_TIMEOUT_MS > 5000
#error XC_BENCH_COMM_TIMEOUT_MS must be between 200 and 5000 ms
#endif
#if XC_LEGACY_PA10_GRAY7 && XC_ENABLE_SERIAL_CONSOLE
#error Pin conflict on PA10: XC_LEGACY_PA10_GRAY7 cannot be enabled together with XC_ENABLE_SERIAL_CONSOLE (USART1_RX)
#endif

#endif
