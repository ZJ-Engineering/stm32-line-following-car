#include "SwitchIn.h"
#include <string.h>

void SwitchIn_Init(SwitchIn *sw, uint32_t active_ms, uint32_t release_ms,
                   uint8_t init_raw, uint32_t now)
{
    uint8_t state = (uint8_t)(init_raw != 0U);
    memset(sw, 0, sizeof(*sw));
    sw->active_ms = active_ms;
    sw->release_ms = release_ms;
    sw->candidate = state;
    sw->active = state;
    sw->changed_at = now;
    sw->stable_at = now;
}

SwitchEvent SwitchIn_Update(SwitchIn *sw, uint32_t now, uint8_t raw)
{
    uint8_t norm = (uint8_t)(raw != 0U);
    uint32_t need;
    if(!sw) return SWITCH_EVT_NONE;

    if(norm != sw->candidate)
    {
        sw->candidate = norm;
        sw->changed_at = now;
    }

    if(sw->candidate != sw->active)
    {
        need = sw->candidate ? sw->active_ms : sw->release_ms;
        if((uint32_t)(now - sw->changed_at) >= need)
        {
            sw->active = sw->candidate;
            sw->stable_at = now;
            return sw->active ? SWITCH_EVT_ACTIVATED : SWITCH_EVT_RELEASED;
        }
    }
    return SWITCH_EVT_NONE;
}

uint32_t SwitchIn_HoldMs(const SwitchIn *sw, uint32_t now)
{
    return sw ? (uint32_t)(now - sw->stable_at) : 0UL;
}
