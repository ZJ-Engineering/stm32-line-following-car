#include "Pulse.h"

void Pulse_Start(Pulse *p, uint32_t now, uint16_t on_ms, uint16_t off_ms, uint16_t count)
{
    uint32_t period = (uint32_t)on_ms + off_ms;
    p->start = now;
    p->on_ms = on_ms;
    p->off_ms = off_ms;
    p->count = (on_ms && count <= UINT32_MAX / period) ? count : 0;
}

uint8_t Pulse_Update(Pulse *p, uint32_t now)
{
    uint32_t elapsed = now - p->start, period = (uint32_t)p->on_ms + p->off_ms;
    if(!p->count) return 0;
    if(elapsed / period >= p->count) { p->count = 0; return 0; }
    return (uint8_t)(elapsed % period < p->on_ms);
}
