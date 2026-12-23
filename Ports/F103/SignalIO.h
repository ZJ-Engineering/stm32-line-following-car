#ifndef XC_SIGNAL_IO_H
#define XC_SIGNAL_IO_H
#include <stdint.h>

/* ============================================================================
 * STM32F103 声光提示硬件接口（SignalIO：有源蜂鸣器 + 指示灯 LED）
 * ----------------------------------------------------------------------------
 * 支持两种引脚模式（由宏 SIGNAL_USE_LED_PIN 控制）：
 *   1. 双脚独立模式（默认 SIGNAL_USE_LED_PIN = 1）：
 *      PB0 = 有源蜂鸣器控制端，PB1 = 独立 LED 指示灯。
 *   2. 单脚声光共驱模式（SIGNAL_USE_LED_PIN = 0，定义 XC_COEXIST_ENCODER_UART=1 时自动启用）：
 *      仅占用 PB0（有源蜂鸣器模块与并联限流 LED 同步声光提示），完全不初始化 PB1，
 *      将 PB1 腾给最左灰度探头 7，从而让“PA0/PA1 编码器 + PA9/PA10 全双工串口”同时在线！
 * ============================================================================ */

#if defined(XC_COEXIST_ENCODER_UART) && XC_COEXIST_ENCODER_UART
#ifndef SIGNAL_USE_LED_PIN
#define SIGNAL_USE_LED_PIN       0  /* 共存模式下仅用 PB0，腾出 PB1 给最左灰度探头 7 */
#endif
#endif

#ifndef SIGNAL_USE_LED_PIN
#define SIGNAL_USE_LED_PIN       1
#endif

#ifndef SIGNAL_BUZZER_PORT
#define SIGNAL_BUZZER_PORT       GPIOB
#define SIGNAL_BUZZER_PIN        GPIO_Pin_0
#define SIGNAL_BUZZER_RCC        RCC_APB2Periph_GPIOB
#define SIGNAL_BUZZER_ACTIVE_HI  1  /* 1=高电平响，0=低电平响 */
#endif

#ifndef SIGNAL_LED_PORT
#define SIGNAL_LED_PORT          GPIOB
#define SIGNAL_LED_PIN           GPIO_Pin_1
#define SIGNAL_LED_RCC           RCC_APB2Periph_GPIOB
#define SIGNAL_LED_ACTIVE_HI     1  /* 1=高电平亮，0=低电平亮 */
#endif

void SignalIO_Init(void);
void SignalIO_Set(uint8_t buzzer, uint8_t led);

#endif
