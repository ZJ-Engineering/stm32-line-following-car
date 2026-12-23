#include "Odom.h"
#include <string.h>

uint8_t Odom_Init(Odom *o, uint32_t now, uint32_t count, uint32_t ppm,
                  uint32_t window_ms, uint32_t max_gap_ms, uint32_t max_mm_s)
{
    memset(o, 0, sizeof(*o));
    if(!ppm || ppm > 1000000U || !window_ms || window_ms > max_gap_ms ||
       max_gap_ms > 10000U || !max_mm_s || max_mm_s > 100000U) return 0U;
    o->tick = now;
    o->count = count;
    o->scount = (int32_t)count;
    o->ppm = ppm;
    o->window_ms = window_ms;
    o->max_gap_ms = max_gap_ms;
    o->max_mm_s = max_mm_s;
    o->valid = 1U;
    return 1U;
}

uint8_t Odom_InitSigned(Odom *o, uint32_t now, int32_t count, uint32_t ppm,
                        uint32_t window_ms, uint32_t max_gap_ms, uint32_t max_mm_s)
{
    uint8_t ok = Odom_Init(o, now, (uint32_t)count, ppm, window_ms, max_gap_ms, max_mm_s);
    if(ok) o->scount = count;
    return ok;
}

void Odom_ResetDistance(Odom *o)
{
    if(!o) return;
    o->mm = 0U;
    o->signed_mm = 0;
    o->remainder = 0U;
    o->sremainder = 0;
}

static OdomResult Odom_ApplyDelta(Odom *o, uint32_t now, uint32_t dt, int64_t delta_pulses)
{
    uint64_t abs_pulses = (uint64_t)(delta_pulses < 0 ? -delta_pulses : delta_pulses);
    uint64_t denominator = (uint64_t)o->ppm * (uint64_t)dt;
    uint64_t speed = (abs_pulses * 1000000ULL + denominator / 2ULL) / denominator;
    uint64_t abs_units = abs_pulses * 1000ULL + (uint64_t)o->remainder;
    uint64_t abs_dist = abs_units / (uint64_t)o->ppm;
    int64_t  sunits = delta_pulses * 1000LL + (int64_t)o->sremainder;
    int64_t  sdist = sunits / (int64_t)o->ppm;

    if(speed > (uint64_t)o->max_mm_s || abs_dist > (uint64_t)(UINT32_MAX - o->mm))
    {
        o->valid = 0U;
        o->mm_s = 0U;
        o->signed_mm_s = 0;
        return ODOM_ERROR;
    }

    o->mm_s = (uint32_t)speed;
    o->signed_mm_s = delta_pulses < 0 ? -(int32_t)speed : (int32_t)speed;
    o->mm += (uint32_t)abs_dist;
    o->remainder = (uint32_t)(abs_units % (uint64_t)o->ppm);
    o->signed_mm += (int32_t)sdist;
    o->sremainder = (int32_t)(sunits % (int64_t)o->ppm);
    o->tick = now;
    return ODOM_FRESH;
}

OdomResult Odom_Update(Odom *o, uint32_t now, uint32_t count)
{
    uint32_t dt = now - o->tick;
    uint32_t pulses = count - o->count;
    OdomResult res;
    if(!o->valid || dt > o->max_gap_ms)
    {
        o->valid = 0U;
        o->mm_s = 0U;
        o->signed_mm_s = 0;
        return ODOM_ERROR;
    }
    if(dt < o->window_ms) return ODOM_WAIT;
    res = Odom_ApplyDelta(o, now, dt, (int64_t)pulses);
    if(res == ODOM_FRESH)
    {
        o->count = count;
        o->scount = (int32_t)count;
    }
    return res;
}

OdomResult Odom_UpdateSigned(Odom *o, uint32_t now, int32_t count)
{
    uint32_t dt = now - o->tick;
    int32_t  delta = (int32_t)((uint32_t)count - (uint32_t)o->scount);
    OdomResult res;
    if(!o->valid || dt > o->max_gap_ms)
    {
        o->valid = 0U;
        o->mm_s = 0U;
        o->signed_mm_s = 0;
        return ODOM_ERROR;
    }
    if(dt < o->window_ms) return ODOM_WAIT;
    res = Odom_ApplyDelta(o, now, dt, (int64_t)delta);
    if(res == ODOM_FRESH)
    {
        o->scount = count;
        o->count = (uint32_t)count;
    }
    return res;
}

OdomResult Odom_UpdateWithDir(Odom *o, uint32_t now, uint32_t count, int8_t dir)
{
    uint32_t dt = now - o->tick;
    uint32_t pulses = count - o->count;
    int64_t  delta = dir < 0 ? -(int64_t)pulses : (int64_t)pulses;
    OdomResult res;
    if(!o->valid || dt > o->max_gap_ms)
    {
        o->valid = 0U;
        o->mm_s = 0U;
        o->signed_mm_s = 0;
        return ODOM_ERROR;
    }
    if(dt < o->window_ms) return ODOM_WAIT;
    res = Odom_ApplyDelta(o, now, dt, delta);
    if(res == ODOM_FRESH)
    {
        o->count = count;
        o->scount += (int32_t)delta;
    }
    return res;
}
