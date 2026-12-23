#include "stm32f10x.h"
#include "Delay.h"
#include "Key.h"

#define KEY_DEBOUNCE_MS 20UL
#define KEY_LONG_MS     800UL

static Buttons buttons;

void Key_Init(void)
{
    GPIO_InitTypeDef gpio;
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOB, ENABLE);
    gpio.GPIO_Speed = GPIO_Speed_50MHz;
    gpio.GPIO_Mode = GPIO_Mode_IPD;
    gpio.GPIO_Pin = KEY_UP_PIN;
    GPIO_Init(KEY_UP_PORT, &gpio);
    gpio.GPIO_Mode = GPIO_Mode_IPU;
    gpio.GPIO_Pin = KEY_DOWN_PIN;
    GPIO_Init(KEY_DOWN_PORT, &gpio);
    Buttons_Init(&buttons, KEY_DEBOUNCE_MS, KEY_LONG_MS);
    (void)Key_GetEvent();
}

uint8_t Key_IsPressed(uint8_t key_num)
{
    if(key_num == 1)
        return GPIO_ReadInputDataBit(KEY_UP_PORT, KEY_UP_PIN) != 0;
    if(key_num == 2)
        return GPIO_ReadInputDataBit(KEY_DOWN_PORT, KEY_DOWN_PIN) == 0;
    return 0;
}

KeyEvent Key_GetEvent(void)
{
    return Buttons_Update(&buttons, Delay_GetTick(), Key_IsPressed(1), Key_IsPressed(2));
}
