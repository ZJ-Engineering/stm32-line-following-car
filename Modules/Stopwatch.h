#ifndef XC_STOPWATCH_H
#define XC_STOPWATCH_H
#include <stdint.h>
/* 单次运行小于 2^32 ms。Start 清零，Pause 定格，Resume 续计。 */
typedef struct {
    uint32_t since, saved_ms, last_lap_ms;
    uint8_t running;
} Stopwatch;
void Stopwatch_Start(Stopwatch *w, uint32_t now);
void Stopwatch_Pause(Stopwatch *w, uint32_t now);
void Stopwatch_Resume(Stopwatch *w, uint32_t now);
uint32_t Stopwatch_Read(const Stopwatch *w, uint32_t now);
uint32_t Stopwatch_Lap(Stopwatch *w, uint32_t now);
#endif
