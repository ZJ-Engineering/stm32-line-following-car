#ifndef XC_MARKER_H
#define XC_MARKER_H
#include <stdint.h>

/* 地标事件。连续命中只报一次，开机必须先离开起点。
 * hit=看见标记，clear=已回到正常路段。两者全 0 表示暂时不可信。
 * 断线不能用作 clear。每帧调用，返回 1 仅持续一次调用。 */
typedef struct {
    uint32_t enter_ms, leave_ms, lock_ms;
    uint32_t since, last_event, count;
    uint8_t armed, pending, has_event;
} Marker;
void Marker_Init(Marker *m, uint32_t enter_ms, uint32_t leave_ms, uint32_t lock_ms);
uint8_t Marker_Update(Marker *m, uint32_t now, uint8_t hit, uint8_t clear);
#endif
