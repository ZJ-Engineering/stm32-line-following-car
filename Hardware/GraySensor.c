#include "stm32f10x.h"
#include <string.h>
#include "GraySensor.h"
#include "Delay.h"
#include "OLED.h"
#include "Key.h"
#include "Motor.h"

/* Board adapter. Reusable algorithms live in Modules/Line7 and Modules/Tracker. */
static Line7 gray_line;
static Tracker gray_tracker;

static uint8_t ReadRawSensor(uint8_t index)
{
    switch(index)
    {
        case 0: return GPIO_ReadInputDataBit(GRAY_SENSOR_1_PORT, GRAY_SENSOR_1_PIN);
        case 1: return GPIO_ReadInputDataBit(GRAY_SENSOR_2_PORT, GRAY_SENSOR_2_PIN);
        case 2: return GPIO_ReadInputDataBit(GRAY_SENSOR_3_PORT, GRAY_SENSOR_3_PIN);
        case 3: return GPIO_ReadInputDataBit(GRAY_SENSOR_4_PORT, GRAY_SENSOR_4_PIN);
        case 4: return GPIO_ReadInputDataBit(GRAY_SENSOR_5_PORT, GRAY_SENSOR_5_PIN);
        case 5: return GPIO_ReadInputDataBit(GRAY_SENSOR_6_PORT, GRAY_SENSOR_6_PIN);
        case 6: return GPIO_ReadInputDataBit(GRAY_SENSOR_7_PORT, GRAY_SENSOR_7_PIN);
        default: return (uint8_t)!GRAY_SENSOR_BLACK_LEVEL;
    }
}

void GraySensor_Init(void)
{
    GPIO_InitTypeDef gpio;
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA | RCC_APB2Periph_GPIOB |
                          RCC_APB2Periph_GPIOC | RCC_APB2Periph_AFIO, ENABLE);
    GPIO_PinRemapConfig(GPIO_Remap_SWJ_JTAGDisable, ENABLE);
    gpio.GPIO_Mode = GPIO_Mode_IPU;
    gpio.GPIO_Speed = GPIO_Speed_50MHz;
    gpio.GPIO_Pin = GRAY_SENSOR_1_PIN;
    GPIO_Init(GRAY_SENSOR_1_PORT, &gpio);
    gpio.GPIO_Pin = GRAY_SENSOR_2_PIN | GRAY_SENSOR_3_PIN | GRAY_SENSOR_4_PIN;
    GPIO_Init(GRAY_SENSOR_2_PORT, &gpio);
    gpio.GPIO_Pin = GRAY_SENSOR_5_PIN | GRAY_SENSOR_6_PIN;
    GPIO_Init(GRAY_SENSOR_5_PORT, &gpio);
    gpio.GPIO_Pin = GRAY_SENSOR_7_PIN;
    GPIO_Init(GRAY_SENSOR_7_PORT, &gpio);
    Line7_Init(&gray_line);
    Tracker_Init(&gray_tracker, Delay_GetTick());
    GraySensor_UpdateAll();
}

void GraySensor_UpdateAll(void)
{
    uint8_t i, j, bits = 0;
    for(i = 0; i < GRAY_SENSOR_COUNT; i++)
    {
        uint8_t sum = 0;
        for(j = 0; j < 3; j++)
        {
            sum += ReadRawSensor(i);
            Delay_us(10);
        }
        if((sum >= 2) == GRAY_SENSOR_BLACK_LEVEL) bits |= (uint8_t)(1U << i);
    }
    Line7_Push(&gray_line, bits);
}

void GraySensor_ResetTracking(void) { Tracker_Reset(&gray_tracker, Delay_GetTick()); }
PID_Controller GraySensor_GetPIDState(void) { return gray_tracker.tracking_pid; }
uint8_t GraySensor_SetPIDGains(float kp, float ki, float kd) { return Tracker_SetPIDGains(&gray_tracker, kp, ki, kd); }
void GraySensor_GetPIDGains(float *kp, float *ki, float *kd) { Tracker_GetPIDGains(&gray_tracker, kp, ki, kd); }
void GraySensor_ResetPIDDefaults(void) { Tracker_ResetPIDDefaults(&gray_tracker); }
uint8_t GraySensor_TrackingStopped(void) { return gray_tracker.stopped; }
TrackingStopReason GraySensor_GetStopReason(void) { return gray_tracker.stop_reason; }
void GraySensor_ResetStats(void) { memset(&gray_tracker.stats, 0, sizeof(gray_tracker.stats)); }
TrackingStats GraySensor_GetStats(void) { return gray_tracker.stats; }
uint8_t GraySensor_GetPattern(void) { return gray_line.pattern; }
int8_t GraySensor_CalculateError(void) { return Line7_Error(gray_line.pattern); }
uint8_t GraySensor_IsSharpTurn(void) { return Line7_Sharp(gray_line.pattern); }
uint8_t GraySensor_IsCrossRoad(void) { return Line7_Cross(gray_line.pattern); }
uint8_t GraySensor_IsLineLost(void) { return gray_line.pattern == 0; }
TrackingStatus GraySensor_GetTrackingStatus(void) { return Line7_Status(gray_line.pattern); }

uint8_t GraySensor_GetDigitalValue(uint8_t index)
{
    return index < GRAY_SENSOR_COUNT ? gray_line.sensors[index].digital_value : 0;
}

SensorStatus GraySensor_GetStatus(uint8_t index)
{
    return index < GRAY_SENSOR_COUNT ? gray_line.sensors[index].status : SENSOR_ON_WHITE;
}

TrackingDiagnostics GraySensor_GetDiagnostics(void)
{
    return Tracker_Diagnostics(&gray_tracker, &gray_line, Delay_GetTick());
}

void GraySensor_CalculateTrackingSpeeds(uint8_t base_speed, int8_t *left_speed, int8_t *right_speed)
{
    Tracker_Update(&gray_tracker, &gray_line, Delay_GetTick(), base_speed, left_speed, right_speed);
}

void GraySensor_DisplayValues(void)
{
    /* Stationary diagnostic only. Runtime monitoring lives in the main loop. */
    uint32_t last_sample = Delay_GetTick(), last_display = last_sample;
    Motor_BrakeAll();
    GraySensor_ResetTracking();
    OLED_Clear();
    OLED_ShowString(1, 1, "Sensor Monitor");
    OLED_ShowString(2, 1, "Black=1 White=0");
    OLED_ShowString(4, 1, "Any key: exit");
    while(1)
    {
        uint32_t now = Delay_GetTick();
        if(Key_GetEvent() != KEY_NONE) break;
        if((uint32_t)(now - last_sample) >= TRACK_CONTROL_PERIOD_MS)
        {
            last_sample = now;
            GraySensor_UpdateAll();
        }
        if((uint32_t)(now - last_display) >= 100)
        {
            uint8_t i;
            last_display = now;
            OLED_ShowString(3, 1, "S:");
            for(i = 0; i < GRAY_SENSOR_COUNT; i++)
                OLED_ShowNum(3, (uint8_t)(3 + i), GraySensor_GetDigitalValue(6 - i), 1);
            OLED_ShowSignedNum(3, 11, GraySensor_CalculateError(), 3);
        }
    }
}

void GraySensor_Calibrate(void)
{
    /* Digital comparator thresholds must be adjusted on the sensor board.
       The previous routine only displayed success messages without measuring. */
    GraySensor_DisplayValues();
}
