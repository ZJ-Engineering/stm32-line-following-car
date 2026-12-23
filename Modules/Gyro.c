#include "Gyro.h"
#include <string.h>

void Gyro_Init(Gyro *g, uint16_t calibration_samples, float still_dps, uint32_t max_dt_ms)
{
    memset(g, 0, sizeof(*g));
    g->required = calibration_samples;
    g->still_dps = still_dps;
    g->max_dt_ms = max_dt_ms;
    g->state = (calibration_samples && still_dps > 0.0f && still_dps <= 50.0f &&
                max_dt_ms && max_dt_ms <= 100U) ? GYRO_CALIBRATING : GYRO_FAULT;
}

void Gyro_ResetYaw(Gyro *g)
{
    if(!g) return;
    g->yaw_deg = 0.0f;
    g->total_yaw_deg = 0.0f;
    g->previous_dps = 0.0f;
}

GyroState Gyro_Update(Gyro *g, uint32_t now, float dps, uint8_t valid)
{
    uint32_t dt = now - g->tick;
    float rate, delta;

    if(g->state == GYRO_IDLE || g->state == GYRO_FAULT) return g->state;
    /* 无效值、NaN、超量程或采样断档过久 -> 锁故障防积分漂飞 */
    if(!valid || !(dps >= -2000.0f && dps <= 2000.0f) ||
       (g->samples && dt > g->max_dt_ms))
    {
        g->last_dps = 0.0f;
        return g->state = GYRO_FAULT;
    }
    if(g->samples && !dt) return g->state;
    g->tick = now;

    /* 静止零偏校准阶段 */
    if(g->state == GYRO_CALIBRATING)
    {
        if(dps > g->still_dps || dps < -g->still_dps)
        {
            g->bias_dps = 0.0f;
            g->samples = 0U;
            return g->state;
        }
        g->samples++;
        g->bias_dps += (dps - g->bias_dps) / (float)g->samples;
        if(g->samples == g->required)
        {
            g->previous_dps = 0.0f;
            g->last_dps = 0.0f;
            g->state = GYRO_READY;
        }
        return g->state;
    }

    /* 梯形法积分角度：delta = (rate_prev + rate_now) / 2 * (dt / 1000) */
    rate = dps - g->bias_dps;
    delta = (g->previous_dps + rate) * (float)dt / 2000.0f;
    g->previous_dps = rate;
    g->last_dps = rate;

    g->total_yaw_deg += delta;
    g->yaw_deg += delta;
    while(g->yaw_deg >= 180.0f) g->yaw_deg -= 360.0f;
    while(g->yaw_deg < -180.0f) g->yaw_deg += 360.0f;
    return g->state;
}
