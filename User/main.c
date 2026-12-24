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
#include "BenchDiag.h"
#include "CmdTune.h"
#include "BatteryAdc.h"
#if XC_ENABLE_SERIAL_CONSOLE
#include "SerialIO.h"
#endif

#define DISPLAY_PERIOD_MS       100UL
#define SERIAL_TX_STALL_MS      200UL
#define SERIAL_TX_BURST_BYTES   32U
#define SERIAL_RX_BURST_BYTES   32U

typedef enum {
    TRACE_EXP_IDLE = 0,
    TRACE_EXP_HEADER,
    TRACE_EXP_ROWS
} TraceExportState;

static MotorMode current_mode = MODE_LEFT_RIGHT;
static uint8_t track_enabled, sensor_monitor, manual_speed;
static uint8_t track_base_speed = TRACK_DEFAULT_SPEED;
static int8_t left_speed, right_speed;
static uint8_t stop_notice;
static uint32_t app_last_control, app_last_display;
static char display_target[4][17], display_shown[4][17];

static BenchDiag bench_diag;
static CmdTune cmd_tune;
static float tune_kp = TRACK_PID_KP;
static float tune_ki = TRACK_PID_KI;
static float tune_kd = TRACK_PID_KD;
static float tune_spd = (float)TRACK_DEFAULT_SPEED;
static uint8_t debug_modules_ready;

static const TuneParam app_tune_table[] = {
    { "KP",  &tune_kp,  0.0f,  5.0f },
    { "KI",  &tune_ki,  0.0f,  5.0f },
    { "KD",  &tune_kd,  0.0f,  0.5f },
    { "SPD", &tune_spd, 30.0f, (float)TRACK_MAX_ALLOWED_SPEED }
};

#if XC_ENABLE_SERIAL_CONSOLE
static TraceExportState trace_export_state = TRACE_EXP_IDLE;
static uint16_t trace_export_idx;
static char serial_tx_buf[256];
static uint16_t serial_tx_len, serial_tx_pos;
static uint32_t serial_tx_last_ok_ms;
static uint8_t serial_tx_active;
static uint32_t serial_tx_abort_count;
#endif

static void App_SyncTuneFromRuntime(void)
{
    GraySensor_GetPIDGains(&tune_kp, &tune_ki, &tune_kd);
    tune_spd = (float)track_base_speed;
}

static void App_CancelSerialExport(void)
{
#if XC_ENABLE_SERIAL_CONSOLE
    trace_export_state = TRACE_EXP_IDLE;
    trace_export_idx = 0U;
#endif
}

#if XC_ENABLE_SERIAL_CONSOLE
static void App_QueueSerialText(const char *text, uint32_t now)
{
    uint16_t n = 0U;
    uint16_t avail;
    if(!text || trace_export_state != TRACE_EXP_IDLE) return;
    if(serial_tx_active && serial_tx_pos > 0U)
    {
        uint16_t rem = (serial_tx_len > serial_tx_pos) ? (uint16_t)(serial_tx_len - serial_tx_pos) : 0U;
        if(rem > 0U) memmove(serial_tx_buf, serial_tx_buf + serial_tx_pos, rem);
        serial_tx_len = rem;
        serial_tx_pos = 0U;
    }
    else if(!serial_tx_active)
    {
        serial_tx_len = 0U;
        serial_tx_pos = 0U;
    }
    avail = (uint16_t)(sizeof(serial_tx_buf) - 1U - serial_tx_len);
    while(text[n] && n < avail)
    {
        serial_tx_buf[serial_tx_len + n] = text[n];
        n++;
    }
    serial_tx_len = (uint16_t)(serial_tx_len + n);
    serial_tx_buf[serial_tx_len] = '\0';
    serial_tx_last_ok_ms = now;
    serial_tx_active = (serial_tx_len > 0U) ? 1U : 0U;
}
#endif

static void App_ApplyBenchOutputs(const int8_t out[4])
{
    uint8_t active = (uint8_t)(out[0] != 0 || out[1] != 0 || out[2] != 0 || out[3] != 0);
    if(!active || Runtime_GetFault() != RUNTIME_FAULT_NONE)
    {
        Motor_BrakeAll();
        Motor_DisableStandby();
        left_speed = right_speed = 0;
        return;
    }
    Motor_EnableStandby();
    Motor_SetSpeed(MOTOR_A, out[0]);
    Motor_SetSpeed(MOTOR_B, out[1]);
    Motor_SetSpeed(MOTOR_C, out[2]);
    Motor_SetSpeed(MOTOR_D, out[3]);
    left_speed = (out[0] != 0) ? out[0] : out[2];
    right_speed = (out[1] != 0) ? out[1] : out[3];
}

