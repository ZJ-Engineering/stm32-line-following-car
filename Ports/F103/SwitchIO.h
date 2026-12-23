#ifndef XC_SWITCH_IO_H
#define XC_SWITCH_IO_H
#include <stdint.h>

/* ============================================================================
 * STM32F103 外部开关量输入接口（SwitchIO）
 * ----------------------------------------------------------------------------
 * 用途：读取光电对管（装/取物检测）、微动碰撞开关、金属/红外接近开关。
 * 换引脚或改触发电平只改下方宏定义；读出的 0/1 结果建议直接送入 Modules/SwitchIn 防抖。
 * ============================================================================ */

#ifndef SWITCH_IO_PORT
#define SWITCH_IO_PORT       GPIOA
#define SWITCH_IO_PIN        GPIO_Pin_1   /* 默认空闲脚 PA1（不与 PB0/PB1 声光冲突，与右轮编码器 PA1 互斥） */
#define SWITCH_IO_RCC        RCC_APB2Periph_GPIOA
#define SWITCH_IO_ACTIVE_LOW 1            /* 1=低电平触发（常见光电/微动接地），0=高电平触发 */
#endif

/* 初始化外部开关引脚 */
void SwitchIO_Init(void);

/* 读取当前原始归一化状态：1=已触发，0=未触发 */
uint8_t SwitchIO_ReadRaw(void);

#endif
