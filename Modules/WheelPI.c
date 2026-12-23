#include "WheelPI.h"
#include <string.h>

void WheelPI_Init(WheelPI *w, const WheelConfig *cfg)
{
    uint8_t invalid;
    memset(w, 0, sizeof(*w));
    if(!cfg) { w->fault = w->cfg_invalid = 1U; return; }
    w->config = *cfg;
    invalid = (uint8_t)!(cfg->feedforward >= 0.0f && cfg->feedforward <= 100.0f &&
                         cfg->kp >= 0.0f && cfg->kp <= 100.0f &&
                         cfg->ki >= 0.0f && cfg->ki <= 100.0f &&
                         cfg->integral_limit >= 0.0f && cfg->integral_limit <= 100.0f &&
                         cfg->max_dt_ms && cfg->max_dt_ms <= 1000U &&
                         cfg->stall_ms >= cfg->max_dt_ms && cfg->stall_ms <= 60000U &&
                         cfg->limit && cfg->limit <= 100U);
    w->cfg_invalid = invalid;
    w->fault = invalid;
}

void WheelPI_ClearFault(WheelPI *w)
{
    if(!w || w->cfg_invalid) return;
    w->fault = 0U;
    w->integral = 0.0f;
    w->quiet_ms = 0U;
}

int8_t WheelPI_Feedforward(const WheelPI *w, int32_t target_mm_s)
{
    float ff, lim;
    if(!w || w->fault || target_mm_s == 0) return 0;
    ff = w->config.feedforward * (float)target_mm_s;
    lim = (float)w->config.limit;
    if(ff > lim) ff = lim;
    if(ff < -lim) ff = -lim;
    return (int8_t)(ff >= 0.0f ? (int)(ff + 0.5f) : (int)(ff - 0.5f));
}

uint8_t WheelPI_Update(WheelPI *w, uint32_t target_mm_s, uint32_t measured_mm_s,
                       uint32_t dt_ms, uint8_t sensor_valid)
{
    const WheelConfig *c = &w->config;
    float error, base, trial, duty;
    if(w->fault) return 0U;
    if(!target_mm_s)
    {
        w->integral = 0.0f;
        w->quiet_ms = 0U;
        return 0U;
    }
    if(!sensor_valid || !dt_ms || dt_ms > c->max_dt_ms ||
       target_mm_s > 100000U || measured_mm_s > 100000U)
    {
        goto fail;
    }
    w->quiet_ms = measured_mm_s ? 0U : (w->quiet_ms + dt_ms);
    if(w->quiet_ms >= c->stall_ms) goto fail;

    error = (float)target_mm_s - (float)measured_mm_s;
    base = c->feedforward * (float)target_mm_s + c->kp * error;
    trial = w->integral + c->ki * error * (float)dt_ms / 1000.0f;
    if(trial > c->integral_limit) trial = c->integral_limit;
    if(trial < -c->integral_limit) trial = -c->integral_limit;
    /* 抗积分饱和：输出已顶死且误差还在往饱和方向推时停止累积 */
    if(!((base + trial > (float)c->limit && error > 0.0f) ||
         (base + trial < 0.0f && error < 0.0f)))
    {
        w->integral = trial;
    }

    duty = base + w->integral;
    if(duty <= 0.0f) return 0U;
    if(duty >= (float)c->limit) return c->limit;
    return (uint8_t)(duty + 0.5f);

fail:
    w->fault = 1U;
    w->integral = 0.0f;
    return 0U;
}

int8_t WheelPI_UpdateSigned(WheelPI *w, int32_t target_mm_s, int32_t measured_mm_s,
                            uint32_t dt_ms, uint8_t sensor_valid)
{
    const WheelConfig *c = &w->config;
    float error, base, trial, duty, lim;
    int32_t abs_target, abs_meas;
    if(!w || w->fault) return 0;
    if(target_mm_s == 0)
    {
        w->integral = 0.0f;
        w->quiet_ms = 0U;
        return 0;
    }
    abs_target = target_mm_s < 0 ? -target_mm_s : target_mm_s;
    abs_meas = measured_mm_s < 0 ? -measured_mm_s : measured_mm_s;
    if(!sensor_valid || !dt_ms || dt_ms > c->max_dt_ms ||
       abs_target > 100000 || abs_meas > 100000)
    {
        goto fail;
    }

    w->quiet_ms = (abs_meas > 0) ? 0U : (w->quiet_ms + dt_ms);
    if(w->quiet_ms >= c->stall_ms) goto fail;

    error = (float)target_mm_s - (float)measured_mm_s;
    base = c->feedforward * (float)target_mm_s + c->kp * error;
    trial = w->integral + c->ki * error * (float)dt_ms / 1000.0f;
    if(trial > c->integral_limit) trial = c->integral_limit;
    if(trial < -c->integral_limit) trial = -c->integral_limit;
    lim = (float)c->limit;
    if(!((base + trial > lim && error > 0.0f) ||
         (base + trial < -lim && error < 0.0f)))
    {
        w->integral = trial;
    }

    duty = base + w->integral;
    if(duty > lim) duty = lim;
    if(duty < -lim) duty = -lim;
    return (int8_t)(duty >= 0.0f ? (int)(duty + 0.5f) : (int)(duty - 0.5f));

fail:
    w->fault = 1U;
    w->integral = 0.0f;
    return 0;
}