static void StopCar(void)
{
    Motor_BrakeAll();
    Motor_DisableStandby();
    BenchDiag_Exit(&bench_diag);
    track_enabled = manual_speed = 0;
    left_speed = right_speed = 0;
    Trace_RecordEx(Delay_GetTick(), 0U, 0, 0, 0U, 0, 0, 0, 0UL, BatteryAdc_GetMillivolts());
    Trace_Freeze();
    /* A stopped/manual car must not retain integral or derivative history. */
    GraySensor_ResetTracking();
    if(debug_modules_ready) CmdTune_SetLocked(&cmd_tune, 0U);
}

static uint8_t AdjustSpeed(uint8_t speed, int16_t change, uint8_t minimum)
{
    int16_t result = (int16_t)speed + change;
    if(result > TRACK_MAX_ALLOWED_SPEED) result = TRACK_MAX_ALLOWED_SPEED;
    if(result < minimum) result = minimum;
    return (uint8_t)result;
}

static void ApplyManualSpeed(void)
{
    if(manual_speed == 0U || Runtime_GetFault() != RUNTIME_FAULT_NONE)
    {
        manual_speed = 0U;
        Motor_BrakeAll();
        Motor_DisableStandby();
        left_speed = right_speed = 0;
        return;
    }
    Motor_EnableStandby();
    switch(current_mode)
    {
        case MODE_ALL_SYNC: Motor_SetAllSpeed((int8_t)manual_speed); break;
        case MODE_LEFT_RIGHT: Motor_SetLeftRight((int8_t)manual_speed, (int8_t)manual_speed); break;
        case MODE_FRONT_BACK: Motor_SetFrontBack((int8_t)manual_speed, (int8_t)manual_speed); break;
        case MODE_DIAGONAL: Motor_SetDiagonal((int8_t)manual_speed, (int8_t)manual_speed); break;
    }
    left_speed = right_speed = (int8_t)manual_speed;
}

static void App_InitDebugModules(uint32_t now)
{
    BenchDiag_Init(&bench_diag, XC_BENCH_TEST_DUTY, XC_BENCH_PULSE_MS);
    BenchDiag_SetCommTimeout(&bench_diag, XC_BENCH_COMM_TIMEOUT_MS);
    CmdTune_Init(&cmd_tune, app_tune_table, (uint8_t)(sizeof(app_tune_table) / sizeof(app_tune_table[0])));
    CmdTune_SetLocked(&cmd_tune, 0U);
    App_SyncTuneFromRuntime();
    BatteryAdc_Init();
#if XC_ENABLE_SERIAL_CONSOLE
    trace_export_state = TRACE_EXP_IDLE;
    trace_export_idx = 0U;
    serial_tx_len = serial_tx_pos = 0U;
    serial_tx_active = 0U;
    serial_tx_last_ok_ms = now;
    serial_tx_abort_count = 0UL;
    SerialIO_Init();
#else
    (void)now;
#endif
    debug_modules_ready = 1U;
}

#if XC_ENABLE_SERIAL_CONSOLE
static char App_Upper(char c)
{
    return (c >= 'a' && c <= 'z') ? (char)(c - ('a' - 'A')) : c;
}

static uint8_t App_StrEqNoCase(const char *a, const char *b)
{
    uint8_t i = 0U;
    if(!a || !b) return 0U;
    while(a[i] && b[i])
    {
        if(App_Upper(a[i]) != App_Upper(b[i])) return 0U;
        i++;
    }
    return (uint8_t)(a[i] == '\0' && b[i] == '\0');
}

