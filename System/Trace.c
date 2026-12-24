#include "Trace.h"
#include "GraySensor.h"
#include "Runtime.h"
#include <stdio.h>

volatile TraceBuffer trace_buffer = {0, 0, 1};

static int16_t TraceScaled(float value)
{
    if(value > 327.67f) return 32767;
    if(value < -327.67f) return -32767;
    return (int16_t)(value * 100.0f);
}

void Trace_Reset(void)
{
    trace_buffer.next = 0;
    trace_buffer.count = 0;
    trace_buffer.frozen = 0;
}

void Trace_RecordEx(uint32_t now, uint8_t action_id, int8_t left_pwm, int8_t right_pwm,
                    uint8_t custom_stop_reason, int16_t left_mm_s, int16_t right_mm_s,
                    int16_t yaw_x10, uint32_t dist_mm, uint16_t vbat_mv)
{
    TraceSample sample;
    TrackingDiagnostics diagnostics;
    PID_Controller pid;
    uint8_t trk_stop;
    if(trace_buffer.frozen) return;

    diagnostics = GraySensor_GetDiagnostics();
    pid = GraySensor_GetPIDState();
    trk_stop = (uint8_t)GraySensor_GetStopReason();

    sample.tick_ms          = now;
    sample.raw_pattern      = diagnostics.raw_pattern;
    sample.filtered_pattern = diagnostics.filtered_pattern;
    sample.selected_pattern = diagnostics.selected_pattern;
    sample.confidence       = diagnostics.confidence;
    sample.phase            = (uint8_t)diagnostics.phase;
    sample.stop_reason      = custom_stop_reason ? custom_stop_reason : trk_stop;
    sample.runtime_fault    = (uint8_t)Runtime_GetFault();
    sample.reset_reason     = (uint8_t)Runtime_GetResetReason();
    sample.error            = GraySensor_CalculateError();
    sample.left_pwm         = left_pwm;
    sample.right_pwm        = right_pwm;
    sample.action_id        = action_id;
    sample.p_x100           = TraceScaled(pid.p_term);
    sample.i_x100           = TraceScaled(pid.i_term);
    sample.d_x100           = TraceScaled(pid.d_term);
    sample.left_mm_s        = left_mm_s;
    sample.right_mm_s       = right_mm_s;
    sample.yaw_x10          = yaw_x10;
    sample.vbat_mv          = vbat_mv;
    sample.dist_mm          = dist_mm;

    /* 同毫秒内若发生停车终态覆盖记录，原地更新最新槽位，保证导出 CSV 时间戳严格单调递增 */
    if(trace_buffer.count > 0U)
    {
        uint16_t prev = (uint16_t)((trace_buffer.next + TRACE_CAPACITY - 1U) % TRACE_CAPACITY);
        if(trace_buffer.samples[prev].tick_ms == now)
        {
            trace_buffer.samples[prev] = sample;
            return;
        }
    }

    trace_buffer.samples[trace_buffer.next] = sample;
    trace_buffer.next = (uint16_t)((trace_buffer.next + 1U) % TRACE_CAPACITY);
    if(trace_buffer.count < TRACE_CAPACITY) trace_buffer.count++;
}

void Trace_Record(uint32_t now, int8_t left, int8_t right)
{
    Trace_RecordEx(now, 0U, left, right, 0U, 0, 0, 0, 0UL, 0U);
}

void Trace_Freeze(void)
{
    trace_buffer.frozen = 1;
}

uint8_t Trace_Read(uint16_t index, TraceSample *sample)
{
    uint16_t oldest;
    if(sample == 0 || index >= trace_buffer.count) return 0;
    oldest = (uint16_t)((trace_buffer.next + TRACE_CAPACITY - trace_buffer.count) % TRACE_CAPACITY);
    *sample = trace_buffer.samples[(oldest + index) % TRACE_CAPACITY];
    return 1;
}

uint16_t Trace_FormatCSVHeader(char *buf, uint16_t size)
{
    int n;
    if(!buf || size == 0U) return 0U;
    n = snprintf(buf, size,
                 "tick_ms,action,raw_hex,filt_hex,phase,err,l_pwm,r_pwm,stop,fault,rst,l_mms,r_mms,yaw_x10,dist_mm,vbat_mv\r\n");
    if(n <= 0) return 0U;
    return (uint16_t)(n >= (int)size ? (size - 1U) : n);
}

uint16_t Trace_FormatCSVRow(const TraceSample *s, char *buf, uint16_t size)
{
    int n;
    if(!s || !buf || size == 0U) return 0U;
    n = snprintf(buf, size,
                 "%lu,%u,%02X,%02X,%u,%d,%d,%d,%u,%u,%u,%d,%d,%d,%lu,%u\r\n",
                 (unsigned long)s->tick_ms,
                 (unsigned int)s->action_id,
                 (unsigned int)s->raw_pattern,
                 (unsigned int)s->filtered_pattern,
                 (unsigned int)s->phase,
                 (int)s->error,
                 (int)s->left_pwm,
                 (int)s->right_pwm,
                 (unsigned int)s->stop_reason,
                 (unsigned int)s->runtime_fault,
                 (unsigned int)s->reset_reason,
                 (int)s->left_mm_s,
                 (int)s->right_mm_s,
                 (int)s->yaw_x10,
                 (unsigned long)s->dist_mm,
                 (unsigned int)s->vbat_mv);
    if(n <= 0) return 0U;
    return (uint16_t)(n >= (int)size ? (size - 1U) : n);
}
