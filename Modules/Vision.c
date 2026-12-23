#include "Vision.h"
#include <string.h>

void Vision_Init(Vision *v)
{
    memset(v, 0, sizeof(*v));
}

void Vision_SetStrictSeq(Vision *v, uint8_t strict)
{
    if(v) v->strict_sequence = (uint8_t)(strict != 0U);
}

uint8_t Vision_Push(Vision *v, uint32_t now, uint8_t byte)
{
    uint8_t i, check = 0U;
    int32_t value;
    /* 单帧内相邻字节超过 30 ms 未到，判定为残包并重新同步帧头 */
    if((uint32_t)(now - v->byte_tick) > 30U) v->used = 0U;
    v->byte_tick = now;

    if(!v->used && byte != 0xA5U) return 0U;
    if(v->used == 1U && byte != 0x5AU)
    {
        v->used = (uint8_t)(byte == 0xA5U);
        return 0U;
    }

    v->data[v->used++] = byte;
    if(v->used < 8U) return 0U;

    for(i = 0U; i < 7U; i++) check ^= v->data[i];
    if(check != v->data[7] || v->data[6] > 100U)
    {
        /* 校验失败或质量超 100：在当前 8 字节窗口内滑窗寻找下一个 A5 5A 帧头 */
        for(i = 1U; i < 8U; i++)
        {
            if(v->data[i] == 0xA5U && (i == 7U || v->data[i + 1U] == 0x5AU)) break;
        }
        v->used = (uint8_t)(8U - i);
        if(v->used) memmove(v->data, v->data + i, v->used);
        return 0U;
    }

    v->used = 0U;
    if(v->strict_sequence && v->seen && v->sequence == v->data[2]) return 0U;

    v->sequence = v->data[2];
    v->id = v->data[3];
    value = (int32_t)v->data[4] + 256L * (int32_t)v->data[5];
    if(value >= 32768L) value -= 65536L;
    v->offset = (int16_t)value;
    v->quality = v->data[6];
    v->tick = now;
    v->seen = 1U;
    return 1U;
}

uint8_t Vision_Fresh(const Vision *v, uint32_t now, uint32_t stale_ms, uint8_t min_quality)
{
    return (uint8_t)(v->seen && v->id && v->quality >= min_quality &&
                     (uint32_t)(now - v->tick) < stale_ms);
}

void Vision_PackFrame(uint8_t seq, uint8_t id, int16_t offset, uint8_t quality, uint8_t out[8])
{
    uint16_t raw = (uint16_t)offset;
    uint8_t i, chk = 0U;
    if(!out) return;
    out[0] = 0xA5U;
    out[1] = 0x5AU;
    out[2] = seq;
    out[3] = id;
    out[4] = (uint8_t)(raw & 0xFFU);
    out[5] = (uint8_t)((raw >> 8) & 0xFFU);
    out[6] = quality > 100U ? 100U : quality;
    for(i = 0U; i < 7U; i++) chk ^= out[i];
    out[7] = chk;
}
