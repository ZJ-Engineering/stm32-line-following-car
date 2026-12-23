#include "SerialLink.h"
#include <string.h>

void SerialLink_Init(SerialLink *link)
{
    memset(link, 0, sizeof(*link));
}

void SerialLink_Pack(uint8_t cmd, int16_t arg, uint8_t out[SERIALLINK_FRAME_LEN])
{
    uint16_t raw = (uint16_t)arg;
    uint8_t i, chk = 0U;
    if(!out) return;
    out[0] = 0xAAU;
    out[1] = 0x55U;
    out[2] = cmd;
    out[3] = (uint8_t)(raw & 0xFFU);
    out[4] = (uint8_t)((raw >> 8) & 0xFFU);
    for(i = 0U; i < 5U; i++) chk ^= out[i];
    out[5] = chk;
}

uint8_t SerialLink_Push(SerialLink *link, uint32_t now, uint8_t byte)
{
    uint8_t i, chk = 0U;
    int32_t val;
    if(!link) return 0U;

    /* 相邻字节间隔超过 30 ms，清掉半截残包 */
    if((uint32_t)(now - link->byte_tick) > 30U) link->used = 0U;
    link->byte_tick = now;

    if(!link->used && byte != 0xAAU) return 0U;
    if(link->used == 1U && byte != 0x55U)
    {
        link->used = (uint8_t)(byte == 0xAAU);
        return 0U;
    }

    link->buf[link->used++] = byte;
    if(link->used < SERIALLINK_FRAME_LEN) return 0U;

    for(i = 0U; i < 5U; i++) chk ^= link->buf[i];
    if(chk != link->buf[5])
    {
        /* 校验失败，在缓冲区内滑窗寻找下一个 AA 55 帧头 */
        for(i = 1U; i < SERIALLINK_FRAME_LEN; i++)
        {
            if(link->buf[i] == 0xAAU &&
               (i == SERIALLINK_FRAME_LEN - 1U || link->buf[i + 1U] == 0x55U))
            {
                break;
            }
        }
        link->used = (uint8_t)(SERIALLINK_FRAME_LEN - i);
        if(link->used) memmove(link->buf, link->buf + i, link->used);
        return 0U;
    }

    link->used = 0U;
    link->cmd = link->buf[2];
    val = (int32_t)link->buf[3] + 256L * (int32_t)link->buf[4];
    if(val >= 32768L) val -= 65536L;
    link->arg = (int16_t)val;
    link->tick = now;
    link->seen = 1U;
    return 1U;
}

uint8_t SerialLink_Fresh(const SerialLink *link, uint32_t now, uint32_t stale_ms)
{
    return (uint8_t)(link && link->seen && (uint32_t)(now - link->tick) < stale_ms);
}
