#ifndef __LED_H
#define __LED_H

/* ============================================================================
 * 安全 LED 指示灯驱动（已移除旧模板冲突的 PA1/PA2！）
 * ----------------------------------------------------------------------------
 * 注意：PA2 是左前轮电机 A 的 PWM 通道（TIM2_CH3），绝对禁止用作 LED！
 * 本文件已默认改为安全空闲脚 PB1（LED1）和 PB0（LED2），高电平点亮。
 * 如需更改引脚或极性，修改下方宏定义即可。
 * ============================================================================ */

#ifndef BOARD_LED_PORT
#define BOARD_LED_PORT       GPIOB
#define BOARD_LED_RCC        RCC_APB2Periph_GPIOB
#define BOARD_LED1_PIN       GPIO_Pin_1
#define BOARD_LED2_PIN       GPIO_Pin_0
#define BOARD_LED_ACTIVE_HI  1
#endif

void LED_Init(void);
void LED1_ON(void);
void LED1_OFF(void);
void LED1_Turn(void);
void LED2_ON(void);
void LED2_OFF(void);
void LED2_Turn(void);

#endif
