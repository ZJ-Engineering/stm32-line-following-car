#ifndef __KEY_H
#define __KEY_H

#include "stm32f10x.h"

// 按键引脚定义（恢复原有定义）
#define KEY_UP_PIN      GPIO_Pin_5      // PB5 - 加速/功能1键
#define KEY_UP_PORT     GPIOB

#define KEY_DOWN_PIN    GPIO_Pin_10     // PB10 - 减速/功能2键
#define KEY_DOWN_PORT   GPIOB

#include "Buttons.h"

// 函数声明
void Key_Init(void);
KeyEvent Key_GetEvent(void);
uint8_t Key_IsPressed(uint8_t key_num);

#endif
