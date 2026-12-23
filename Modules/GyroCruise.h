#ifndef XC_GYRO_CRUISE_H
#define XC_GYRO_CRUISE_H
#include <stdint.h>
#include "Heading.h"
#include "Drive.h"

/* ============================================================================
 * 陀螺仪无轨直行与踩线捕线模块（GyroCruise）
 * ----------------------------------------------------------------------------
 * 用途：在没有黑线的空白路段，按目标航向角锁直行（PD 抗偏航），并在以下条件之一
 *       满足时安全结束，方便上层无缝切回循迹或进入下一步动作：
 *   1. 灰度探头连续 confirm_ms 毫秒检测到黑线（且已走过最小屏蔽时间 min_run_ms）
 *      -> 返回 CRUISE_HIT_LINE，上层立即切回 Tracker 循迹！
 *   2. 走满设定目标里程 target_mm（当 target_mm > 0 且传入实测里程时）
 *      -> 返回 CRUISE_REACHED_DIST。
 *   3. 超过超时上限 timeout_ms 或陀螺仪故障 -> 刹车并锁定 CRUISE_TIMEOUT / CRUISE_FAULT。
 *
 * 依赖：Heading.h、Drive.h（全为纯 C99，不依赖具体单片机）。
 * ============================================================================ */

typedef struct {
    uint8_t  base_pwm;     /* 无轨直行基础占空比（1..100，如 45） */
    uint8_t  max_pwm;      /* 左右轮最大允许占空比上限（1..100，如 80） */
    uint8_t  max_steer;    /* 最大航向纠偏量限幅（PWM%，如 30；过大容易蛇形） */
    float    kp;           /* 航向偏角比例增益（每度偏差修正 PWM，如 1.2f） */
    float    kd;           /* 角速度微分阻尼（如 0.08f，抑制直线摆头） */
    uint32_t min_run_ms;   /* 起步后屏蔽踩线检测的最短时间（ms，防止刚离旧线就误触发，如 250） */
    uint32_t confirm_ms;   /* 连续检测到黑线多久算真正踩上线（ms，如 20） */
    uint32_t timeout_ms;   /* 最大直行超时时间（ms，防盲走冲出场地，如 5000） */
    uint32_t target_mm;    /* 可选里程上限（mm）：0=不按里程结束；>0=走到该里程即停止 */
} GyroCruiseConfig;

/* 推荐无轨直行起调参数宏 */
#define GYRO_CRUISE_CONFIG_DEFAULT \
    { /* base_pwm */ 45U, /* max_pwm */ 80U, /* max_steer */ 30U, \
      /* kp */ 1.2f, /* kd */ 0.08f, \
      /* min_run_ms */ 250UL, /* confirm_ms */ 20UL, /* timeout_ms */ 5000UL, \
      /* target_mm */ 0UL }

typedef enum {
    CRUISE_IDLE = 0,
    CRUISE_RUNNING,
    CRUISE_HIT_LINE,     /* 已稳定踩到黑线，上层可直接切回循迹 */
    CRUISE_REACHED_DIST, /* 已走满设定里程 target_mm */
    CRUISE_TIMEOUT,      /* 超时保护停车 */
    CRUISE_FAULT         /* 陀螺仪无效或配置非法 */
} GyroCruiseState;

typedef struct {
    GyroCruiseConfig config;
    float            target_yaw;
    uint32_t         start_tick;
    uint32_t         line_since;
    uint32_t         origin_mm;
    uint8_t          line_pending;
    GyroCruiseState  state;
} GyroCruise;

/* 启动一段无轨直行：
 * target_yaw_deg : 目标航向角（建议用 Gyro.total_yaw_deg 或发车角 0.0f）
 * current_mm     : 当前累计里程（无编码器时传 0 即可，并将 cfg.target_mm 设为 0） */
void GyroCruise_Start(GyroCruise *c, const GyroCruiseConfig *cfg,
                      float target_yaw_deg, uint32_t current_mm, uint32_t now);

/* 每 10 ms 控制周期调用：
 * current_yaw_deg : 当前航向角（与 Start 同坐标系，推荐 Gyro.total_yaw_deg）
 * gyro_dps        : 当前去零偏角速度（Gyro.last_dps，°/s）
 * gyro_valid      : 1=陀螺仪正常（gyro.state == GYRO_READY），0=故障立即停车
 * line_detected   : 1=任意灰度探头踩到黑线（如 bits != 0），不需要踩线结束则传 0
 * current_mm      : 当前累计里程（无编码器传 0）
 * out             : 输出左右轮 PWM 占空比（结束或故障时自动清零） */
GyroCruiseState GyroCruise_Update(GyroCruise *c, uint32_t now,
                                  float current_yaw_deg, float gyro_dps, uint8_t gyro_valid,
                                  uint8_t line_detected, uint32_t current_mm,
                                  Drive *out);

#endif
