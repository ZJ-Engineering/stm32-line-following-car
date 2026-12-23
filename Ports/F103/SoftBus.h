#ifndef XC_SOFTBUS_H
#define XC_SOFTBUS_H
#include "RegIO.h"

/* ============================================================================
 * STM32F103 软件 I2C 总线驱动（SoftBus）
 * ----------------------------------------------------------------------------
 * 1. 默认引脚：SCL = PB14，SDA = PB15（不与 OLED 的 PB6/PB7 冲突）。
 * 2. MPU6050（0x68）与 URM09（0x11）可直接并联共用这两根线！
 * 3. 两线须接 3.3V 上拉电阻（常见模块自带 4.7kΩ 上拉，无需重复焊）。
 * 4. 换引脚只改下方宏定义；所有等待均带超时上限，绝不会卡死触发看门狗！
 * 5. 使用顺序：先 Delay_Init()，再 SoftBus_Init()，最后初始化 MPU6050 / URM09。
 * ============================================================================ */

#ifndef SOFTBUS_GPIO_PORT
#define SOFTBUS_GPIO_PORT  GPIOB
#define SOFTBUS_GPIO_RCC   RCC_APB2Periph_GPIOB
#define SOFTBUS_SCL_PIN    GPIO_Pin_14
#define SOFTBUS_SDA_PIN    GPIO_Pin_15
#endif

extern const RegIO SoftBus;

/* 初始化引脚并尝试 9 时钟总线恢复；返回 1=总线空闲就绪，0=总线被拉死/未上拉 */
uint8_t SoftBus_Init(void);

#endif
