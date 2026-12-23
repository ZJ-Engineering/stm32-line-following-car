#include "RangeGate.h"
#include <string.h>

static uint16_t RangeGate_Median3(uint16_t a, uint16_t b, uint16_t c)
{
    if(a > b) { uint16_t t = a; a = b; b = t; }
    if(b > c) { uint16_t t = b; b = c; c = t; }
    if(a > b) { uint16_t t = a; a = b; b = t; }
    return b;
}

void RangeGate_Init(RangeGate *r, const RangeConfig *cfg)
{
    uint8_t invalid;
    memset(r, 0, sizeof(*r));
    if(!cfg) { r->blocked = r->fault = r->cfg_invalid = 1U; return; }
    r->config = *cfg;
    r->blocked = 1U;
    invalid = (uint8_t)!(cfg->stop_mm && cfg->stop_mm < cfg->release_mm &&
                         cfg->release_mm <= cfg->full_mm && cfg->full_mm <= cfg->max_mm &&
                         cfg->stale_ms && cfg->confirm &&
                         (cfg->mode == RANGE_MODE_FOLLOW || cfg->mode == RANGE_MODE_AVOID));
    r->cfg_invalid = invalid;
    r->fault = invalid;
}

void RangeGate_ClearFault(RangeGate *r)
{
    if(!r || r->cfg_invalid) return;
    r->fault = 0U;
    r->bad_count = 0U;
    r->clear_count = 0U;
    r->stop_count = 0U;
    r->hist_count = 0U;
    r->hist_idx = 0U;
    r->blocked = 1U;
}

void RangeGate_SampleOpenAir(RangeGate *r, uint32_t now)
{
    if(!r || r->cfg_invalid) return;
    if(r->config.mode == RANGE_MODE_AVOID)
    {
        RangeGate_Sample(r, now, r->config.max_mm, 1U);
    }
    else
    {
        RangeGate_Sample(r, now, 0U, 0U);
    }
}

void RangeGate_Sample(RangeGate *r, uint32_t now, uint16_t mm, uint8_t valid)
{
    const RangeConfig *c;
    uint8_t same_tick, stale, stop_need;
    uint16_t eff_mm;
    if(!r || r->cfg_invalid) return;
    c = &r->config;

    if(r->fault && !c->auto_recover) return;

    /* 避障模式下超出 max_mm 视为前方空旷畅通 */
    if(valid && c->mode == RANGE_MODE_AVOID && mm > c->max_mm)
    {
        mm = c->max_mm;
    }

    stale = (uint8_t)(r->seen && (uint32_t)(now - r->tick) >= c->stale_ms);
    if(!valid || !mm || mm > c->max_mm || (stale && !c->auto_recover))
    {
        r->clear_count = 0U;
        if(r->bad_count < 255U) r->bad_count++;
        if(stale || r->bad_count > c->max_bad_frames)
        {
            r->fault = 1U;
            r->blocked = 1U;
            r->stop_count = 0U;
            r->hist_count = 0U;
        }
        return;
    }

    if(r->fault || stale)
    {
        r->fault = 0U;
        r->blocked = 1U;
        r->clear_count = 0U;
        r->stop_count = 0U;
        r->hist_count = 0U;
        r->hist_idx = 0U;
    }
    r->bad_count = 0U;

    same_tick = (uint8_t)(r->seen && now == r->tick);

    /* 可选 3 点中值滤波：仅在新时间戳到达时更新滑窗，滤除单帧极小噪点尖刺 */
    eff_mm = mm;
    if(c->median3)
    {
        if(!same_tick || r->hist_count == 0U)
        {
            r->hist[r->hist_idx] = mm;
            r->hist_idx = (uint8_t)((r->hist_idx + 1U) % 3U);
            if(r->hist_count < 3U) r->hist_count++;
        }
        if(r->hist_count == 3U)
        {
            eff_mm = RangeGate_Median3(r->hist[0], r->hist[1], r->hist[2]);
        }
    }

    /* 近距停车判定：支持即时（stop_confirm<=1）或严格连续 N 帧近距（stop_confirm>=2） */
    stop_need = c->stop_confirm ? c->stop_confirm : 1U;
    if(eff_mm <= c->stop_mm)
    {
        r->clear_count = 0U;
        if(!same_tick || r->stop_count == 0U)
        {
            if(r->stop_count < 255U) r->stop_count++;
        }
        if(r->stop_count >= stop_need)
        {
            r->blocked = 1U;
        }
    }
    else
    {
        r->stop_count = 0U;
    }

    if(r->blocked)
    {
        if(eff_mm < c->release_mm)
        {
            r->clear_count = 0U;
        }
        else if(!same_tick && ++r->clear_count >= c->confirm)
        {
            r->blocked = 0U;
        }
    }

    r->mm = eff_mm;
    r->tick = now;
    r->seen = 1U;
}

uint8_t RangeGate_Limit(RangeGate *r, uint32_t now, uint8_t requested)
{
    const RangeConfig *c;
    if(!r || !r->seen) return 0U;
    c = &r->config;
    if((uint32_t)(now - r->tick) >= c->stale_ms)
    {
        r->fault = 1U;
        r->blocked = 1U;
        r->clear_count = 0U;
        r->stop_count = 0U;
        r->hist_count = 0U;
    }
    if(r->fault || r->blocked) return 0U;
    if(requested > 100U) requested = 100U;
    if(r->mm >= c->full_mm) return requested;
    if(r->mm <= c->stop_mm)
    {
        /* 处于严格连续多帧确认的第 1 帧（尚未 blocked）时，不提前急停 */
        if(c->stop_confirm > 1U && r->stop_count < c->stop_confirm) return requested;
        return 0U;
    }
    return (uint8_t)((uint32_t)requested * (uint32_t)(r->mm - c->stop_mm) /
                     (uint32_t)(c->full_mm - c->stop_mm));
}

void RangeGate_Apply(RangeGate *r, uint32_t now, int8_t *left, int8_t *right)
{
    int16_t l, rgt, sum, peak_pos;
    uint8_t cap;
    if(!left || !right) return;
    l = (int16_t)(*left);
    rgt = (int16_t)(*right);
    sum = (int16_t)(l + rgt);

    /* 纯原地自转（l + r == 0）或倒车（l + r < 0）无向前撞障分量，允许脱困 */
    if(sum <= 0) return;

    /* 凡具有前向运动分量（含直行、弯道、单侧前转 0/+60、前向差速 -10/+60）一律保护 */
    cap = RangeGate_Limit(r, now, 100U);
    if(cap == 0U)
    {
        *left = 0;
        *right = 0;
        return;
    }

    peak_pos = l > rgt ? l : rgt;
    if(peak_pos > (int16_t)cap)
    {
        /* 按最大正向轮速等比缩放左右轮，既降速又不破坏当前转弯方向 */
        *left  = (int8_t)((int32_t)l * (int32_t)cap / (int32_t)peak_pos);
        *right = (int8_t)((int32_t)rgt * (int32_t)cap / (int32_t)peak_pos);
    }
}
