#ifndef XC_SERVO_IO_H
#define XC_SERVO_IO_H
#include <stdint.h>

/* ============================================================================
 * STM32F103 双路 50 Hz 舵机硬件驱动（ServoIO，使用空闲 TIM3，保留 PA6/PA7 STBY）
 * ----------------------------------------------------------------------------
 * 72 MHz 系统时钟下，TIM3 配置为 PSC = 71（1 us/步），ARR = 19999（20 ms = 50 Hz）。
 * 直接把 Modules/Servo.h 算出的 pulse_us（500..2500 us）传入即可驱动标准舵机！
 *
 * 默认引脚（完整保留 PA6/PA7 TB6612 STBY 故障关断！）：
 *   - 舵机通道 0（TIM3_CH3）-> PB0
 *   - 舵机通道 1（TIM3_CH4）-> PB1
 * 互斥提示：
 *   - PB0/PB1 与 SignalIO（蜂鸣器/LED）和 EncoderIO AB 双相 B 相互斥，切勿在同一工程中同时启用。
 *   - 仅当换用更高引脚数的自定义底板（不再把 PA6/PA7 用作 STBY）时，才允许显式定义
 *     SERVO_IO_PIN_GROUP = SERVO_IO_USE_PA6_PA7。
 *
 * 供电提醒：舵机必须由独立 5V BEC / 降压模块供电，GND 与 STM32 共地，
 *           严禁直接从 STM32 板载 3.3V 取电！
 * ============================================================================ */

#define SERVO_IO_USE_PB0_PB1  0
#define SERVO_IO_USE_PA6_PA7  1

#ifndef SERVO_IO_PIN_GROUP
#define SERVO_IO_PIN_GROUP    SERVO_IO_USE_PB0_PB1
#endif

/* 初始化 TIM3 双路 50 Hz 舵机 PWM，初始输出 1500 us（90° 居中） */
void ServoIO_Init(void);

/* 设置舵机脉宽：channel = 0（舵机1）或 1（舵机2）；pulse_us 自动限幅到 500..2500 us */
void ServoIO_SetPulseUs(uint8_t channel, uint16_t pulse_us);

#endif
