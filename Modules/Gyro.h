#ifndef XC_GYRO_H
#define XC_GYRO_H
#include <stdint.h>

/* ============================================================================
 * 陀螺仪 Z 轴调零与航向角积分模块（Gyro）
 * ----------------------------------------------------------------------------
 * 1. 上电静置自动测零偏（calibration_samples 帧，建议 100 帧 × 10 ms = 1 秒）。
 *    校准期间如果车被碰晃（|dps| > still_dps），会自动清零重测，保证零偏可靠。
 * 2. 同时提供两种航向输出，按需选用：
 *    - yaw_deg       : 折返角，范围 [-180, +180) 度，适合看当前绝对朝向；
 *    - total_yaw_deg : 连续累计角（不折返，可转 360°、720°），适合 180° 掉头、
 *                      多圈环绕及相对转角控制，彻底避免 ±180° 跳变抽搐！
 *    - last_dps      : 已扣零偏的实时角速度（°/s），可直接喂给 Heading 做 D 阻尼。
 * 3. 向左转为正（逆时针 +，顺时针 -）。若装反，在传入 dps 前加负号即可。
 * ============================================================================ */

typedef enum {
    GYRO_IDLE = 0,
    GYRO_CALIBRATING,
    GYRO_READY,
    GYRO_FAULT
} GyroState;

typedef struct {
    uint32_t  tick;
    uint32_t  max_dt_ms;      /* 最大允许采样间隔（ms），超期报 GYRO_FAULT */
    uint16_t  required;       /* 静止校准所需样本数（如 100） */
    uint16_t  samples;        /* 已采集样本数 */
    float     still_dps;      /* 判定“静止”的最大角速度阈值（°/s，如 3.0f） */
    float     bias_dps;       /* 测得的零偏（°/s） */
    float     previous_dps;   /* 上一帧去零偏角速度，用于梯形积分 */
    float     last_dps;       /* 当前帧去零偏角速度（°/s），可供 PD 阻尼使用 */
    float     yaw_deg;        /* 折返航向角 [-180, +180) 度 */
    float     total_yaw_deg;  /* 连续累计航向角（度，不折返） */
    GyroState state;
} Gyro;

/* 初始化并进入静止校准状态
 * 推荐参数：calibration_samples = 100, still_dps = 3.0f, max_dt_ms = 50 */
void Gyro_Init(Gyro *g, uint16_t calibration_samples, float still_dps, uint32_t max_dt_ms);

/* 每周期（建议 10 ms）喂入 Z 轴角速度 dps（单位 °/s）与有效标志 valid */
GyroState Gyro_Update(Gyro *g, uint32_t now, float dps, uint8_t valid);

/* 发车前或过点后将当前朝向清零为 0°（保留已测好的零偏 bias_dps，无需重新静置校准） */
void Gyro_ResetYaw(Gyro *g);

#endif
