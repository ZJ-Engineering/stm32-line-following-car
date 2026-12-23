#include "stm32f10x.h"
#include "Delay.h"

static volatile uint32_t milliseconds;

void Delay_Init(void)
{
    RCC_ClocksTypeDef clocks;
    TIM_TimeBaseInitTypeDef timer;
    uint32_t timer_clock;

    SystemCoreClockUpdate();
    RCC_GetClocksFreq(&clocks);
    timer_clock = clocks.PCLK1_Frequency;
    if(clocks.PCLK1_Frequency != clocks.HCLK_Frequency)
        timer_clock *= 2;

    /* TIM4 supplies microsecond delays without reprogramming SysTick. */
    RCC_APB1PeriphClockCmd(RCC_APB1Periph_TIM4, ENABLE);
    TIM_TimeBaseStructInit(&timer);
    timer.TIM_Prescaler = (uint16_t)(timer_clock / 1000000UL - 1);
    timer.TIM_Period = 0xFFFF;
    TIM_TimeBaseInit(TIM4, &timer);
    TIM_Cmd(TIM4, ENABLE);

    milliseconds = 0;
    SysTick_Config(SystemCoreClock / 1000UL);
    /* SysTick_Config 默认将优先级设为最低(15)；显式提至 0（抢占0/子0），
     * 确保 1 ms 时钟和 Runtime_Tick 50 ms 故障关断优先于编码器与串口中断。 */
    NVIC_SetPriority(SysTick_IRQn, 0);
}

void Delay_Tick(void)
{
    milliseconds++;
}

uint32_t Delay_GetTick(void)
{
    return milliseconds;
}

void Delay_us(uint32_t us)
{
    while(us != 0)
    {
        uint16_t chunk = (uint16_t)(us > 60000UL ? 60000UL : us);
        uint16_t start = (uint16_t)TIM_GetCounter(TIM4);
        while((uint16_t)((uint16_t)TIM_GetCounter(TIM4) - start) < chunk) {}
        us -= chunk;
    }
}

void Delay_ms(uint32_t ms)
{
    uint32_t start = Delay_GetTick();
    while((uint32_t)(Delay_GetTick() - start) < ms) {}
}
