#include "SignalIO.h"
#include "stm32f10x.h"

void SignalIO_Init(void)
{
    GPIO_InitTypeDef gpio;
#if SIGNAL_USE_LED_PIN
    RCC_APB2PeriphClockCmd(SIGNAL_BUZZER_RCC | SIGNAL_LED_RCC, ENABLE);
#else
    RCC_APB2PeriphClockCmd(SIGNAL_BUZZER_RCC, ENABLE);
#endif
    gpio.GPIO_Mode = GPIO_Mode_Out_PP;
    gpio.GPIO_Speed = GPIO_Speed_2MHz;

    SignalIO_Set(0U, 0U);
    gpio.GPIO_Pin = SIGNAL_BUZZER_PIN;
    GPIO_Init(SIGNAL_BUZZER_PORT, &gpio);
#if SIGNAL_USE_LED_PIN
    gpio.GPIO_Pin = SIGNAL_LED_PIN;
    GPIO_Init(SIGNAL_LED_PORT, &gpio);
#endif
    SignalIO_Set(0U, 0U);
}

void SignalIO_Set(uint8_t buzzer, uint8_t led)
{
#if SIGNAL_USE_LED_PIN
    uint8_t bz_lvl = (uint8_t)((buzzer != 0U) ? SIGNAL_BUZZER_ACTIVE_HI : !SIGNAL_BUZZER_ACTIVE_HI);
    uint8_t ld_lvl = (uint8_t)((led != 0U) ? SIGNAL_LED_ACTIVE_HI : !SIGNAL_LED_ACTIVE_HI);
    GPIO_WriteBit(SIGNAL_BUZZER_PORT, SIGNAL_BUZZER_PIN, bz_lvl ? Bit_SET : Bit_RESET);
    GPIO_WriteBit(SIGNAL_LED_PORT, SIGNAL_LED_PIN, ld_lvl ? Bit_SET : Bit_RESET);
#else
    /* 单脚声光共驱：buzzer 或 led 任一请求提示均驱动 PB0，绝不触碰 PB1 */
    uint8_t on = (uint8_t)((buzzer != 0U) || (led != 0U));
    uint8_t bz_lvl = (uint8_t)(on ? SIGNAL_BUZZER_ACTIVE_HI : !SIGNAL_BUZZER_ACTIVE_HI);
    GPIO_WriteBit(SIGNAL_BUZZER_PORT, SIGNAL_BUZZER_PIN, bz_lvl ? Bit_SET : Bit_RESET);
#endif
}
