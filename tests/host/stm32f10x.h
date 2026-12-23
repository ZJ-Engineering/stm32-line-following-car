#ifndef TEST_STM32F10X_H
#define TEST_STM32F10X_H
#include <stdint.h>
#include <string.h>
typedef struct { uint16_t IDR, ODR; } GPIO_TypeDef;
typedef struct { uint16_t GPIO_Pin; int GPIO_Mode, GPIO_Speed; } GPIO_InitTypeDef;
typedef struct { uint16_t ccr[4]; uint8_t enabled, moe, channels[4]; uint32_t updates; } TIM_TypeDef;
typedef struct { int TIM_ClockDivision, TIM_CounterMode, TIM_Period, TIM_Prescaler, TIM_RepetitionCounter; } TIM_TimeBaseInitTypeDef;
typedef struct { int TIM_OCMode, TIM_OCPolarity, TIM_OutputState, TIM_Pulse; } TIM_OCInitTypeDef;
extern GPIO_TypeDef test_ports[3];
extern TIM_TypeDef test_timers[2];
#define GPIOA (&test_ports[0])
#define GPIOB (&test_ports[1])
#define GPIOC (&test_ports[2])
#define TIM1 (&test_timers[0])
#define TIM2 (&test_timers[1])
#define GPIO_Pin_0 (1U << 0)
#define GPIO_Pin_1 (1U << 1)
#define GPIO_Pin_2 (1U << 2)
#define GPIO_Pin_3 (1U << 3)
#define GPIO_Pin_4 (1U << 4)
#define GPIO_Pin_5 (1U << 5)
#define GPIO_Pin_6 (1U << 6)
#define GPIO_Pin_7 (1U << 7)
#define GPIO_Pin_8 (1U << 8)
#define GPIO_Pin_9 (1U << 9)
#define GPIO_Pin_10 (1U << 10)
#define GPIO_Pin_11 (1U << 11)
#define GPIO_Pin_12 (1U << 12)
#define GPIO_Pin_13 (1U << 13)
#define GPIO_Pin_14 (1U << 14)
#define GPIO_Pin_15 (1U << 15)
#define GPIO_Mode_IPU 0
#define GPIO_Mode_IPD 1
#define GPIO_Mode_Out_PP 2
#define GPIO_Mode_AF_PP 3
#define GPIO_Speed_50MHz 0
#define GPIO_Remap_SWJ_JTAGDisable 0
#define RCC_APB2Periph_GPIOA 1
#define RCC_APB2Periph_GPIOB 2
#define RCC_APB2Periph_GPIOC 4
#define RCC_APB2Periph_AFIO 8
#define RCC_APB2Periph_TIM1 16
#define RCC_APB1Periph_TIM2 32
#define ENABLE 1
#define TIM_CKD_DIV1 0
#define TIM_CounterMode_Up 0
#define TIM_OCMode_PWM1 0
#define TIM_OCPolarity_High 0
#define TIM_OutputState_Enable 1
#define TIM_OCPreload_Enable 1
#define RCC_APB2PeriphClockCmd(...) ((void)0)
#define RCC_APB1PeriphClockCmd(...) ((void)0)
#define GPIO_PinRemapConfig(...) ((void)0)
#define GPIO_Init(...) ((void)0)
#define GPIO_SetBits(port,pins) ((port)->ODR |= (uint16_t)(pins))
#define GPIO_ResetBits(port,pins) ((port)->ODR &= (uint16_t)~(pins))
#define GPIO_ReadInputDataBit(port,pin) (((port)->IDR & (pin)) != 0)
#define TIM_TimeBaseStructInit(p) memset((p), 0, sizeof(*(p)))
#define TIM_OCStructInit(p) memset((p), 0, sizeof(*(p)))
#define TIM_TimeBaseInit(...) ((void)0)
#define TIM_OC1Init(...) ((void)0)
#define TIM_OC3Init(...) ((void)0)
#define TIM_OC4Init(...) ((void)0)
#define TIM_OC1PreloadConfig(...) ((void)0)
#define TIM_OC3PreloadConfig(...) ((void)0)
#define TIM_OC4PreloadConfig(...) ((void)0)
#define TIM_SetCounter(...) ((void)0)
#define TIM_Cmd(timer,state) ((timer)->enabled = (state))
#define TIM_CtrlPWMOutputs(timer,state) ((timer)->moe = (state))
#define TIM_SetCompare1(t,v) ((t)->ccr[0] = (v))
#define TIM_SetCompare3(t,v) ((t)->ccr[2] = (v))
#define TIM_SetCompare4(t,v) ((t)->ccr[3] = (v))
/* Runtime hardware observations: these model calls, not STM32 timing. */
#define DISABLE 0
#define RESET 0
#define SET 1
#define RCC_FLAG_IWDGRST 1U
#define RCC_FLAG_WWDGRST 2U
#define RCC_FLAG_PORRST 4U
#define RCC_FLAG_SFTRST 8U
#define RCC_FLAG_LPWRRST 16U
#define RCC_FLAG_PINRST 32U
#define IWDG_WriteAccess_Enable 1
#define IWDG_Prescaler_32 32U
#define IWDG_FLAG_PVU 1U
#define IWDG_FLAG_RVU 2U
#define TIM_Channel_1 0
#define TIM_Channel_3 2
#define TIM_Channel_4 3
#define TIM_CCx_Disable 0
#define TIM_CCx_Enable 1
#define TIM_EventSource_Update 1
static uint32_t mock_reset_flags, mock_watchdog_feeds, mock_watchdog_reload;
static uint32_t mock_watchdog_prescaler, mock_watchdog_enabled, mock_watchdog_busy;
static uint32_t mock_primask;
#define RCC_GetFlagStatus(flag) ((mock_reset_flags & (flag)) != 0)
#define RCC_ClearFlag() (mock_reset_flags = 0)
#define IWDG_Enable() (mock_watchdog_enabled = 1)
#define IWDG_WriteAccessCmd(access) ((void)(access))
#define IWDG_SetPrescaler(value) (mock_watchdog_prescaler = (value))
#define IWDG_SetReload(value) (mock_watchdog_reload = (value))
#define IWDG_GetFlagStatus(flag) (mock_watchdog_busy != 0)
#define IWDG_ReloadCounter() (mock_watchdog_feeds++)
#define TIM_CCxCmd(timer,channel,state) ((timer)->channels[(channel)] = (state))
#define TIM_GenerateEvent(timer,event) ((timer)->updates++)
#define __get_PRIMASK() (mock_primask)
#define __disable_irq() (mock_primask = 1)
#define __set_PRIMASK(value) (mock_primask = (value))
#define NVIC_PriorityGroup_2 0U
#define NVIC_PriorityGroupConfig(group) ((void)(group))

#endif
