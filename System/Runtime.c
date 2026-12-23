#include "Runtime.h"

volatile RuntimeDiagnostics runtime_diagnostics;
static volatile uint8_t runtime_ready;

/* PA6/PA7 are the TB6612 STBY lines (PA6 only in single-TB6612 2-channel topology). */
void Runtime_DisableDrive(void)
{
#if defined(XC_TB6612_SINGLE_2CH) && XC_TB6612_SINGLE_2CH
    GPIO_ResetBits(GPIOA, GPIO_Pin_6);
    TIM_CtrlPWMOutputs(TIM1, DISABLE);
    TIM_CCxCmd(TIM1, TIM_Channel_1, TIM_CCx_Disable);
    TIM_CCxCmd(TIM2, TIM_Channel_3, TIM_CCx_Disable);
    TIM_Cmd(TIM1, DISABLE);
    TIM_Cmd(TIM2, DISABLE);
    TIM_SetCompare1(TIM1, 0);
    TIM_SetCompare3(TIM2, 0);
#else
    GPIO_ResetBits(GPIOA, GPIO_Pin_6 | GPIO_Pin_7);
    TIM_CtrlPWMOutputs(TIM1, DISABLE);
    TIM_CCxCmd(TIM1, TIM_Channel_1, TIM_CCx_Disable);
    TIM_CCxCmd(TIM1, TIM_Channel_4, TIM_CCx_Disable);
    TIM_CCxCmd(TIM2, TIM_Channel_3, TIM_CCx_Disable);
    TIM_CCxCmd(TIM2, TIM_Channel_4, TIM_CCx_Disable);
    TIM_Cmd(TIM1, DISABLE);
    TIM_Cmd(TIM2, DISABLE);
    TIM_SetCompare1(TIM1, 0);
    TIM_SetCompare4(TIM1, 0);
    TIM_SetCompare3(TIM2, 0);
    TIM_SetCompare4(TIM2, 0);
#endif
}

static RuntimeResetReason ReadResetReason(void)
{
    if(RCC_GetFlagStatus(RCC_FLAG_IWDGRST) != RESET) return RUNTIME_RESET_IWDG;
    if(RCC_GetFlagStatus(RCC_FLAG_WWDGRST) != RESET) return RUNTIME_RESET_WWDG;
    if(RCC_GetFlagStatus(RCC_FLAG_PORRST) != RESET) return RUNTIME_RESET_POWER;
    if(RCC_GetFlagStatus(RCC_FLAG_SFTRST) != RESET) return RUNTIME_RESET_SOFTWARE;
    if(RCC_GetFlagStatus(RCC_FLAG_LPWRRST) != RESET) return RUNTIME_RESET_LOW_POWER;
    if(RCC_GetFlagStatus(RCC_FLAG_PINRST) != RESET) return RUNTIME_RESET_PIN;
    return RUNTIME_RESET_UNKNOWN;
}

void Runtime_Init(uint32_t now)
{
    uint32_t guard;
    RuntimeResetReason reason = ReadResetReason();
    runtime_ready = 0;
    runtime_diagnostics.reset_reason = reason;
    runtime_diagnostics.fault =
        (reason == RUNTIME_RESET_IWDG || reason == RUNTIME_RESET_WWDG) ?
        RUNTIME_FAULT_WATCHDOG_RESET : RUNTIME_FAULT_NONE;
    runtime_diagnostics.last_completed_ms = now;
    runtime_diagnostics.maximum_interval_ms = 0;
    runtime_diagnostics.deadline_faults = 0;
    runtime_diagnostics.completed_cycles = 0;
    runtime_diagnostics.watchdog_feeds = 0;
    RCC_ClearFlag();
    if(runtime_diagnostics.fault != RUNTIME_FAULT_NONE) Runtime_DisableDrive();

    /*
     * RM0008: IWDG uses the independent LSI and cannot be stopped once enabled.
     * 32 * (312 + 1) / 40000 = 250.4 ms nominal, NOT a precise 250 ms timer.
     * With the STM32F103x8/xB datasheet 30..60 kHz LSI range: 167..334 ms.
     * Do not feed it in SysTick. A stuck foreground must eventually reset.
     */
    IWDG_Enable();
    IWDG_WriteAccessCmd(IWDG_WriteAccess_Enable);
    IWDG_SetPrescaler(IWDG_Prescaler_32);
    IWDG_SetReload(RUNTIME_WATCHDOG_RELOAD);
    /* Bounded even when the tick/oscillator is broken during initialization. */
    for(guard = 0; guard < 1000000UL; guard++)
        if(IWDG_GetFlagStatus(IWDG_FLAG_PVU) == RESET &&
           IWDG_GetFlagStatus(IWDG_FLAG_RVU) == RESET) break;
    if(guard == 1000000UL)
    {
        runtime_diagnostics.fault = RUNTIME_FAULT_WATCHDOG_INIT;
        Runtime_DisableDrive();
    }
    else IWDG_ReloadCounter(); /* Initial counter load; runtime feeds start below. */
    runtime_ready = 1;
}

