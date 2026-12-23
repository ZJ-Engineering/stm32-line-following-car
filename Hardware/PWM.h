#ifndef __PWM_H
#define __PWM_H

#include "stm32f10x.h"

// PWM初始化
void PWM_Init(void);

// 电机PWM设置函数（保持原有接口）
void PWM_SetMotorA(uint16_t Compare);   // 左前电机
void PWM_SetMotorB(uint16_t Compare);   // 右前电机
void PWM_SetMotorC(uint16_t Compare);   // 左后电机
void PWM_SetMotorD(uint16_t Compare);   // 右后电机

#endif
