#include "Steps.h"

void Steps_Start(Steps *s, const Step *table, uint16_t count, uint32_t now)
{
    uint16_t i;
    s->table = table;
    s->count = count;
    s->index = 0;
    s->since = now;
    s->entered = 0;
    s->state = STEPS_ABORTED;
    if(!table || !count) return;
    for(i = 0; i < count; i++) if(!table[i].duration_ms) return;
    s->state = STEPS_RUNNING;
    s->entered = 1;
}

const Step *Steps_Current(const Steps *s)
{
    return s->state == STEPS_RUNNING ? &s->table[s->index] : 0;
}

StepsState Steps_Update(Steps *s, uint32_t now, uint8_t completed, uint8_t abort_run)
{
    const Step *step = Steps_Current(s);
    s->entered = 0;
    if(!step) return s->state;
    if(abort_run) return s->state = STEPS_ABORTED;
    if(now - s->since >= step->duration_ms)
    {
        if(step->wait_event) return s->state = STEPS_TIMEOUT;
    }
    else if(!step->wait_event || !completed) return STEPS_RUNNING;
    s->index++;
    if(s->index == s->count) return s->state = STEPS_DONE;
    s->entered = 1;
    s->since = now;
    return STEPS_RUNNING;
}
