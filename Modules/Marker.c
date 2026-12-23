#include "Marker.h"
#include <string.h>

void Marker_Init(Marker *m, uint32_t enter_ms, uint32_t leave_ms, uint32_t lock_ms)
{
    memset(m, 0, sizeof(*m));
    m->enter_ms = enter_ms;
    m->leave_ms = leave_ms;
    m->lock_ms = lock_ms;
}

uint8_t Marker_Update(Marker *m, uint32_t now, uint8_t hit, uint8_t clear)
{
    uint32_t confirm = m->armed ? m->enter_ms : m->leave_ms;
    if((hit && clear) || !(m->armed ? hit : clear))
    {
        m->pending = 0;
        return 0;
    }
    if(!m->pending) { m->since = now; m->pending = 1; }
    if(now - m->since < confirm) return 0;
    m->pending = 0;
    if(!m->armed)
    {
        if(!m->has_event || now - m->last_event >= m->lock_ms) m->armed = 1;
        else m->pending = 1;  /* Still clear. Keep measuring from the first frame. */
        return 0;
    }
    m->armed = 0;
    m->last_event = now;
    m->has_event = 1;
    if(m->count < UINT32_MAX) m->count++;
    return 1;
}
