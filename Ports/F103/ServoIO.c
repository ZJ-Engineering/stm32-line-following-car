#include "ServoIO.h"
#include "stm32f10x.h"

void ServoIO_Init(void)
{
    GPIO_InitTypeDef gpio;
    TIM_TimeBaseInitTypeDef tb;
    TIM_OCInitTypeDef oc;

    RCC_APB1PeriphClockCmd(RCC_APB1Periph_TIM3, ENABLE);
    TIM_TimeBaseStructInit(&tb);
    TIM_OCStructInit(&oc);

#if SERVO_IO_PIN_GROUP == SERVO_IO_USE_PA6_PA7
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA, ENABLE);
    gpio.GPIO_Pin = GPIO_Pin_6 | GPIO_Pin_7;
    gpio.GPIO_Mode = GPIO_Mode_AF_PP;
    gpio.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOA, &gpio);
#else
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOB, ENABLE);
    gpio.GPIO_Pin = GPIO_Pin_0 | GPIO_Pin_1;
    gpio.GPIO_Mode = GPIO_Mode_AF_PP;
    gpio.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOB, &gpio);
#endif

    /* 72 MHz / (71 + 1) = 1 MHz (1 us); 20000 ticks = 20 ms (50 Hz) */
    tb.TIM_Prescaler = 71U;
    tb.TIM_Period = 19999U;
    tb.TIM_CounterMode = TIM_CounterMode_Up;
    tb.TIM_ClockDivision = TIM_CKD_DIV1;
    TIM_TimeBaseInit(TIM3, &tb);

    oc.TIM_OCMode = TIM_OCMode_PWM1;
    oc.TIM_OutputState = TIM_OutputState_Enable;
    oc.TIM_OCPolarity = TIM_OCPolarity_High;
    oc.TIM_Pulse = 1500U; /* 默认 90° 居中 */

#if SERVO_IO_PIN_GROUP == SERVO_IO_USE_PA6_PA7
    TIM_OC1Init(TIM3, &oc);
    TIM_OC1PreloadConfig(TIM3, TIM_OCPreload_Enable);
    TIM_OC2Init(TIM3, &oc);
    TIM_OC2PreloadConfig(TIM3, TIM_OCPreload_Enable);
#else
    TIM_OC3Init(TIM3, &oc);
    TIM_OC3PreloadConfig(TIM3, TIM_OCPreload_Enable);
    TIM_OC4Init(TIM3, &oc);
    TIM_OC4PreloadConfig(TIM3, TIM_OCPreload_Enable);
#endif

    TIM_ARRPreloadConfig(TIM3, ENABLE);
    TIM_Cmd(TIM3, ENABLE);
}

void ServoIO_SetPulseUs(uint8_t channel, uint16_t pulse_us)
{
    if(pulse_us < 500U) pulse_us = 500U;
    if(pulse_us > 2500U) pulse_us = 2500U;
#if SERVO_IO_PIN_GROUP == SERVO_IO_USE_PA6_PA7
    if(channel == 0U) TIM_SetCompare1(TIM3, pulse_us);
    else if(channel == 1U) TIM_SetCompare2(TIM3, pulse_us);
#else
    if(channel == 0U) TIM_SetCompare3(TIM3, pulse_us);
    else if(channel == 1U) TIM_SetCompare4(TIM3, pulse_us);
#endif
}
