#include "SwitchIO.h"
#include "stm32f10x.h"

void SwitchIO_Init(void)
{
    GPIO_InitTypeDef gpio;
    RCC_APB2PeriphClockCmd(SWITCH_IO_RCC, ENABLE);
    gpio.GPIO_Pin = SWITCH_IO_PIN;
    gpio.GPIO_Mode = SWITCH_IO_ACTIVE_LOW ? GPIO_Mode_IPU : GPIO_Mode_IPD;
    gpio.GPIO_Speed = GPIO_Speed_2MHz;
    GPIO_Init(SWITCH_IO_PORT, &gpio);
}

uint8_t SwitchIO_ReadRaw(void)
{
    uint8_t level = GPIO_ReadInputDataBit(SWITCH_IO_PORT, SWITCH_IO_PIN);
    return (uint8_t)(SWITCH_IO_ACTIVE_LOW ? (level == 0U) : (level != 0U));
}
