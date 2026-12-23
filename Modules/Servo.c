#include "Servo.h"
#include <string.h>

static float Servo_ClampDeg(const ServoConfig *cfg, float deg)
{
    if(deg < cfg->min_deg) deg = cfg->min_deg;
    if(deg > cfg->max_deg) deg = cfg->max_deg;
    if(deg < 0.0f) deg = 0.0f;
    if(deg > 180.0f) deg = 180.0f;
    return deg;
}

uint16_t Servo_AngleToUs(const ServoConfig *cfg, float deg)
{
    float clamped, span, us_f;
    int32_t us;
    if(!cfg || cfg->max_us <= cfg->min_us) return 1500U;
    clamped = Servo_ClampDeg(cfg, deg);
    span = (float)(cfg->max_us - cfg->min_us);
    us_f = (float)cfg->min_us + clamped * span / 180.0f;
    us = (int32_t)(us_f + 0.5f) + (int32_t)cfg->trim_us;
    if(us < (int32_t)cfg->min_us) us = (int32_t)cfg->min_us;
    if(us > (int32_t)cfg->max_us) us = (int32_t)cfg->max_us;
    return (uint16_t)us;
}

void Servo_Init(Servo *s, const ServoConfig *cfg, float init_deg)
{
    memset(s, 0, sizeof(*s));
    if(!cfg) return;
    s->config = *cfg;
    s->current_deg = Servo_ClampDeg(cfg, init_deg);
    s->target_deg = s->current_deg;
    s->pulse_us = Servo_AngleToUs(cfg, s->current_deg);
}

void Servo_SetTarget(Servo *s, float deg)
{
    if(!s) return;
    s->target_deg = Servo_ClampDeg(&s->config, deg);
}

uint16_t Servo_Update(Servo *s, uint32_t dt_ms)
{
    float diff, step;
    if(!s) return 1500U;
    if(s->config.max_deg_per_sec <= 0.0f)
    {
        s->current_deg = s->target_deg;
    }
    else if(dt_ms > 0U)
    {
        if(dt_ms > 200U) dt_ms = 200U;
        step = s->config.max_deg_per_sec * (float)dt_ms / 1000.0f;
        diff = s->target_deg - s->current_deg;
        if(diff > step) s->current_deg += step;
        else if(diff < -step) s->current_deg -= step;
        else s->current_deg = s->target_deg;
    }
    s->pulse_us = Servo_AngleToUs(&s->config, s->current_deg);
    return s->pulse_us;
}
