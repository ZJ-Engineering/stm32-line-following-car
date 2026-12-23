#ifndef __TIMER_H
#define __TIMER_H

void Timer_Init(void);					//定时中断初始化，周期1s
void Timer_Init_ms(uint16_t xms);		//定时中断初始化，周期xms毫秒，范围1~6553
uint32_t Timer_GetTick_ms(void);		//获取系统运行的毫秒计数（由定时中断累加）

#endif
