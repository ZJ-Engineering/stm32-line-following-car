#ifndef __GRAY_SENSOR_H
#define __GRAY_SENSOR_H

#include "stm32f10x.h"
#include "Tracker.h"

/* ============================================================================
 * 七路灰度传感器引脚定义（物理顺序：1 最右 -> 7 最左）
 * ----------------------------------------------------------------------------
 * 最左探头 7（原车 PA10）在启用串口时的三种标准无冲突配置：
 *   1. 默认不定义串口宏：探头 7 用原车 PA10。
 *   2. 定义 XC_USART1_FULL_DUPLEX=1 且 XC_COEXIST_ENCODER_UART=1（主力推荐全能共存方案！）：
 *      - PA9/PA10 给全双工串口（蓝牙在线调参 CmdTune / 视觉 / 双车通信）
 *      - PA0/PA1  完整留给左右轮编码器（EncoderIO）
 *      - PB0      给 SignalIO 单脚声光提示（SIGNAL_USE_LED_PIN 自动为 0）
 *      - PB1      给最左灰度探头 7（零冲突！）
 *   3. 仅定义 XC_USART1_FULL_DUPLEX=1（不接编码器，需 PB0+PB1 双脚独立蜂鸣器与LED）：
 *      - 探头 7 默认改接空闲脚 PA0。
 *   4. 定义 XC_USART1_RX=1（仅单向收串口 RX）：探头 7 改接 PA9。
 * ============================================================================ */

#define GRAY_SENSOR_1_PIN    GPIO_Pin_11   /* PB11 - 物理位置 1（最右边） */
#define GRAY_SENSOR_1_PORT   GPIOB
#define GRAY_SENSOR_2_PIN    GPIO_Pin_15   /* PC15 - 物理位置 2 */
#define GRAY_SENSOR_2_PORT   GPIOC
#define GRAY_SENSOR_3_PIN    GPIO_Pin_14   /* PC14 - 物理位置 3 */
#define GRAY_SENSOR_3_PORT   GPIOC
#define GRAY_SENSOR_4_PIN    GPIO_Pin_13   /* PC13 - 物理位置 4（正中间） */
#define GRAY_SENSOR_4_PORT   GPIOC
#define GRAY_SENSOR_5_PIN    GPIO_Pin_12   /* PA12 - 物理位置 5 */
#define GRAY_SENSOR_5_PORT   GPIOA
#define GRAY_SENSOR_6_PIN    GPIO_Pin_15   /* PA15 - 物理位置 6 */
#define GRAY_SENSOR_6_PORT   GPIOA

#if defined(XC_LEGACY_PA10_GRAY7) && XC_LEGACY_PA10_GRAY7
#define GRAY_SENSOR_7_PORT   GPIOA
#define GRAY_SENSOR_7_PIN    GPIO_Pin_10   /* PA10 - 旧版硬件兼容位置 7（必须关闭 USART1） */
#define GRAY_SENSOR_7_IS_PA10 1
#elif defined(XC_USART1_FULL_DUPLEX) && XC_USART1_FULL_DUPLEX
#ifndef GRAY_SENSOR_7_ALT_PORT
#if defined(XC_COEXIST_ENCODER_UART) && XC_COEXIST_ENCODER_UART
#define GRAY_SENSOR_7_ALT_PORT GPIOB
#define GRAY_SENSOR_7_ALT_PIN  GPIO_Pin_1  /* 编码器(PA0/1) + 全双工串口(PA9/10) 共存时，探头7接 PB1 */
#define GRAY_SENSOR_7_IS_PB1   1
#else
#define GRAY_SENSOR_7_ALT_PORT GPIOA
#define GRAY_SENSOR_7_ALT_PIN  GPIO_Pin_0  /* 不接编码器时，探头7接 PA0，保留 PB0+PB1 双脚声光 */
#define GRAY_SENSOR_7_IS_PA0   1
#endif
#endif
#define GRAY_SENSOR_7_PORT   GRAY_SENSOR_7_ALT_PORT
#define GRAY_SENSOR_7_PIN    GRAY_SENSOR_7_ALT_PIN
#elif defined(XC_USART1_RX) && XC_USART1_RX
#define GRAY_SENSOR_7_PORT   GPIOA
#define GRAY_SENSOR_7_PIN    GPIO_Pin_9    /* 仅释放 PA10(RX) 时最左探头改接 PA9 */
#define GRAY_SENSOR_7_IS_PA9 1
#else
#define GRAY_SENSOR_7_PORT   GPIOA
#define GRAY_SENSOR_7_PIN    GPIO_Pin_10   /* PA10 - 未启用串口时的默认位置 7 */
#define GRAY_SENSOR_7_IS_PA10 1
#endif

#include "BoardPins.h"

TrackingDiagnostics GraySensor_GetDiagnostics(void);

void GraySensor_Init(void);
void GraySensor_UpdateAll(void);
void GraySensor_ResetTracking(void);
PID_Controller GraySensor_GetPIDState(void);
uint8_t GraySensor_SetPIDGains(float kp, float ki, float kd);
void GraySensor_GetPIDGains(float *kp, float *ki, float *kd);
void GraySensor_ResetPIDDefaults(void);
uint8_t GraySensor_TrackingStopped(void);
TrackingStopReason GraySensor_GetStopReason(void);
void GraySensor_Calibrate(void);
uint8_t GraySensor_GetDigitalValue(uint8_t sensor_num);
SensorStatus GraySensor_GetStatus(uint8_t sensor_num);
uint8_t GraySensor_GetPattern(void);
int8_t GraySensor_CalculateError(void);
TrackingStatus GraySensor_GetTrackingStatus(void);
uint8_t GraySensor_IsSharpTurn(void);
uint8_t GraySensor_IsCrossRoad(void);
uint8_t GraySensor_IsLineLost(void);
void GraySensor_CalculateTrackingSpeeds(uint8_t base_speed, int8_t *left_speed, int8_t *right_speed);
void GraySensor_DisplayValues(void);
void GraySensor_ResetStats(void);
TrackingStats GraySensor_GetStats(void);

#endif