static void App_HandleBenchCommand(const char *arg, uint32_t now)
{
    uint8_t mask = 0U;
    int8_t dir = 0;
    uint8_t duty = 0U;
    const char *p = arg;

    if(!arg || arg[0] == '\0')
    {
        App_QueueSerialText("ERR BENCH ARG\r\n", now);
        return;
    }
    if(App_StrEqNoCase(arg, "ON"))
    {
        if(track_enabled || manual_speed > 0U)
        {
            App_QueueSerialText("ERR RUNNING\r\n", now);
            return;
        }
        if(Runtime_GetFault() != RUNTIME_FAULT_NONE)
        {
            App_QueueSerialText("ERR FAULT\r\n", now);
            return;
        }
        App_CancelSerialExport();
        StopCar();
        sensor_monitor = 0U;
        stop_notice = 0U;
        BenchDiag_Enter(&bench_diag, now);
        App_QueueSerialText("OK BENCH ON\r\n", now);
        return;
    }
    if(App_StrEqNoCase(arg, "OFF"))
    {
        StopCar();
        App_QueueSerialText("OK BENCH OFF\r\n", now);
        return;
    }
    if(App_StrEqNoCase(arg, "STOP"))
    {
        if(bench_diag.step == BENCH_OFF)
        {
            App_QueueSerialText("ERR BENCH OFF\r\n", now);
            return;
        }
        BenchDiag_StopMotors(&bench_diag);
        Motor_BrakeAll();
        Motor_DisableStandby();
        left_speed = right_speed = 0;
        App_QueueSerialText("OK BENCH STOP\r\n", now);
        return;
    }
    if(App_StrEqNoCase(arg, "PING"))
    {
        if(bench_diag.step == BENCH_OFF)
        {
            App_QueueSerialText("ERR BENCH OFF\r\n", now);
            return;
        }
        BenchDiag_Heartbeat(&bench_diag, now);
        App_QueueSerialText("OK BENCH PING\r\n", now);
        return;
    }

    if(bench_diag.step == BENCH_OFF)
    {
        App_QueueSerialText("ERR BENCH OFF\r\n", now);
        return;
    }
    if(Runtime_GetFault() != RUNTIME_FAULT_NONE)
    {
        StopCar();
        App_QueueSerialText("ERR FAULT\r\n", now);
        return;
    }

    switch(App_Upper(p[0]))
    {
        case 'L': mask = BENCH_MASK_LEFT;  break;
        case 'R': mask = BENCH_MASK_RIGHT; break;
        case 'A': mask = BENCH_MASK_A;     break;
        case 'B': mask = BENCH_MASK_B;     break;
        case 'C': mask = BENCH_MASK_C;     break;
        case 'D': mask = BENCH_MASK_D;     break;
        default:
            App_QueueSerialText("ERR BENCH WHEEL\r\n", now);
            return;
    }
    if(p[1] == '+') dir = 1;
    else if(p[1] == '-') dir = -1;
    else if(p[1] == '0') dir = 0;
    else
    {
        App_QueueSerialText("ERR BENCH DIR\r\n", now);
        return;
    }

    p += 2;
    while(*p == ' ' || *p == '\t') p++;
    if(*p != '\0')
    {
        uint32_t v = 0UL;
        while(*p >= '0' && *p <= '9')
        {
            v = v * 10UL + (uint32_t)(*p - '0');
            if(v > 100UL) { App_QueueSerialText("ERR BENCH DUTY\r\n", now); return; }
            p++;
        }
        if(*p != '\0' || v == 0UL || v > (uint32_t)bench_diag.test_duty)
        {
            App_QueueSerialText("ERR BENCH DUTY\r\n", now);
            return;
        }
        duty = (uint8_t)v;
    }

    if(!BenchDiag_Command(&bench_diag, now, mask, dir, duty, 0UL))
    {
        App_QueueSerialText("ERR BENCH\r\n", now);
        return;
    }
    App_QueueSerialText("OK BENCH\r\n", now);
}

