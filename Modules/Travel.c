#include "Travel.h"
#include <string.h>

void Travel_StartFrom(Travel *t, const TravelConfig *cfg, uint32_t now,
                      uint32_t current_left_mm, uint32_t current_right_mm)
{
    memset(t, 0, sizeof(*t));
    if(!cfg) { t->state = TRAVEL_FAULT; return; }
    t->config = *cfg;
    t->start = now;
    t->progress_at = now;
    t->origin_left = current_left_mm;
    t->origin_right = current_right_mm;
    t->mm = 0U;
    t->state = (cfg->target_mm && cfg->timeout_ms && cfg->stall_ms &&
                cfg->approach_mm_s && cfg->cruise_mm_s >= cfg->approach_mm_s)
               ? TRAVEL_RUN : TRAVEL_FAULT;
}

void Travel_Start(Travel *t, const TravelConfig *cfg, uint32_t now)
{
    Travel_StartFrom(t, cfg, now, 0U, 0U);
}

uint16_t Travel_Update(Travel *t, uint32_t now, uint32_t left_mm, uint32_t right_mm,
                       uint8_t valid)
{
    const TravelConfig *c;
    uint32_t dl, dr, skew, mm, remaining;
    if(!t || t->state != TRAVEL_RUN) return 0U;
    c = &t->config;

    /* 里程倒退小于起点偏移（说明 Odom 被异常清零或溢出错乱）-> 保护停车 */
    if(!valid || left_mm < t->origin_left || right_mm < t->origin_right)
    {
        t->state = TRAVEL_FAULT;
        return 0U;
    }

    dl = left_mm - t->origin_left;
    dr = right_mm - t->origin_right;
    skew = dl > dr ? (dl - dr) : (dr - dl);
    mm = (dl & dr) + ((dl ^ dr) >> 1); /* 无溢出求平均值 (dl + dr) / 2 */

    if((uint32_t)(now - t->start) >= c->timeout_ms ||
       mm < t->mm ||
       (uint32_t)(now - t->progress_at) >= c->stall_ms ||
       skew > c->max_skew_mm)
    {
        t->state = TRAVEL_FAULT;
        return 0U;
    }

    if(mm > t->mm)
    {
        t->progress_at = now;
        t->mm = mm;
    }
    if(mm >= c->target_mm)
    {
        t->state = TRAVEL_DONE;
        return 0U;
    }

    remaining = c->target_mm - mm;
    if(!c->slow_mm || remaining >= c->slow_mm) return c->cruise_mm_s;
    return (uint16_t)(c->approach_mm_s +
                      (uint64_t)remaining * (uint64_t)(c->cruise_mm_s - c->approach_mm_s) /
                      (uint64_t)c->slow_mm);
}