void Runtime_Tick(uint32_t now)
{
    uint32_t interval;
    if(!runtime_ready) return;
    interval = (uint32_t)(now - runtime_diagnostics.last_completed_ms);
    if(interval > runtime_diagnostics.maximum_interval_ms)
        runtime_diagnostics.maximum_interval_ms = interval;
    if(interval > RUNTIME_CONTROL_DEADLINE_MS &&
       runtime_diagnostics.fault == RUNTIME_FAULT_NONE)
    {
        runtime_diagnostics.fault = RUNTIME_FAULT_DEADLINE;
        runtime_diagnostics.deadline_faults++;
        Runtime_DisableDrive();
    }
}

void Runtime_ControlComplete(uint32_t now)
{
    if(!runtime_ready) return;
    Runtime_Tick(now);
    /* A completed cycle with a latched fault is a verified stopped cycle. */
    if(runtime_diagnostics.fault != RUNTIME_FAULT_NONE) Runtime_DisableDrive();
    runtime_diagnostics.last_completed_ms = now;
    runtime_diagnostics.completed_cycles++;
    if(runtime_diagnostics.fault != RUNTIME_FAULT_WATCHDOG_INIT)
    {
        IWDG_ReloadCounter();
        runtime_diagnostics.watchdog_feeds++;
    }
}

RuntimeFault Runtime_GetFault(void)
{
    return runtime_diagnostics.fault;
}

RuntimeResetReason Runtime_GetResetReason(void)
{
    return runtime_diagnostics.reset_reason;
}

const char *Runtime_ResetText(void)
{
    switch(runtime_diagnostics.reset_reason)
    {
        case RUNTIME_RESET_POWER: return "RESET: POWER";
        case RUNTIME_RESET_PIN: return "RESET: PIN";
        case RUNTIME_RESET_SOFTWARE: return "RESET: SOFTWARE";
        case RUNTIME_RESET_IWDG: return "RESET: WATCHDOG";
        case RUNTIME_RESET_WWDG: return "RESET: WWDG";
        case RUNTIME_RESET_LOW_POWER: return "RESET: LOW POWER";
        default: return "RESET: UNKNOWN";
    }
}

uint8_t Runtime_AcknowledgeFault(uint32_t now)
{
    uint32_t interrupt_mask;
    if(runtime_diagnostics.fault == RUNTIME_FAULT_WATCHDOG_INIT) return 0;
    interrupt_mask = __get_PRIMASK();
    __disable_irq();
    /* Clear all duties before re-enabling channels or driver standby. */
    Runtime_DisableDrive();
    TIM_GenerateEvent(TIM1, TIM_EventSource_Update);
    TIM_GenerateEvent(TIM2, TIM_EventSource_Update);
    TIM_SetCounter(TIM1, 0);
    TIM_SetCounter(TIM2, 0);
    TIM_CCxCmd(TIM1, TIM_Channel_1, TIM_CCx_Enable);
#if !(defined(XC_TB6612_SINGLE_2CH) && XC_TB6612_SINGLE_2CH)
    TIM_CCxCmd(TIM1, TIM_Channel_4, TIM_CCx_Enable);
#endif
    TIM_CCxCmd(TIM2, TIM_Channel_3, TIM_CCx_Enable);
#if !(defined(XC_TB6612_SINGLE_2CH) && XC_TB6612_SINGLE_2CH)
    TIM_CCxCmd(TIM2, TIM_Channel_4, TIM_CCx_Enable);
#endif
    TIM_Cmd(TIM1, ENABLE);
    TIM_Cmd(TIM2, ENABLE);
    TIM_CtrlPWMOutputs(TIM1, ENABLE);
    runtime_diagnostics.last_completed_ms = now;
    runtime_diagnostics.fault = RUNTIME_FAULT_NONE;
#if defined(XC_TB6612_SINGLE_2CH) && XC_TB6612_SINGLE_2CH
    GPIO_SetBits(GPIOA, GPIO_Pin_6);
#else
    GPIO_SetBits(GPIOA, GPIO_Pin_6 | GPIO_Pin_7);
#endif
    __set_PRIMASK(interrupt_mask);
    return 1;
}
