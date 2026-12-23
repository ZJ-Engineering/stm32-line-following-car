#include "stm32f10x.h"
#include <stdio.h>
#include <string.h>
#include "Delay.h"
#include "OLED.h"
#include "motor.h"
#include "key.h"
#include "GraySensor.h"
#include "Runtime.h"
#include "Trace.h"


#define DISPLAY_PERIOD_MS 100UL

static MotorMode current_mode = MODE_LEFT_RIGHT;
static uint8_t track_enabled, sensor_monitor, manual_speed;
static uint8_t track_base_speed = TRACK_DEFAULT_SPEED;
static int8_t left_speed, right_speed;
static uint8_t stop_notice;
static uint32_t app_last_control, app_last_display;
static char display_target[4][17], display_shown[4][17];

static void StopCar(void)
{

    Motor_BrakeAll();
    track_enabled = manual_speed = 0;
    left_speed = right_speed = 0;
    Trace_Record(Delay_GetTick(), 0, 0);
    Trace_Freeze();
    /* A stopped/manual car must not retain integral or derivative history. */
    GraySensor_ResetTracking();
}

static uint8_t AdjustSpeed(uint8_t speed, int16_t change, uint8_t minimum)
{
    int16_t result = (int16_t)speed + change;
    if(result > 100) result = 100;
    if(result < minimum) result = minimum;
    return (uint8_t)result;
}

static void ApplyManualSpeed(void)
{
    switch(current_mode)
    {
        case MODE_ALL_SYNC: Motor_SetAllSpeed((int8_t)manual_speed); break;
        case MODE_LEFT_RIGHT: Motor_SetLeftRight((int8_t)manual_speed, (int8_t)manual_speed); break;
        case MODE_FRONT_BACK: Motor_SetFrontBack((int8_t)manual_speed, (int8_t)manual_speed); break;
        case MODE_DIAGONAL: Motor_SetDiagonal((int8_t)manual_speed, (int8_t)manual_speed); break;
    }
    left_speed = right_speed = (int8_t)manual_speed;
}

static void HandleKey(KeyEvent event)
{
    /* Runtime faults stay latched until an explicit K2 long press in L/R mode. */
    if(Runtime_GetFault() != RUNTIME_FAULT_NONE &&
       (event == KEY_UP_SHORT || event == KEY_DOWN_SHORT)) return;
    switch(event)
    {
        case KEY_BOTH_SHORT:
            StopCar();
            stop_notice = 3;
            break;
        case KEY_UP_LONG:
            StopCar();
            sensor_monitor = stop_notice = 0;
            current_mode = (MotorMode)((current_mode + 1) % 4);
            Motor_SetMode(current_mode);
            GraySensor_ResetTracking();
            break;
        case KEY_DOWN_LONG:
            if(current_mode == MODE_LEFT_RIGHT)
            {
                if(track_enabled) StopCar();
                else
                {
                    StopCar();
                    GraySensor_ResetTracking();
                    GraySensor_ResetStats();
                    if(!Runtime_AcknowledgeFault(Delay_GetTick())) break;
                    Trace_Reset();
                    track_enabled = 1;
                }
                sensor_monitor = stop_notice = 0;
            }
            else
            {
                StopCar();
                sensor_monitor = !sensor_monitor;
                stop_notice = 0;
            }
            break;
        case KEY_UP_SHORT:
        case KEY_DOWN_SHORT:
            if(sensor_monitor) break;
            stop_notice = 0;
            if(track_enabled)
                track_base_speed = AdjustSpeed(track_base_speed, event == KEY_UP_SHORT ? 5 : -5, 30);
            else
            {
                /* Decreasing at zero must never wrap around to full throttle. */
                manual_speed = AdjustSpeed(manual_speed, event == KEY_UP_SHORT ? 10 : -10, 0);
                ApplyManualSpeed();
            }
            break;
        default: break;
    }
}

static const char *TrackingText(TrackingStatus status)
{
    switch(status)
    {
        case TRACKING_STRAIGHT: return "STRAIGHT";
        case TRACKING_LEFT_SLIGHT: return "LEFT SMALL";
        case TRACKING_RIGHT_SLIGHT: return "RIGHT SMALL";
        case TRACKING_LEFT_TURN: return "LEFT TURN";
        case TRACKING_RIGHT_TURN: return "RIGHT TURN";
        case TRACKING_LEFT_SHARP: return "LEFT SHARP";
        case TRACKING_RIGHT_SHARP: return "RIGHT SHARP";
        case TRACKING_LEFT_90: return "LEFT 90";
        case TRACKING_RIGHT_90: return "RIGHT 90";
        case TRACKING_CROSS_ROAD: return "CROSS";
        case TRACKING_ALL_WHITE: return "LINE LOST";
        case TRACKING_ALL_BLACK: return "STOP LINE";
        case TRACKING_AMBIGUOUS: return "LINE UNCERTAIN";
        default: return "UNKNOWN";
    }
}

static void SetLine(uint8_t row, const char *text)
{
    uint8_t i;
    for(i = 0; i < 16 && text[i]; i++) display_target[row][i] = text[i];
    while(i < 16) display_target[row][i++] = ' ';
    display_target[row][16] = '\0';
}

