#ifndef XC_SPEED_TRACK_H
#define XC_SPEED_TRACK_H
#include <stdint.h>

/* ============================================================================
 * 闭环定速循迹与定时间配速模块（SpeedTrack）
 * ----------------------------------------------------------------------------
 * 用途：将“七路灰度循迹偏差 error(-100..+100)”直接转换成“左右轮目标真实线速度
 *       left_mm_s / right_mm_s”，再交给左右两路 WheelPI 做编码器速度闭环！
 *
 * 解决的问题：
 *   - 电池电量下降、地面摩擦变化或载重增加时，依然能严格保持目标速度（如 0.50 m/s）循迹。
 *   - 内置 SpeedTrack_PaceSpeed()：已知剩余距离 remain_mm 和剩余规定时间 remain_ms，
 *     实时算出当前应该跑的目标车速，轻松实现“规定秒数准点跑完”。
 *
 * 纯 C99 独立模块，不依赖任何单片机头文件。
 * ============================================================================ */

typedef struct {
    float    steer_kp;      /* 循迹偏差转差速比例（每单位偏差对应的 mm/s 差速，如 3.2f） */
    float    steer_kd;      /* 偏差变化率阻尼（如 0.05f，抑制高速画龙） */
    uint16_t max_diff_mm_s; /* 最大左右差速幅度（mm/s，如 350） */
    uint16_t max_wheel_mm_s;/* 单侧车轮允许的最高目标速度（mm/s，如 1200） */
    uint8_t  curve_slow_pct;/* 满偏差（|error|=100）时的过弯自动降速比例（0..60%，如 25） */
    uint8_t  allow_reverse; /* 0=弯道内侧轮最低降到 0（不反转）；1=允许急弯内轮反转 */
} SpeedTrackConfig;

/* 推荐闭环定速循迹起调参数宏 */
#define SPEED_TRACK_CONFIG_DEFAULT \
    { /* steer_kp */ 3.2f, /* steer_kd */ 0.05f, /* max_diff_mm_s */ 350U, \
      /* max_wheel_mm_s */ 1200U, /* curve_slow_pct */ 25U, /* allow_reverse */ 0U }

typedef struct {
    SpeedTrackConfig config;
    int8_t           prev_error;
    uint8_t          has_prev;
} SpeedTrack;

/* 初始化闭环定速循迹模块 */
void SpeedTrack_Init(SpeedTrack *st, const SpeedTrackConfig *cfg);

/* 清零微分历史（重新发车、过交叉口或从丢线恢复时调用） */
void SpeedTrack_Reset(SpeedTrack *st);

/* 将灰度位置偏差 error(-100..+100，正值向左) 与期望巡航车速 target_mm_s 转换为左右轮目标速度 */
void SpeedTrack_Compute(SpeedTrack *st, int8_t error, uint16_t target_mm_s, uint32_t dt_ms,
                        int32_t *left_mm_s, int32_t *right_mm_s);

/* 准点配速助手：给定剩余路程 remain_mm 与剩余规定时间 remain_ms，
 * 返回当前应设定的目标线速度（自动限幅在 [min_mm_s, max_mm_s] 之间） */
uint16_t SpeedTrack_PaceSpeed(uint32_t remain_mm, uint32_t remain_ms,
                              uint16_t min_mm_s, uint16_t max_mm_s);

#endif
