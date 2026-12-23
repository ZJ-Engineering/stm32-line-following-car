#include "stm32f10x.h"
#include "LED.h"

void LED_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStructure;
    RCC_APB2PeriphClockCmd(BOARD_LED_RCC, ENABLE);

    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_Out_PP;
    GPIO_InitStructure.GPIO_Pin = BOARD_LED1_PIN | BOARD_LED2_PIN;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_2MHz;
    GPIO_Init(BOARD_LED_PORT, &GPIO_InitStructure);

    LED1_OFF();
    LED2_OFF();
}

void LED1_ON(void)
{
    GPIO_WriteBit(BOARD_LED_PORT, BOARD_LED1_PIN, BOARD_LED_ACTIVE_HI ? Bit_SET : Bit_RESET);
}

void LED1_OFF(void)
{
    GPIO_WriteBit(BOARD_LED_PORT, BOARD_LED1_PIN, BOARD_LED_ACTIVE_HI ? Bit_RESET : Bit_SET);
}

void LED1_Turn(void)
{
    if(GPIO_ReadOutputDataBit(BOARD_LED_PORT, BOARD_LED1_PIN) == 0)
        GPIO_SetBits(BOARD_LED_PORT, BOARD_LED1_PIN);
    else
        GPIO_ResetBits(BOARD_LED_PORT, BOARD_LED1_PIN);
}

void LED2_ON(void)
{
    GPIO_WriteBit(BOARD_LED_PORT, BOARD_LED2_PIN, BOARD_LED_ACTIVE_HI ? Bit_SET : Bit_RESET);
}

void LED2_OFF(void)
{
    GPIO_WriteBit(BOARD_LED_PORT, BOARD_LED2_PIN, BOARD_LED_ACTIVE_HI ? Bit_RESET : Bit_SET);
}

void LED2_Turn(void)
{
    if(GPIO_ReadOutputDataBit(BOARD_LED_PORT, BOARD_LED2_PIN) == 0)
        GPIO_SetBits(BOARD_LED_PORT, BOARD_LED2_PIN);
    else
        GPIO_ResetBits(BOARD_LED_PORT, BOARD_LED2_PIN);
}