static void BuildDisplay(void)
{
    static const char * const modes[] = {"AllSync", "L/R", "F/B", "Diag"};
    char text[32];
    uint8_t i;
    snprintf(text, sizeof(text), "%s %s", modes[current_mode],
             sensor_monitor ? "SENSORS" : (track_enabled ? "TRACK" : "MANUAL"));
    SetLine(0, text);
    snprintf(text, sizeof(text), "V%3u L%3d R%3d",
             (unsigned int)(track_enabled ? track_base_speed : manual_speed),
             (int)left_speed, (int)right_speed);
    SetLine(1, text);
    if(Runtime_GetFault() != RUNTIME_FAULT_NONE)
        SetLine(2, Runtime_GetFault() == RUNTIME_FAULT_WATCHDOG_RESET ?
                Runtime_ResetText() : "FAULT: HOLD K2");
    else if(stop_notice == 5) SetLine(2, Runtime_ResetText());
    else if(stop_notice == 6) SetLine(2, "TIMING: STOPPED");
    else if(stop_notice == 7) SetLine(2, "UNCERTAIN: STOP");
    else if(stop_notice == 8) SetLine(2, "START: NO LINE");
    else if(stop_notice == 1) SetLine(2, "LOST: STOPPED");
    else if(stop_notice == 2) SetLine(2, "STOP LINE: HOLD");
    else if(stop_notice == 3) SetLine(2, "KEY STOP");
    else if(stop_notice == 4) SetLine(2, "WIDE: STOPPED");
    else if(track_enabled)
    {
        TrackingDiagnostics diagnostics = GraySensor_GetDiagnostics();
        if(diagnostics.phase == TRACK_PHASE_WAIT_LINE) SetLine(2, "START: FIND LINE");
        else if(diagnostics.phase == TRACK_PHASE_REACQUIRE) SetLine(2, "LINE: CONFIRM");
        else if(diagnostics.phase == TRACK_PHASE_RECOVER) SetLine(2, "LINE: RECOVER");
        else SetLine(2, TrackingText(GraySensor_GetTrackingStatus()));
    }
    else if(sensor_monitor) SetLine(2, TrackingText(GraySensor_GetTrackingStatus()));
    else SetLine(2, current_mode == MODE_LEFT_RIGHT ? "Hold K2: Track" : "Hold K2: Sensor");
    memcpy(text, "S:0000000 E:+000", 17);
    for(i = 0; i < GRAY_SENSOR_COUNT; i++)
        text[2 + i] = (char)('0' + GraySensor_GetDigitalValue(6 - i));
    snprintf(text + 12, sizeof(text) - 12, "%+04d", (int)GraySensor_CalculateError());
    SetLine(3, text);
}

static void FlushDisplayCharacter(void)
{
    uint8_t row, column;
    /* At most one glyph per pass, so a whole OLED refresh cannot block control. */
    for(row = 0; row < 4; row++)
        for(column = 0; column < 16; column++)
            if(display_shown[row][column] != display_target[row][column])
            {
                OLED_ShowChar((uint8_t)(row + 1), (uint8_t)(column + 1), display_target[row][column]);
                display_shown[row][column] = display_target[row][column];
                return;
            }
}

/* This is the actual foreground control scheduler, also exercised by host tests. */
static void App_ControlStep(uint32_t now)
{
    Runtime_Tick(now);
    if(Runtime_GetFault() != RUNTIME_FAULT_NONE)
    {
        if(track_enabled || manual_speed) StopCar();
        stop_notice = Runtime_GetFault() == RUNTIME_FAULT_WATCHDOG_RESET ? 5 : 6;
    }
    if((uint32_t)(now - app_last_control) < TRACK_CONTROL_PERIOD_MS) return;
    /* Sample once using real elapsed time. Never burst stale catch-up frames. */
    app_last_control = now;
    GraySensor_UpdateAll();
    if(track_enabled)
    {
        GraySensor_CalculateTrackingSpeeds(track_base_speed, &left_speed, &right_speed);
        Motor_SetLeftRight(left_speed, right_speed);
        Trace_Record(Delay_GetTick(), left_speed, right_speed);
        if(GraySensor_TrackingStopped())
        {
            TrackingStopReason reason = GraySensor_GetStopReason();
            stop_notice = reason == TRACK_STOP_LOST ? 1 :
                          (reason == TRACK_STOP_WIDE_TIMEOUT ? 4 :
                          (reason == TRACK_STOP_UNCERTAIN ? 7 :
                          (reason == TRACK_STOP_START_TIMEOUT ? 8 : 2)));
            StopCar();
        }
    }
    /* Includes time spent sensing and writing motor outputs, not just entry time. */
    Runtime_ControlComplete(Delay_GetTick());
    if(Runtime_GetFault() != RUNTIME_FAULT_NONE)
    {
        StopCar();
        stop_notice = Runtime_GetFault() == RUNTIME_FAULT_WATCHDOG_RESET ? 5 : 6;
    }
}

int main(void)
{
    /* 全局中断优先级分组只在板级入口统一配置一次，各外设驱动只配置自身通道优先级 */
    NVIC_PriorityGroupConfig(NVIC_PriorityGroup_2);
    Delay_Init();
    Motor_Init();
    Key_Init();
    GraySensor_Init();
    OLED_Init();
    Motor_SetMode(current_mode);
    memset(display_shown, ' ', sizeof(display_shown));
    app_last_control = app_last_display = Delay_GetTick();
    Runtime_Init(app_last_control);
    stop_notice = 5;
    BuildDisplay();

    while(1)
    {
        uint32_t now = Delay_GetTick();
        Runtime_Tick(now);
        if(Runtime_GetFault() != RUNTIME_FAULT_NONE &&
           (track_enabled || manual_speed)) StopCar();
        HandleKey(Key_GetEvent());
        now = Delay_GetTick();
        App_ControlStep(now);
        if((uint32_t)(now - app_last_display) >= DISPLAY_PERIOD_MS)
        {
            app_last_display = now;
            BuildDisplay();
        }
        FlushDisplayCharacter();
    }
}
