#include "GyroCruise.h"
#include <string.h>

void GyroCruise_Start(GyroCruise *c, const GyroCruiseConfig *cfg,
                      float target_yaw_deg, uint32_t current_mm, uint32_t now)
{
    memset(c, 0, sizeof(*c));
    c->state = CRUISE_FAULT;
    if(!cfg) return;
    c->config = *cfg;
    c->target_yaw = target_yaw_deg;
    c->start_tick = now;
    c->origin_mm = current_mm;

    if(!cfg->base_pwm || cfg->base_pwm > 100U ||
       !cfg->max_pwm || cfg->max_pwm > 100U ||
       cfg->base_pwm > cfg->max_pwm ||
       cfg->max_steer > 100U ||
       cfg->kp < 0.0f || cfg->kp > 50.0f ||
       cfg->kd < 0.0f || cfg->kd > 20.0f ||
       !cfg->timeout_ms || cfg->min_run_ms >= cfg->timeout_ms ||
       !(target_yaw_deg >= -100000.0f && target_yaw_deg <= 100000.0f))
    {
        return;
    }
    c->state = CRUISE_RUNNING;
}

GyroCruiseState GyroCruise_Update(GyroCruise *c, uint32_t now,
                                  float current_yaw_deg, float gyro_dps, uint8_t gyro_valid,
                                  uint8_t line_detected, uint32_t current_mm,
                                  Drive *out)
{
    float err, steer_f;
    int16_t steer;
    uint32_t elapsed;
    if(!out) return CRUISE_FAULT;
    out->left = 0;
    out->right = 0;
    if(!c || c->state != CRUISE_RUNNING) return c ? c->state : CRUISE_FAULT;

    if(!gyro_valid ||
       !(current_yaw_deg >= -100000.0f && current_yaw_deg <= 100000.0f) ||
       !(gyro_dps >= -2000.0f && gyro_dps <= 2000.0f))
    {
        c->state = CRUISE_FAULT;
        return c->state;
    }

    elapsed = (uint32_t)(now - c->start_tick);
    if(elapsed >= c->config.timeout_ms)
    {
        c->state = CRUISE_TIMEOUT;
        return c->state;
    }

    /* 可选里程到达判断 */
    if(c->config.target_mm > 0U && current_mm >= c->origin_mm &&
       (uint32_t)(current_mm - c->origin_mm) >= c->config.target_mm)
    {
        c->state = CRUISE_REACHED_DIST;
        return c->state;
    }

    /* 过最小屏蔽时间后，检测是否连续踩到黑线 */
    if(elapsed >= c->config.min_run_ms && line_detected)
    {
        if(!c->line_pending)
        {
            c->line_pending = 1U;
            c->line_since = now;
        }
        if((uint32_t)(now - c->line_since) >= c->config.confirm_ms)
        {
            c->state = CRUISE_HIT_LINE;
            return c->state;
        }
    }
    else
    {
        c->line_pending = 0U;
    }

    /* PD 航向保持：误差为正表示偏右、需向左修正（右轮加快、左轮减慢） */
    err = c->target_yaw - current_yaw_deg;
    steer_f = err * c->config.kp - gyro_dps * c->config.kd;
    if(steer_f > (float)c->config.max_steer) steer_f = (float)c->config.max_steer;
    if(steer_f < -(float)c->config.max_steer) steer_f = -(float)c->config.max_steer;
    steer = (int16_t)(steer_f >= 0.0f ? (int)(steer_f + 0.5f) : (int)(steer_f - 0.5f));

    *out = Drive_Mix((int16_t)c->config.base_pwm, steer, c->config.max_pwm, 0U);
    return c->state;
}