static void App_PumpSerialTx(uint32_t now)
{
    uint8_t budget = SERIAL_TX_BURST_BYTES;

    while(budget > 0U)
    {
        if(!serial_tx_active)
        {
            if(trace_export_state == TRACE_EXP_IDLE) break;
            if(track_enabled || manual_speed > 0U || bench_diag.motor_on)
            {
                App_CancelSerialExport();
                break;
            }
            if(trace_export_state == TRACE_EXP_HEADER)
            {
                serial_tx_len = Trace_FormatCSVHeader(serial_tx_buf, (uint16_t)sizeof(serial_tx_buf));
                serial_tx_pos = 0U;
                serial_tx_last_ok_ms = now;
                serial_tx_active = (serial_tx_len > 0U) ? 1U : 0U;
                trace_export_state = TRACE_EXP_ROWS;
                trace_export_idx = 0U;
            }
            else if(trace_export_state == TRACE_EXP_ROWS)
            {
                TraceSample s;
                if(!Trace_Read(trace_export_idx, &s))
                {
                    trace_export_state = TRACE_EXP_IDLE;
                    break;
                }
                trace_export_idx++;
                serial_tx_len = Trace_FormatCSVRow(&s, serial_tx_buf, (uint16_t)sizeof(serial_tx_buf));
                serial_tx_pos = 0U;
                serial_tx_last_ok_ms = now;
                serial_tx_active = (serial_tx_len > 0U) ? 1U : 0U;
            }
        }

        if(serial_tx_active && serial_tx_pos < serial_tx_len)
        {
            if(SerialIO_TrySendByte((uint8_t)serial_tx_buf[serial_tx_pos]))
            {
                serial_tx_pos++;
                serial_tx_last_ok_ms = now;
                budget--;
                if(serial_tx_pos >= serial_tx_len)
                {
                    serial_tx_active = 0U;
                    serial_tx_pos = serial_tx_len = 0U;
                }
            }
            else
            {
                if((uint32_t)(now - serial_tx_last_ok_ms) >= SERIAL_TX_STALL_MS)
                {
                    /* 导出超时仅中止发送，绝不阻塞控制循环或影响电机安全与 Trace 冻结数据 */
                    serial_tx_active = 0U;
                    serial_tx_pos = serial_tx_len = 0U;
                    trace_export_state = TRACE_EXP_IDLE;
                    serial_tx_abort_count++;
                }
                break;
            }
        }
        else
        {
            serial_tx_active = 0U;
            break;
        }
    }
}
#endif

