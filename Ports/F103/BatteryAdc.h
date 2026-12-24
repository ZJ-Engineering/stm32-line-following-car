#ifndef XC_BATTERY_ADC_H
#define XC_BATTERY_ADC_H
#include <stdint.h>
#include "TrackConfig.h"
#include "BoardPins.h"

/* ============================================================================
 * 电池电压监测模块（BatteryAdc，独立编译开关 XC_ENABLE_BATTERY_ADC）
 * ----------------------------------------------------------------------------
 * 1. 默认关闭（XC_ENABLE_BATTERY_ADC = 0）：
 *    不占用任何 GPIO/ADC 资源，BatteryAdc_GetMillivolts() 恒返回 0（表示未安装/不可得），
 *    不影响基础硬件编译与运行。
 *
 * 2. 面向 2S 7.4 V 成品保护型锂电池组（满充 8.4 V）的分压设计：
 *    - 推荐外接分压电阻：R_top = 20 kOhm (1%)，R_bot = 10 kOhm (1%)
 *    - 分压系数：(R_top + R_bot) / R_bot = 3.000
 *    - 8.4 V 满电 -> ADC 节点 2.80 V（< 3.3 V 留 15% 余量；3.3 V 满量程对应 9.90 V）
 *    - 静态漏电流：8.4 V / 30 kOhm = 0.28 mA；戴维南等效源阻：6.67 kOhm（< 10 kOhm）
 *    - 建议在 ADC 引脚对 GND 并联 0.1 uF (104) 陶瓷滤波电容，并在 STM32F103 采用
 *      239.5 周期长采样时间；严禁将电池正极直接接入 STM32 任何引脚！
 *
 * 3. 标定与欠压阈值红线：
 *    - 不同核心板 3.3 V LDO 实际输出（常见 3.25~3.35 V）与电阻容差会带来误差，
 *      必须用数字万用表实测电池电压后，调整 BATTERY_ADC_VREF_MV 或 CAL_NUM/CAL_DEN 标定。
 *    - BATTERY_ADC_UNDERVOLT_MV 默认为 0（禁用软件欠压判定）：
 *      严禁凭空假定电池安全欠压阈值！请按所购成品电池及保护板规格书自行配置。
 * ============================================================================ */

#ifndef BATTERY_ADC_VREF_MV
#define BATTERY_ADC_VREF_MV      3300UL  /* 实测 STM32 VDDA/3.3V 电压（mV），需万用表核对 */
#endif

#ifndef BATTERY_ADC_RTOP_OHM
#define BATTERY_ADC_RTOP_OHM     20000UL /* 上拉分压电阻（接 VBAT+ -> ADC 脚），单位 Ohm */
#endif

#ifndef BATTERY_ADC_RBOT_OHM
#define BATTERY_ADC_RBOT_OHM     10000UL /* 下拉分压电阻（接 ADC 脚 -> GND），单位 Ohm */
#endif

#ifndef BATTERY_ADC_CAL_NUM
#define BATTERY_ADC_CAL_NUM      1000UL  /* 万用表标定比例分子 */
#endif

#ifndef BATTERY_ADC_CAL_DEN
#define BATTERY_ADC_CAL_DEN      1000UL  /* 万用表标定比例分母（必须非零） */
#endif

#ifndef BATTERY_ADC_FILTER_SHIFT
#define BATTERY_ADC_FILTER_SHIFT 3U      /* 一阶平滑滤波移位系数（3 -> 1/8 权重） */
#endif

#ifndef BATTERY_ADC_UNDERVOLT_MV
#define BATTERY_ADC_UNDERVOLT_MV 0U      /* 默认 0=关闭软件欠压告警；禁止凭空假定阈值 */
#endif

#if BATTERY_ADC_RBOT_OHM == 0 || BATTERY_ADC_CAL_DEN == 0
#error BATTERY_ADC_RBOT_OHM and BATTERY_ADC_CAL_DEN must be nonzero
#endif

typedef struct {
    uint8_t  initialized;
    uint32_t acc_scaled;
    uint16_t filtered_mv;
} BatteryAdcFilter;

/* 纯整数换算与滤波工具（无硬件依赖，可直接主机单元测试） */
uint16_t BatteryAdc_RawToMillivolts(uint16_t adc_raw_12bit);
void     BatteryAdcFilter_Init(BatteryAdcFilter *f);
uint16_t BatteryAdcFilter_Push(BatteryAdcFilter *f, uint16_t sample_mv);
uint8_t  BatteryAdc_IsUndervoltage(uint16_t vbat_mv);

/* STM32F103 板级 ADC1 接口（XC_ENABLE_BATTERY_ADC=0 时为空实现并返回 0 mV） */
void     BatteryAdc_Init(void);
void     BatteryAdc_Update(uint32_t now_ms);
uint16_t BatteryAdc_GetMillivolts(void);

#endif
