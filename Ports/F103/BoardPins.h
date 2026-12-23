#ifndef XC_BOARD_PINS_H
#define XC_BOARD_PINS_H

/* ============================================================================
 * STM32F103C8T6（48 脚）基础车与全能扩展共存板级总配置（BoardPins.h）
 * ----------------------------------------------------------------------------
 * 一、主力推荐“五大能力全共存”标准接线（定义 XC_USART1_FULL_DUPLEX=1 与 XC_COEXIST_ENCODER_UART=1）：
 *   在完整保留两块 TB6612 四路独立驱动与 PA6/PA7 STBY 硬件故障关断的前提下，
 *   将 7 个空闲 GPIO（PA0, PA1, PA9, PB0, PB1, PB14, PB15）零冲突分配如下：
 *     - PA0 / PA1   : 左右轮编码器 A 相（EncoderIO 模式 0 + Odom_UpdateWithDir 有符号融合测速定距）
 *     - PA9 / PA10  : 全双工串口 SerialIO（蓝牙在线调参 CmdTune / 视觉 Vision / 双车通信 SerialLink）
 *     - PB1         : 七路灰度最左探头 7（原 PA10 迁入）
 *     - PB0         : 声光同步提示 SignalIO（SIGNAL_USE_LED_PIN=0，单脚驱蜂鸣器与并联指示灯）
 *     - PB14 / PB15 : 软件 I2C SoftBus（同时并联 MPU6050 0x68 陀螺仪 + URM09 0x11 超声波）
 *   => 循迹、编码器定距闭环、陀螺仪无轨直行、超声波跟车避障、蓝牙在线调参/视觉、声光提示全部同时可用！
 *
 * 二、基础车硬件基线（默认 Project.uvprojx / Target 1，无需改原车任何一根线）：
 *   - 电机驱动拓扑宏 XC_TB6612_SINGLE_2CH：默认 0（双 TB6612 四路）；1 为单块双路应急备选。
 *   - PWM 10 kHz（ARR=99, PSC=71），正转方向改 Hardware/motor.h 的 CORRECT_MOTOR_*_DIR，
 *     黑白极性改 Hardware/TrackConfig.h 的 GRAY_SENSOR_BLACK_LEVEL（PC13~15 须确保 3.3V 逻辑）。
 *
 * 三、全局 NVIC 中断优先级（仅在 main/板级入口调用一次 NVIC_PriorityGroup_2）：
 *   - HardFault / Mem / Bus / Usage : 硬件最高异常 -> Runtime_DisableDrive() 拉低 PA6/PA7
 *   - SysTick_IRQn（1 ms 时钟 + 50 ms 停机监控）: 抢占 0，子 0（Delay_Init 设置）
 *   - EXTI0_IRQn / EXTI1_IRQn（左右编码器）      : 抢占 1，子 0 / 1
 *   - USART1_IRQn（全双工串口 SerialIO/VisionRx）: 抢占 2，子 0
 * ============================================================================ */

#ifndef XC_TB6612_SINGLE_2CH
#define XC_TB6612_SINGLE_2CH       0
#endif

#ifndef XC_COEXIST_ENCODER_UART
#define XC_COEXIST_ENCODER_UART    0  /* 1 = 启用编码器(PA0/1) + 全双工串口(PA9/10) + 单脚声光(PB0) + 探头7(PB1) 共存 */
#endif

/* ---------- 当前工程启用的扩展外设声明（编译期引脚互斥防呆检查） ---------- */
#ifndef XC_USE_USART1_FULL_DUPLEX
#define XC_USE_USART1_FULL_DUPLEX  0
#endif
#ifndef XC_USE_USART1_RX_ONLY
#define XC_USE_USART1_RX_ONLY      0
#endif
#ifndef XC_USE_ENCODER_SINGLE
#define XC_USE_ENCODER_SINGLE      0
#endif
#ifndef XC_USE_ENCODER_AB
#define XC_USE_ENCODER_AB          0
#endif
#ifndef XC_USE_SIGNAL_IO
#define XC_USE_SIGNAL_IO           0
#endif
#ifndef XC_USE_SERVO_IO
#define XC_USE_SERVO_IO            0
#endif
#ifndef XC_USE_SWITCH_IO
#define XC_USE_SWITCH_IO           0
#endif
#ifndef XC_USE_SOFTBUS_I2C
#define XC_USE_SOFTBUS_I2C         0
#endif

/* ---------- 编译期引脚互斥防呆检查 ---------- */
#if XC_USE_USART1_FULL_DUPLEX && XC_USE_USART1_RX_ONLY
#error Pin conflict: XC_USE_USART1_FULL_DUPLEX and XC_USE_USART1_RX_ONLY are mutually exclusive
#endif

#if XC_USE_ENCODER_SINGLE && XC_USE_ENCODER_AB
#error Pin conflict: Choose either XC_USE_ENCODER_SINGLE or XC_USE_ENCODER_AB
#endif

/* 未开共存宏时，全双工串口默认把探头 7 放 PA0，此时与编码器 PA0 冲突；开启 XC_COEXIST_ENCODER_UART=1 则探头 7 走 PB1 零冲突 */
#if XC_USE_USART1_FULL_DUPLEX && (XC_USE_ENCODER_SINGLE || XC_USE_ENCODER_AB) && !XC_COEXIST_ENCODER_UART && !defined(GRAY_SENSOR_7_ALT_PIN)
#error Pin conflict on PA0: Define XC_COEXIST_ENCODER_UART=1 to move GraySensor 7 to PB1 and SignalIO to single-pin PB0
#endif

/* 共存模式下 PB1 已分配给灰度探头 7，因此不可同时占用 PB0/PB1 双脚的 AB 双相 B 相或双路舵机 */
#if XC_COEXIST_ENCODER_UART && (XC_USE_ENCODER_AB || XC_USE_SERVO_IO)
#error Pin conflict on PB1: XC_COEXIST_ENCODER_UART uses PB1 for GraySensor 7; use XC_USE_ENCODER_SINGLE (PA0/PA1)
#endif

#if XC_USE_SWITCH_IO && (XC_USE_ENCODER_SINGLE || XC_USE_ENCODER_AB) && !defined(SWITCH_IO_PIN)
#error Pin conflict on PA1: Default SwitchIO uses PA1, colliding with EncoderIO PA1
#endif

#if (XC_USE_SIGNAL_IO + XC_USE_SERVO_IO + XC_USE_ENCODER_AB) > 1
#error Pin conflict on PB0/PB1: SignalIO, ServoIO and EncoderIO AB B-phase share PB0/PB1
#endif

#endif
