#ifndef XC_PULSE_H
#define XC_PULSE_H
#include <stdint.h>
/* 不阻塞的声光脉冲。Start 重新计时，count=0 取消。输出逻辑电平。 */
typedef struct {
    uint32_t start;
    uint16_t on_ms, off_ms, count;
} Pulse;
void Pulse_Start(Pulse *p, uint32_t now, uint16_t on_ms, uint16_t off_ms, uint16_t count);
uint8_t Pulse_Update(Pulse *p, uint32_t now);
#endif