static void App_SerialStep(uint32_t now)
{
#if XC_ENABLE_SERIAL_CONSOLE
    uint8_t rx_byte;
    uint32_t rx_tick;
    uint8_t rx_budget = SERIAL_RX_BURST_BYTES;
    uint8_t moving;

    if(!debug_modules_ready) App_InitDebugModules(now);

    moving = (uint8_t)(track_enabled || manual_speed > 0U || bench_diag.motor_on);
    CmdTune_SetLocked(&cmd_tune, (uint8_t)(!XC_CMD_ALLOW_TUNE_WHILE_RUNNING && moving));

    while(rx_budget-- && SerialIO_Pop(&rx_byte, &rx_tick))
    {
        CmdTuneEvent evt = CmdTune_Push(&cmd_tune, rx_byte);
        (void)rx_tick;
        switch(evt)
        {
            case CMD_TUNE_STOP:
                App_CancelSerialExport();
                StopCar();
                stop_notice = 3;
                App_QueueSerialText("OK STOP\r\n", now);
                break;

            case CMD_TUNE_GO:
                if(Runtime_GetFault() != RUNTIME_FAULT_NONE)
                {
                    App_QueueSerialText("ERR FAULT\r\n", now);
                }
                else if(bench_diag.step != BENCH_OFF)
                {
                    App_QueueSerialText("ERR BENCH ACTIVE\r\n", now);
                }
                else if(!track_enabled)
                {
                    App_CancelSerialExport();
                    StopCar();
                    GraySensor_ResetTracking();
                    GraySensor_ResetStats();
                    if(!Runtime_AcknowledgeFault(now))
                    {
                        App_QueueSerialText("ERR FAULT\r\n", now);
                    }
                    else
                    {
                        Trace_Reset();
                        track_enabled = 1;
                        sensor_monitor = stop_notice = 0;
                        CmdTune_SetLocked(&cmd_tune, (uint8_t)(!XC_CMD_ALLOW_TUNE_WHILE_RUNNING));
                        App_QueueSerialText("OK GO\r\n", now);
                    }
                }
                else
                {
                    App_QueueSerialText("OK GO\r\n", now);
                }
                break;

            case CMD_TUNE_PARAM:
            {
                char msg[64];
                if(cmd_tune.last_name && strcmp(cmd_tune.last_name, "SPD") == 0)
                {
                    int16_t spd = (int16_t)(tune_spd + 0.5f);
                    if(spd < 30) spd = 30;
                    if(spd > TRACK_MAX_ALLOWED_SPEED) spd = TRACK_MAX_ALLOWED_SPEED;
                    track_base_speed = (uint8_t)spd;
                    tune_spd = (float)track_base_speed;
                    snprintf(msg, sizeof(msg), "OK SPD=%u\r\n", (unsigned int)track_base_speed);
                }
                else if(!GraySensor_SetPIDGains(tune_kp, tune_ki, tune_kd))
                {
                    App_SyncTuneFromRuntime();
                    snprintf(msg, sizeof(msg), "ERR PID\r\n");
                }
                else
                {
                    snprintf(msg, sizeof(msg), "OK %s=%.4f\r\n",
                             cmd_tune.last_name ? cmd_tune.last_name : "PID",
                             (double)cmd_tune.last_value);
                }
                App_QueueSerialText(msg, now);
                break;
            }

            case CMD_TUNE_RESET:
                GraySensor_ResetPIDDefaults();
                track_base_speed = TRACK_DEFAULT_SPEED;
                App_SyncTuneFromRuntime();
                App_QueueSerialText("OK RESET\r\n", now);
                break;

            case CMD_TUNE_QUERY:
            {
                char msg[144];
                App_SyncTuneFromRuntime();
                snprintf(msg, sizeof(msg),
                         "KP=%.4f KI=%.4f KD=%.4f SPD=%u TRACE=%u VBAT=%u RUN=%u BENCH=%u FAULT=%u\r\n",
                         (double)tune_kp, (double)tune_ki, (double)tune_kd,
                         (unsigned int)track_base_speed,
                         (unsigned int)trace_buffer.count,
                         (unsigned int)BatteryAdc_GetMillivolts(),
                         (unsigned int)track_enabled,
                         (unsigned int)bench_diag.step,
                         (unsigned int)Runtime_GetFault());
                App_QueueSerialText(msg, now);
                break;
            }

            case CMD_TUNE_TRACE:
                if(track_enabled || manual_speed > 0U || bench_diag.motor_on)
                {
                    App_QueueSerialText("ERR RUNNING\r\n", now);
                }
                else if(trace_buffer.count == 0U)
                {
                    App_QueueSerialText("ERR TRACE EMPTY\r\n", now);
                }
                else
                {
                    Trace_Freeze();
                    serial_tx_active = 0U;
                    serial_tx_len = serial_tx_pos = 0U;
                    trace_export_idx = 0U;
                    trace_export_state = TRACE_EXP_HEADER;
                }
                break;

            case CMD_TUNE_BENCH:
                App_HandleBenchCommand(cmd_tune.last_arg, now);
                break;

            case CMD_TUNE_LOCKED:
                App_QueueSerialText("ERR LOCKED\r\n", now);
                break;

            case CMD_TUNE_INVALID:
                App_QueueSerialText("ERR INVALID\r\n", now);
                break;

            default:
                break;
        }
    }

    App_PumpSerialTx(now);
#else
    (void)now;
#endif
}

