#include "BatteryAdc.h"

uint16_t BatteryAdc_RawToMillivolts(uint16_t adc_raw_12bit)
{
    uint64_t num;
    uint64_t den;
    uint64_t mv;
    if(adc_raw_12bit > 4095U) adc_raw_12bit = 4095U;
    /* vbat_mv = (raw / 4095) * VREF_MV * ((Rtop + Rbot) / Rbot) * (cal_num / cal_den) */
    num = (uint64_t)adc_raw_12bit * (uint64_t)BATTERY_ADC_VREF_MV *
          (uint64_t)(BATTERY_ADC_RTOP_OHM + BATTERY_ADC_RBOT_OHM) *
          (uint64_t)BATTERY_ADC_CAL_NUM;
    den = 4095ULL * (uint64_t)BATTERY_ADC_RBOT_OHM * (uint64_t)BATTERY_ADC_CAL_DEN;
    if(den == 0ULL) return 0U;
    mv = (num + (den / 2ULL)) / den;
    if(mv > 65535ULL) mv = 65535ULL;
    return (uint16_t)mv;
}

void BatteryAdcFilter_Init(BatteryAdcFilter *f)
{
    if(!f) return;
    f->initialized = 0U;
    f->acc_scaled = 0UL;
    f->filtered_mv = 0U;
}

uint16_t BatteryAdcFilter_Push(BatteryAdcFilter *f, uint16_t sample_mv)
{
    uint32_t target;
    if(!f) return sample_mv;
    target = (uint32_t)sample_mv << BATTERY_ADC_FILTER_SHIFT;
    if(!f->initialized)
    {
        f->acc_scaled = target;
        f->filtered_mv = sample_mv;
        f->initialized = 1U;
        return f->filtered_mv;
    }
    if(target >= f->acc_scaled)
        f->acc_scaled += (target - f->acc_scaled) >> BATTERY_ADC_FILTER_SHIFT;
    else
        f->acc_scaled -= (f->acc_scaled - target) >> BATTERY_ADC_FILTER_SHIFT;
    f->filtered_mv = (uint16_t)((f->acc_scaled + (1UL << (BATTERY_ADC_FILTER_SHIFT - 1U))) >>
                                BATTERY_ADC_FILTER_SHIFT);
    return f->filtered_mv;
}

uint8_t BatteryAdc_IsUndervoltage(uint16_t vbat_mv)
{
#if BATTERY_ADC_UNDERVOLT_MV > 0
    return (uint8_t)(vbat_mv > 0U && vbat_mv < (uint16_t)BATTERY_ADC_UNDERVOLT_MV);
#else
    (void)vbat_mv;
    return 0U;
#endif
}

#if XC_ENABLE_BATTERY_ADC && !defined(TEST_STM32F10X_H)
#include "stm32f10x.h"

static BatteryAdcFilter bat_filter;
static uint32_t bat_last_sample_ms;
static uint8_t  bat_ready;

#if BATTERY_ADC_PIN_SEL == 8
#define BAT_GPIO_RCC   RCC_APB2Periph_GPIOB
#define BAT_GPIO_PORT  GPIOB
#define BAT_GPIO_PIN   GPIO_Pin_0
#define BAT_ADC_CH     ADC_Channel_8
#elif BATTERY_ADC_PIN_SEL == 0
#define BAT_GPIO_RCC   RCC_APB2Periph_GPIOA
#define BAT_GPIO_PORT  GPIOA
#define BAT_GPIO_PIN   GPIO_Pin_0
#define BAT_ADC_CH     ADC_Channel_0
#elif BATTERY_ADC_PIN_SEL == 1
#define BAT_GPIO_RCC   RCC_APB2Periph_GPIOA
#define BAT_GPIO_PORT  GPIOA
#define BAT_GPIO_PIN   GPIO_Pin_1
#define BAT_ADC_CH     ADC_Channel_1
#else
#define BAT_GPIO_RCC   RCC_APB2Periph_GPIOB
#define BAT_GPIO_PORT  GPIOB
#define BAT_GPIO_PIN   GPIO_Pin_1
#define BAT_ADC_CH     ADC_Channel_9
#endif

static uint16_t BatteryAdc_ReadRawOnce(void)
{
    uint32_t guard = 50000UL;
    ADC_RegularChannelConfig(ADC1, BAT_ADC_CH, 1, ADC_SampleTime_239Cycles5);
    ADC_SoftwareStartConvCmd(ADC1, ENABLE);
    while(ADC_GetFlagStatus(ADC1, ADC_FLAG_EOC) == RESET)
    {
        if(!guard--) return 0U;
    }
    return ADC_GetConversionValue(ADC1);
}

void BatteryAdc_Init(void)
{
    GPIO_InitTypeDef gpio;
    ADC_InitTypeDef adc;
    uint32_t guard;

    BatteryAdcFilter_Init(&bat_filter);
    bat_last_sample_ms = 0UL;
    bat_ready = 0U;

    RCC_APB2PeriphClockCmd(BAT_GPIO_RCC | RCC_APB2Periph_ADC1, ENABLE);
    RCC_ADCCLKConfig(RCC_PCLK2_Div6); /* 72 MHz / 6 = 12 MHz (<= 14 MHz datasheet limit) */

    gpio.GPIO_Pin = BAT_GPIO_PIN;
    gpio.GPIO_Mode = GPIO_Mode_AIN;
    gpio.GPIO_Speed = GPIO_Speed_2MHz;
    GPIO_Init(BAT_GPIO_PORT, &gpio);

    ADC_DeInit(ADC1);
    ADC_StructInit(&adc);
    adc.ADC_Mode = ADC_Mode_Independent;
    adc.ADC_ScanConvMode = DISABLE;
    adc.ADC_ContinuousConvMode = DISABLE;
    adc.ADC_ExternalTrigConv = ADC_ExternalTrigConv_None;
    adc.ADC_DataAlign = ADC_DataAlign_Right;
    adc.ADC_NbrOfChannel = 1;
    ADC_Init(ADC1, &adc);
    ADC_Cmd(ADC1, ENABLE);

    ADC_ResetCalibration(ADC1);
    guard = 50000UL;
    while(ADC_GetResetCalibrationStatus(ADC1) != RESET && guard--) {}
    ADC_StartCalibration(ADC1);
    guard = 50000UL;
    while(ADC_GetCalibrationStatus(ADC1) != RESET && guard--) {}

    bat_ready = 1U;
    (void)BatteryAdcFilter_Push(&bat_filter, BatteryAdc_RawToMillivolts(BatteryAdc_ReadRawOnce()));
}

void BatteryAdc_Update(uint32_t now_ms)
{
    uint16_t raw;
    if(!bat_ready) return;
    if((uint32_t)(now_ms - bat_last_sample_ms) < 100UL) return;
    bat_last_sample_ms = now_ms;
    raw = BatteryAdc_ReadRawOnce();
    (void)BatteryAdcFilter_Push(&bat_filter, BatteryAdc_RawToMillivolts(raw));
}

uint16_t BatteryAdc_GetMillivolts(void)
{
    return bat_ready ? bat_filter.filtered_mv : 0U;
}

#else

void BatteryAdc_Init(void) {}
void BatteryAdc_Update(uint32_t now_ms) { (void)now_ms; }
uint16_t BatteryAdc_GetMillivolts(void) { return 0U; }

#endif
