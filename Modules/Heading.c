#include "Heading.h"
#include <string.h>

float Heading_Error(float target_deg, float current_deg)
{
    float e = target_deg - current_deg;
    while(e > 180.0f) e -= 360.0f;
    while(e < -180.0f) e += 360.0f;
    return e;
}

static uint8_t Heading_ConfigValid(const HeadingConfig *cfg)
{
    if(!cfg) return 0U;
    return (uint8_t)(cfg->kp > 0.0f && cfg->kp <= 100.0f &&
                     cfg->kd >= 0.0f && cfg->kd <= 20.0f &&
                     cfg->tolerance_deg >= 0.0f && cfg->tolerance_deg < 180.0f &&
                     cfg->max_pwm > 0U && cfg->max_pwm <= 100U &&
                     cfg->min_pwm <= cfg->max_pwm &&
                     cfg->settle_ms < cfg->timeout_ms);
}

void Heading_Start(Heading *h, const HeadingConfig *cfg, float target_deg, uint32_t now)
{
    memset(h, 0, sizeof(*h));
    if(!cfg) { h->state = HEADING_FAILED; return; }
    h->config = *cfg;
    h->target_deg = target_deg;
    h->start = now;
    h->use_continuous = 0U;
    h->state = (target_deg >= -180.0f && target_deg <= 180.0f &&
                Heading_ConfigValid(cfg)) ? HEADING_TURN : HEADING_FAILED;
}

void Heading_StartRelative(Heading *h, const HeadingConfig *cfg,
                           float current_total_yaw, float delta_deg, uint32_t now)
{
    memset(h, 0, sizeof(*h));
    if(!cfg) { h->state = HEADING_FAILED; return; }
    h->config = *cfg;
    h->target_deg = current_total_yaw + delta_deg;
    h->start = now;
    h->use_continuous = 1U;
    h->state = (delta_deg >= -720.0f && delta_deg <= 720.0f &&
                current_total_yaw >= -100000.0f && current_total_yaw <= 100000.0f &&
                Heading_ConfigValid(cfg)) ? HEADING_TURN : HEADING_FAILED;
}

int8_t Heading_UpdatePD(Heading *h, uint32_t now, float current_deg, float gyro_dps, uint8_t valid)
{
    float error, magnitude, raw_u, abs_u;
    if(!h || h->state != HEADING_TURN) return 0;

    /* 检查数据有效性与超时 */
    if(!valid ||
       !(gyro_dps >= -2000.0f && gyro_dps <= 2000.0f) ||
       (!h->use_continuous && !(current_deg >= -180.0f && current_deg <= 180.0f)) ||
       (h->use_continuous && !(current_deg >= -100000.0f && current_deg <= 100000.0f)) ||
       (uint32_t)(now - h->start) >= h->config.timeout_ms)
    {
        h->state = HEADING_FAILED;
        return 0;
    }

    error = h->use_continuous ? (h->target_deg - current_deg)
                              : Heading_Error(h->target_deg, current_deg);
    magnitude = error < 0.0f ? -error : error;

    /* 进入角度容差窗：立即刹车并计时稳定 settle_ms */
    if(magnitude <= h->config.tolerance_deg)
    {
        if(!h->settling)
        {
            h->within_since = now;
            h->settling = 1U;
        }
        if((uint32_t)(now - h->within_since) >= h->config.settle_ms)
        {
            h->state = HEADING_DONE;
        }
        return 0;
    }
    h->settling = 0U;

    /* PD 控制律：u = kp * error - kd * gyro_dps（朝目标快冲时 D 项提前减速防过冲） */
    raw_u = error * h->config.kp - gyro_dps * h->config.kd;
    abs_u = raw_u < 0.0f ? -raw_u : raw_u;

    /* 若阻尼刚好把输出拉成与误差相反（说明惯性已足够靠过去），直接给 0 刹车滑行 */
    if(raw_u * error <= 0.0f) return 0;

    if(abs_u > (float)h->config.max_pwm) abs_u = (float)h->config.max_pwm;
    if(abs_u < (float)h->config.min_pwm) abs_u = (float)h->config.min_pwm;
    return (int8_t)(error < 0.0f ? -(int)(abs_u + 0.5f) : (int)(abs_u + 0.5f));
}

int8_t Heading_Update(Heading *h, uint32_t now, float current_deg, uint8_t valid)
{
    return Heading_UpdatePD(h, now, current_deg, 0.0f, valid);
}
