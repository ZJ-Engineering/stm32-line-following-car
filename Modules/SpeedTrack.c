#include "SpeedTrack.h"
#include <stdlib.h>
#include <string.h>

void SpeedTrack_Init(SpeedTrack *st, const SpeedTrackConfig *cfg)
{
    memset(st, 0, sizeof(*st));
    if(cfg) st->config = *cfg;
}

void SpeedTrack_Reset(SpeedTrack *st)
{
    if(!st) return;
    st->prev_error = 0;
    st->has_prev = 0U;
}

void SpeedTrack_Compute(SpeedTrack *st, int8_t error, uint16_t target_mm_s, uint32_t dt_ms,
                        int32_t *left_mm_s, int32_t *right_mm_s)
{
    const SpeedTrackConfig *c;
    float deriv = 0.0f, diff_f;
    int32_t cruise, diff, l, r, max_w;
    int abs_err;
    if(!left_mm_s || !right_mm_s) return;
    *left_mm_s = 0;
    *right_mm_s = 0;
    if(!st || target_mm_s == 0U) return;

    c = &st->config;
    if(error > 100) error = 100;
    if(error < -100) error = -100;
    abs_err = abs((int)error);

    /* 过弯自适应微降速，提升高速过弯抓地力 */
    {
        uint32_t slow_pct = c->curve_slow_pct > 60U ? 60U : c->curve_slow_pct;
        cruise = (int32_t)target_mm_s - (int32_t)((uint32_t)target_mm_s * (uint32_t)abs_err * slow_pct / 10000UL);
        if(cruise < 0) cruise = 0;
    }

    if(st->has_prev && dt_ms > 0U && dt_ms <= 200U)
    {
        deriv = (float)(error - st->prev_error) * 1000.0f / (float)dt_ms;
    }
    st->prev_error = error;
    st->has_prev = 1U;

    /* 偏差为正表示黑线在左侧 -> 需要左转 -> 左轮减速、右轮加速 */
    diff_f = c->steer_kp * (float)error + c->steer_kd * deriv;
    if(diff_f > (float)c->max_diff_mm_s) diff_f = (float)c->max_diff_mm_s;
    if(diff_f < -(float)c->max_diff_mm_s) diff_f = -(float)c->max_diff_mm_s;
    diff = (int32_t)(diff_f >= 0.0f ? (diff_f + 0.5f) : (diff_f - 0.5f));

    l = cruise - diff;
    r = cruise + diff;
    max_w = (int32_t)c->max_wheel_mm_s;
    if(!c->allow_reverse)
    {
        if(l < 0) l = 0;
        if(r < 0) r = 0;
    }
    if(max_w > 0)
    {
        if(l > max_w) l = max_w;
        if(r > max_w) r = max_w;
        if(l < -max_w) l = -max_w;
        if(r < -max_w) r = -max_w;
    }
    *left_mm_s = l;
    *right_mm_s = r;
}

uint16_t SpeedTrack_PaceSpeed(uint32_t remain_mm, uint32_t remain_ms,
                              uint16_t min_mm_s, uint16_t max_mm_s)
{
    uint64_t need;
    if(min_mm_s > max_mm_s)
    {
        uint16_t tmp = min_mm_s;
        min_mm_s = max_mm_s;
        max_mm_s = tmp;
    }
    if(remain_mm == 0U) return 0U;
    if(remain_ms == 0U) return max_mm_s;
    /* 目标速度 = 剩余距离(mm) * 1000 / 剩余时间(ms) */
    need = ((uint64_t)remain_mm * 1000ULL + (uint64_t)remain_ms / 2ULL) / (uint64_t)remain_ms;
    if(need < (uint64_t)min_mm_s) return min_mm_s;
    if(need > (uint64_t)max_mm_s) return max_mm_s;
    return (uint16_t)need;
}
