#ifndef XC_ENCODER_IO_H
#define XC_ENCODER_IO_H
#include <stdint.h>

/* ============================================================================
 * STM32F103 编码器硬件接口（EncoderIO，左右完全对称，保留 PA6/PA7 STBY 关断）
 * ----------------------------------------------------------------------------
 * 通过顶部宏 ENCODER_IO_MODE 一键切换三种左右对称的编码器模式：
 *
 *   [模式 0] ENCODER_IO_MODE_SINGLE（默认，2 根线，1 倍频单相）：
 *       左轮 A 相 -> PA0（EXTI0 上升沿），右轮 A 相 -> PA1（EXTI1 上升沿）。
 *       不占 PB0/PB1（可与 SignalIO 声光、SoftBus 陀螺仪/超声、VisionRx PA10 同时共存）。
 *
 *   [模式 1] ENCODER_IO_MODE_AB_1X（4 根线，AB 双相 1 倍频硬件判向）：
 *       左轮 A=PA0、B=PB0（可改宏）；右轮 A=PA1、B=PB1（可改宏）。
 *       保留 PA6/PA7 TB6612 STBY 故障关断！注意：PB0/PB1 与 SignalIO 声光、ServoIO 舵机互斥。
 *
 *   [模式 2] ENCODER_IO_MODE_AB_2X（4 根线，AB 双相双边沿 2 倍频高精度判向）：
 *       接线与模式 1 完全相同，A 相双边沿触发结合 A/B 电平判向，左右对称 2 倍频。
 *
 * NVIC 中断配置约定：
 *   本驱动绝不修改全局 NVIC_PriorityGroup！请在 main() 最开头统一调用一次
 *   NVIC_PriorityGroupConfig(NVIC_PriorityGroup_2)，本驱动只设置 EXTI0/EXTI1 自身优先级。
 * ============================================================================ */

#define ENCODER_IO_MODE_SINGLE  0
#define ENCODER_IO_MODE_AB_1X   1
#define ENCODER_IO_MODE_AB_2X   2

#ifndef ENCODER_IO_MODE
#define ENCODER_IO_MODE         ENCODER_IO_MODE_SINGLE
#endif

/* AB 双相模式 B 相默认引脚：PB0(左B)、PB1(右B) —— 完整保留 PA6/PA7 给 TB6612 STBY！ */
#ifndef ENCODER_LEFT_B_PORT
#define ENCODER_LEFT_B_PORT     GPIOB
#define ENCODER_LEFT_B_PIN      GPIO_Pin_0
#define ENCODER_LEFT_B_RCC      RCC_APB2Periph_GPIOB
#endif

#ifndef ENCODER_RIGHT_B_PORT
#define ENCODER_RIGHT_B_PORT    GPIOB
#define ENCODER_RIGHT_B_PIN     GPIO_Pin_1
#define ENCODER_RIGHT_B_RCC     RCC_APB2Periph_GPIOB
#endif

/* 中断抢占/子优先级（在全局 NVIC_PriorityGroup_2 下，默认抢占 1 高于串口 2、低于 SysTick 0） */
#ifndef ENCODER_IO_PREEMPT_PRIO
#define ENCODER_IO_PREEMPT_PRIO 1
#endif

/* 若向前推车时某侧有符号读数为负，把对应的 INVERT 宏改成 1 即可独立反相 */
#ifndef ENCODER_LEFT_INVERT
#define ENCODER_LEFT_INVERT     0
#endif
#ifndef ENCODER_RIGHT_INVERT
#define ENCODER_RIGHT_INVERT    0
#endif

/* 初始化编码器引脚与本外设中断（须先在板级初始化完成 NVIC_PriorityGroupConfig） */
void EncoderIO_Init(void);

/* 读取无符号累计脉冲总数（始终递增，兼容 Odom_Update） */
void EncoderIO_Read(uint32_t *left, uint32_t *right);

/* 读取有符号累计脉冲数（正转递增、反转递减，推荐配合 Odom_UpdateSigned） */
void EncoderIO_ReadSigned(int32_t *left, int32_t *right);

#endif
