#ifndef XC_WIT_IMU_H
#define XC_WIT_IMU_H
#include <stdint.h>

/* ============================================================================
 * 维特智能串口陀螺仪解帧模块（WitImu：JY61 / JY61P / WT61 / JY901 / HWT101）
 * ----------------------------------------------------------------------------
 * 协议说明（维特标准 11 字节二进制帧，常见默认波特率 9600 或 115200）：
 *   [0]    0x55  帧头
 *   [1]    0x52  角速度帧（解析出 Z 轴角速度 gz_dps，量程 ±2000 °/s）
 *          0x53  欧拉角帧（解析出 roll_deg / pitch_deg / yaw_deg，量程 ±180°）
 *   [2..9] 4 组 int16 小端数据（低字节在前）
 *   [10]   sum   前 10 字节累加和的低 8 位
 *
 * 与现有模块的无缝对接：
 *   - imu.total_yaw_deg : 跨 ±180° 自动展开的连续累计航向角（度，发车前可 WitImu_ResetYaw 归零），
 *                         可直接传给 Heading_StartRelative / Heading_UpdatePD / GyroCruise_Update！
 *   - imu.gz_dps        : Z 轴实时角速度（°/s），直接传给 Heading_UpdatePD 做微分阻尼！
 *   - WitImu_Fresh()    : 判定航向数据是否新鲜有效，断线或掉电时自动保护停车。
 * ============================================================================ */

#define WIT_IMU_FRAME_LEN 11U

typedef enum {
    WIT_EVT_NONE  = 0, /* 尚未凑齐完整有效帧，或收到其他无关帧类型 */
    WIT_EVT_GYRO  = 1, /* 刚解析到一帧有效角速度（0x52） */
    WIT_EVT_ANGLE = 2  /* 刚解析到一帧有效欧拉角（0x53） */
} WitImuEvent;

typedef struct {
    uint8_t  buf[WIT_IMU_FRAME_LEN];
    uint8_t  used;
    uint32_t byte_tick;      /* 最近一字节到达时间戳（用于半包超时复位） */
    uint32_t angle_tick;     /* 最近一次成功收到欧拉角帧的时间戳（ms） */
    uint32_t gyro_tick;      /* 最近一次成功收到角速度帧的时间戳（ms） */
    uint8_t  has_angle;      /* 是否已收到过至少一帧有效欧拉角 */
    uint8_t  has_gyro;       /* 是否已收到过至少一帧有效角速度 */

    float    roll_deg;       /* 横滚角 [-180, +180) 度 */
    float    pitch_deg;      /* 俯仰角 [-180, +180) 度（坡道/跷跷板题可直接用） */
    float    yaw_deg;        /* 原始折返偏航角 [-180, +180) 度 */
    float    prev_raw_yaw;   /* 上一帧原始偏航角，用于跨 ±180° 连续展开 */
    float    total_yaw_deg;  /* 连续不折返相对航向角（度，软件可一键归零） */
    float    gz_dps;         /* Z 轴角速度（°/s，逆时针/左转为正） */
} WitImu;

/* 初始化维特陀螺仪解帧器 */
void WitImu_Init(WitImu *imu);

/* 软件清零相对航向角 total_yaw_deg = 0（通用所有维特型号，发车前调用一次即可） */
void WitImu_ResetYaw(WitImu *imu);

/* 逐字节喂入串口收到的字节及其毫秒时间戳；解析到角速度或欧拉角帧时返回对应事件 */
WitImuEvent WitImu_Push(WitImu *imu, uint32_t now, uint8_t byte);

/* 判断航向角是否在线且在 stale_ms 毫秒内持续更新（建议 stale_ms = 100..200） */
uint8_t WitImu_Fresh(const WitImu *imu, uint32_t now, uint32_t stale_ms);

/* 辅助打包函数（用于测试或模拟器）：将角度/角速度打包成标准 11 字节维特帧 */
void WitImu_PackAngle(float roll_deg, float pitch_deg, float yaw_deg, uint8_t out[WIT_IMU_FRAME_LEN]);
void WitImu_PackGyro(float wx_dps, float wy_dps, float wz_dps, uint8_t out[WIT_IMU_FRAME_LEN]);

#endif
