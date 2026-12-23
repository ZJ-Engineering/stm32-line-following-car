#include "WitImu.h"
#include <string.h>

static int16_t WitImu_ReadS16(const uint8_t *p)
{
    int32_t v = (int32_t)p[0] + 256L * (int32_t)p[1];
    if(v >= 32768L) v -= 65536L;
    return (int16_t)v;
}

static void WitImu_WriteS16(uint8_t *p, int16_t val)
{
    uint16_t raw = (uint16_t)val;
    p[0] = (uint8_t)(raw & 0xFFU);
    p[1] = (uint8_t)((raw >> 8) & 0xFFU);
}

static int16_t WitImu_ScaleToS16(float value, float full_scale)
{
    float scaled = value * 32768.0f / full_scale;
    if(scaled > 32767.0f) return 32767;
    if(scaled < -32768.0f) return -32768;
    return (int16_t)(scaled >= 0.0f ? (int)(scaled + 0.5f) : (int)(scaled - 0.5f));
}

void WitImu_Init(WitImu *imu)
{
    memset(imu, 0, sizeof(*imu));
}

void WitImu_ResetYaw(WitImu *imu)
{
    if(!imu) return;
    imu->total_yaw_deg = 0.0f;
}

WitImuEvent WitImu_Push(WitImu *imu, uint32_t now, uint8_t byte)
{
    uint8_t i, sum = 0U, type;
    if(!imu) return WIT_EVT_NONE;

    /* 帧内相邻字节超过 30 ms 未到，清掉残包重新找 0x55 帧头 */
    if((uint32_t)(now - imu->byte_tick) > 30UL) imu->used = 0U;
    imu->byte_tick = now;

    if(!imu->used && byte != 0x55U) return WIT_EVT_NONE;
    if(imu->used == 1U && (byte < 0x50U || byte > 0x5FU))
    {
        /* 维特数据包类型在 0x50..0x5F 之间，否则视为噪声字节 */
        imu->used = (uint8_t)(byte == 0x55U);
        return WIT_EVT_NONE;
    }

    imu->buf[imu->used++] = byte;
    if(imu->used < WIT_IMU_FRAME_LEN) return WIT_EVT_NONE;

    for(i = 0U; i < 10U; i++) sum = (uint8_t)(sum + imu->buf[i]);
    if(sum != imu->buf[10])
    {
        /* 校验失败：在当前 11 字节中滑窗寻找下一个 0x55 帧头 */
        for(i = 1U; i < WIT_IMU_FRAME_LEN; i++)
        {
            if(imu->buf[i] == 0x55U) break;
        }
        imu->used = (uint8_t)(WIT_IMU_FRAME_LEN - i);
        if(imu->used) memmove(imu->buf, imu->buf + i, imu->used);
        return WIT_EVT_NONE;
    }

    type = imu->buf[1];
    imu->used = 0U;

    if(type == 0x52U)
    {
        /* 角速度帧：buf[6..7] 为 Z 轴角速度，满量程 ±2000 °/s */
        imu->gz_dps = (float)WitImu_ReadS16(&imu->buf[6]) * 2000.0f / 32768.0f;
        imu->gyro_tick = now;
        imu->has_gyro = 1U;
        return WIT_EVT_GYRO;
    }
    if(type == 0x53U)
    {
        /* 欧拉角帧：Roll / Pitch / Yaw，满量程 ±180° */
        float raw_yaw = (float)WitImu_ReadS16(&imu->buf[6]) * 180.0f / 32768.0f;
        imu->roll_deg  = (float)WitImu_ReadS16(&imu->buf[2]) * 180.0f / 32768.0f;
        imu->pitch_deg = (float)WitImu_ReadS16(&imu->buf[4]) * 180.0f / 32768.0f;
        imu->yaw_deg   = raw_yaw;
        if(imu->has_angle)
        {
            /* 跨 ±180° 边界自动展开为连续累计角（例如 +179° -> -179° 展开为 +2°） */
            float delta = raw_yaw - imu->prev_raw_yaw;
            if(delta > 180.0f) delta -= 360.0f;
            if(delta < -180.0f) delta += 360.0f;
            imu->total_yaw_deg += delta;
        }
        imu->prev_raw_yaw = raw_yaw;
        imu->angle_tick = now;
        imu->has_angle = 1U;
        return WIT_EVT_ANGLE;
    }
    return WIT_EVT_NONE;
}

uint8_t WitImu_Fresh(const WitImu *imu, uint32_t now, uint32_t stale_ms)
{
    return (uint8_t)(imu && imu->has_angle && (uint32_t)(now - imu->angle_tick) < stale_ms);
}

void WitImu_PackAngle(float roll_deg, float pitch_deg, float yaw_deg, uint8_t out[WIT_IMU_FRAME_LEN])
{
    uint8_t i, sum = 0U;
    if(!out) return;
    out[0] = 0x55U;
    out[1] = 0x53U;
    WitImu_WriteS16(&out[2], WitImu_ScaleToS16(roll_deg, 180.0f));
    WitImu_WriteS16(&out[4], WitImu_ScaleToS16(pitch_deg, 180.0f));
    WitImu_WriteS16(&out[6], WitImu_ScaleToS16(yaw_deg, 180.0f));
    out[8] = 0U;
    out[9] = 0U;
    for(i = 0U; i < 10U; i++) sum = (uint8_t)(sum + out[i]);
    out[10] = sum;
}

void WitImu_PackGyro(float wx_dps, float wy_dps, float wz_dps, uint8_t out[WIT_IMU_FRAME_LEN])
{
    uint8_t i, sum = 0U;
    if(!out) return;
    out[0] = 0x55U;
    out[1] = 0x52U;
    WitImu_WriteS16(&out[2], WitImu_ScaleToS16(wx_dps, 2000.0f));
    WitImu_WriteS16(&out[4], WitImu_ScaleToS16(wy_dps, 2000.0f));
    WitImu_WriteS16(&out[6], WitImu_ScaleToS16(wz_dps, 2000.0f));
    out[8] = 0U;
    out[9] = 0U;
    for(i = 0U; i < 10U; i++) sum = (uint8_t)(sum + out[i]);
    out[10] = sum;
}
