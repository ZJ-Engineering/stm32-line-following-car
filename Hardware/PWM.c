#include "stm32f10x.h"
#include "PWM.h"

// 初始化两个定时器的PWM输出
void PWM_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStructure;
    TIM_TimeBaseInitTypeDef TIM_TimeBaseInitStructure;
    TIM_OCInitTypeDef TIM_OCInitStructure;
    
    // 1. 使能时钟
    RCC_APB1PeriphClockCmd(RCC_APB1Periph_TIM2, ENABLE);
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_TIM1 | RCC_APB2Periph_GPIOA | RCC_APB2Periph_AFIO, ENABLE);

    TIM_TimeBaseStructInit(&TIM_TimeBaseInitStructure);
    TIM_OCStructInit(&TIM_OCInitStructure);
    
    // 2. 配置PWM引脚为复用推挽输出
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_AF_PP;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
#if defined(XC_TB6612_SINGLE_2CH) && XC_TB6612_SINGLE_2CH
    GPIO_InitStructure.GPIO_Pin = GPIO_Pin_2 | GPIO_Pin_8;
#else
    GPIO_InitStructure.GPIO_Pin = GPIO_Pin_2 | GPIO_Pin_3 | GPIO_Pin_8 | GPIO_Pin_11;
#endif
    GPIO_Init(GPIOA, &GPIO_InitStructure);
    
    // 3. 配置TIM2（控制左侧两个电机：A和C）
    TIM_TimeBaseInitStructure.TIM_ClockDivision = TIM_CKD_DIV1;
    TIM_TimeBaseInitStructure.TIM_CounterMode = TIM_CounterMode_Up;
    TIM_TimeBaseInitStructure.TIM_Period = 99;        // ARR = 99
    TIM_TimeBaseInitStructure.TIM_Prescaler = 71;     // PSC = 71
    TIM_TimeBaseInitStructure.TIM_RepetitionCounter = 0;
    TIM_TimeBaseInit(TIM2, &TIM_TimeBaseInitStructure);
    
    // TIM2通道3（PA2）→ 左前电机A（或单块双路模式左路）
    TIM_OCInitStructure.TIM_OCMode = TIM_OCMode_PWM1;
    TIM_OCInitStructure.TIM_OCPolarity = TIM_OCPolarity_High;
    TIM_OCInitStructure.TIM_OutputState = TIM_OutputState_Enable;
    TIM_OCInitStructure.TIM_Pulse = 0;
    TIM_OC3Init(TIM2, &TIM_OCInitStructure);
    TIM_OC3PreloadConfig(TIM2, TIM_OCPreload_Enable);
    
#if !(defined(XC_TB6612_SINGLE_2CH) && XC_TB6612_SINGLE_2CH)
    // TIM2通道4（PA3）→ 左后电机C
    TIM_OCInitStructure.TIM_Pulse = 0;
    TIM_OC4Init(TIM2, &TIM_OCInitStructure);
    TIM_OC4PreloadConfig(TIM2, TIM_OCPreload_Enable);
#endif
    
    // 4. 配置TIM1（控制右侧电机）
    TIM_TimeBaseInitStructure.TIM_Period = 99;
    TIM_TimeBaseInitStructure.TIM_Prescaler = 71;
    TIM_TimeBaseInit(TIM1, &TIM_TimeBaseInitStructure);
    
    // TIM1通道1（PA8）→ 右前电机B（或单块双路模式右路）
    TIM_OCInitStructure.TIM_OCMode = TIM_OCMode_PWM1;
    TIM_OCInitStructure.TIM_OCPolarity = TIM_OCPolarity_High;
    TIM_OCInitStructure.TIM_OutputState = TIM_OutputState_Enable;
    TIM_OCInitStructure.TIM_Pulse = 0;
    TIM_OC1Init(TIM1, &TIM_OCInitStructure);
    TIM_OC1PreloadConfig(TIM1, TIM_OCPreload_Enable);
    
#if !(defined(XC_TB6612_SINGLE_2CH) && XC_TB6612_SINGLE_2CH)
    // TIM1通道4（PA11）→ 右后电机D
    TIM_OCInitStructure.TIM_Pulse = 0;
    TIM_OC4Init(TIM1, &TIM_OCInitStructure);
    TIM_OC4PreloadConfig(TIM1, TIM_OCPreload_Enable);
#endif
    
    // 5. 使能定时器并同步启动
    TIM_SetCounter(TIM2, 0);
    TIM_SetCounter(TIM1, 0);
    
    TIM_Cmd(TIM2, ENABLE);
    TIM_Cmd(TIM1, ENABLE);
    TIM_CtrlPWMOutputs(TIM1, ENABLE);
}

// Compare is duty percent (0..100); ARR=99 gives 100 counter ticks.
void PWM_SetMotorA(uint16_t Compare)
{
    if(Compare > 100) Compare = 100;
    TIM_SetCompare3(TIM2, Compare);
}

// Motor direction is controlled by IN1/IN2, never by inverting duty.
void PWM_SetMotorB(uint16_t Compare)
{
    if(Compare > 100) Compare = 100;
    TIM_SetCompare1(TIM1, Compare);
}

// Left rear, 0..100 percent.
void PWM_SetMotorC(uint16_t Compare)
{
    if(Compare > 100) Compare = 100;
    TIM_SetCompare4(TIM2, Compare);
}

// Right rear, 0..100 percent.
void PWM_SetMotorD(uint16_t Compare)
{
    if(Compare > 100) Compare = 100;
    // 右后轮不需要反转（已经通过交换电机线解决）
    TIM_SetCompare4(TIM1, Compare);
}