static void HandleKey(KeyEvent event)
{
    /* Runtime faults stay latched until an explicit K2 long press in L/R mode. */
    if(Runtime_GetFault() != RUNTIME_FAULT_NONE &&
       (event == KEY_UP_SHORT || event == KEY_DOWN_SHORT)) return;

    if(bench_diag.step != BENCH_OFF)
    {
        int8_t bench_out[4] = {0, 0, 0, 0};
        BenchStep next = BenchDiag_Update(&bench_diag, Delay_GetTick(), event, bench_out);
        if(next == BENCH_OFF)
        {
            StopCar();
            stop_notice = (event == KEY_BOTH_SHORT) ? 3 : 0;
        }
        else
        {
            App_ApplyBenchOutputs(bench_out);
        }
        return;
    }

    switch(event)
    {
        case KEY_BOTH_SHORT:
            App_CancelSerialExport();
            StopCar();
            stop_notice = 3;
            break;
        case KEY_UP_LONG:
            App_CancelSerialExport();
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
                    App_CancelSerialExport();
                    StopCar();
                    GraySensor_ResetTracking();
                    GraySensor_ResetStats();
                    if(!Runtime_AcknowledgeFault(Delay_GetTick())) break;
                    Trace_Reset();
                    track_enabled = 1;
                    if(debug_modules_ready)
                        CmdTune_SetLocked(&cmd_tune, (uint8_t)(!XC_CMD_ALLOW_TUNE_WHILE_RUNNING));
                }
                sensor_monitor = stop_notice = 0;
            }
            else
            {
                App_CancelSerialExport();
                StopCar();
                sensor_monitor = !sensor_monitor;
                stop_notice = 0;
            }
            break;
        case KEY_UP_SHORT:
        case KEY_DOWN_SHORT:
            if(sensor_monitor)
            {
                if(event == KEY_UP_SHORT)
                {
                    App_CancelSerialExport();
                    StopCar();
                    sensor_monitor = 0;
                    BenchDiag_Enter(&bench_diag, Delay_GetTick());
                }
                break;
            }
            stop_notice = 0;
            if(track_enabled)
            {
                track_base_speed = AdjustSpeed(track_base_speed, event == KEY_UP_SHORT ? 5 : -5, 30);
                tune_spd = (float)track_base_speed;
            }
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
    if(bench_diag.step != BENCH_OFF)
    {
        SetLine(0, BenchDiag_StepText(bench_diag.step));
    }
    else
    {
        snprintf(text, sizeof(text), "%s %s", modes[current_mode],
                 sensor_monitor ? "SENSORS" : (track_enabled ? "TRACK" : "MANUAL"));
        SetLine(0, text);
    }
    snprintf(text, sizeof(text), "V%3u L%3d R%3d",
             (unsigned int)(track_enabled ? track_base_speed : manual_speed),
             (int)left_speed, (int)right_speed);
    SetLine(1, text);
    if(Runtime_GetFault() != RUNTIME_FAULT_NONE)
        SetLine(2, Runtime_GetFault() == RUNTIME_FAULT_WATCHDOG_RESET ?
                Runtime_ResetText() : "FAULT: HOLD K2");
    else if(bench_diag.step != BENCH_OFF)
        SetLine(2, bench_diag.motor_on ? "BENCH: RUNNING" : "BENCH: SAFE 0");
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
    else if(sensor_monitor) SetLine(2, "K1:Bench K2:Exit");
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
        if(track_enabled || manual_speed || bench_diag.step != BENCH_OFF) StopCar();
        stop_notice = Runtime_GetFault() == RUNTIME_FAULT_WATCHDOG_RESET ? 5 : 6;
    }
    if((uint32_t)(now - app_last_control) < TRACK_CONTROL_PERIOD_MS) return;
    /* Sample once using real elapsed time. Never burst stale catch-up frames. */
    app_last_control = now;
    BatteryAdc_Update(now);
    GraySensor_UpdateAll();
    if(bench_diag.step != BENCH_OFF)
    {
        int8_t bench_out[4] = {0, 0, 0, 0};
        (void)BenchDiag_Update(&bench_diag, now, KEY_NONE, bench_out);
        App_ApplyBenchOutputs(bench_out);
    }
    else if(track_enabled)
    {
        GraySensor_CalculateTrackingSpeeds(track_base_speed, &left_speed, &right_speed);
        if(left_speed == 0 && right_speed == 0)
        {
            Motor_BrakeAll();
        }
        else if(Runtime_GetFault() == RUNTIME_FAULT_NONE)
        {
            Motor_EnableStandby();
            Motor_SetLeftRight(left_speed, right_speed);
        }
        Trace_RecordEx(Delay_GetTick(), 0U, left_speed, right_speed, 0U,
                       0, 0, 0, 0UL, BatteryAdc_GetMillivolts());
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
    else if(manual_speed == 0U)
    {
        Motor_DisableStandby();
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
    /* 最先初始化电机并保持 STBY 拉低禁用，上电绝不自动行驶 */
    Motor_Init();
    Delay_Init();
    Key_Init();
    GraySensor_Init();
    OLED_Init();
    Motor_SetMode(current_mode);
    memset(display_shown, ' ', sizeof(display_shown));
    app_last_control = app_last_display = Delay_GetTick();
    App_InitDebugModules(app_last_control);
    Runtime_Init(app_last_control);
    stop_notice = 5;
    BuildDisplay();

    while(1)
    {
        uint32_t now = Delay_GetTick();
        Runtime_Tick(now);
        if(Runtime_GetFault() != RUNTIME_FAULT_NONE &&
           (track_enabled || manual_speed || bench_diag.step != BENCH_OFF)) StopCar();
        HandleKey(Key_GetEvent());
        now = Delay_GetTick();
        App_SerialStep(now);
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
