#include "Stopwatch.h"

void Stopwatch_Start(Stopwatch *w, uint32_t now)
{
    w->saved_ms = w->last_lap_ms = 0;
    w->since = now;
    w->running = 1;
}
uint32_t Stopwatch_Read(const Stopwatch *w, uint32_t now)
{
    return w->saved_ms + (w->running ? now - w->since : 0U);
}
void Stopwatch_Pause(Stopwatch *w, uint32_t now)
{
    w->saved_ms = Stopwatch_Read(w, now);
    w->running = 0;
}
void Stopwatch_Resume(Stopwatch *w, uint32_t now)
{
    if(!w->running) { w->since = now; w->running = 1; }
}
uint32_t Stopwatch_Lap(Stopwatch *w, uint32_t now)
{
    uint32_t total = Stopwatch_Read(w, now), lap = total - w->last_lap_ms;
    w->last_lap_ms = total;
    return lap;
}
