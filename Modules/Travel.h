#ifndef XC_TRAVEL_H
#define XC_TRAVEL_H
#include <stdint.h>

/* ============================================================================
 * 定距减速与精准停车模块（Travel）
 * ----------------------------------------------------------------------------
 * 用途：走精确距离（如前进 1000 mm 后在停车区停稳），末尾 slow_mm 区间线性减速，
 *       减少惯性冲过头。同时监控左右轮差（防单轮打滑/掉线）、卡死停滞与超时。
 *
 * 连续多段定距说明：
 *   - 每次调用 Travel_StartFrom(t, cfg, now, enc[0].mm, enc[1].mm) 会自动记录本段起点，
 *     无需清零 Odom，连续跑第 2 段、第 3 段定距也能精准计数！
 *   - 若仍使用旧接口 Travel_Start(t, cfg, now)，传入的 left_mm / right_mm 应从 0 开始，
 *     或者在调用前先 Odom_ResetDistance()。
 * ============================================================================ */

typedef struct {
    uint32_t target_mm;      /* 本段目标行驶距离（mm，如 1000 表示走 1 米） */
    uint32_t slow_mm;        /* 距离终点多远开始减速（mm，如 250；越大刹车越柔） */
    uint32_t max_skew_mm;    /* 左右轮本段累计最大允许差值（mm，超出判打滑/掉线，如 120） */
    uint32_t timeout_ms;     /* 本段总超时上限（ms，如 8000） */
    uint32_t stall_ms;       /* 里程停滞多久判卡死（ms，如 600） */
    uint16_t cruise_mm_s;    /* 正常巡航目标速度（mm/s，如 450 = 0.45 m/s） */
    uint16_t approach_mm_s;  /* 临近终点的最低爬行速度（mm/s，如 150；太低会停在终点前） */
} TravelConfig;

/* 推荐默认定距参数宏（走 1 米，最后 25 cm 缓停） */
#define TRAVEL_CONFIG_DEFAULT \
    { /* target_mm */ 1000UL, /* slow_mm */ 250UL, /* max_skew_mm */ 120UL, \
      /* timeout_ms */ 8000UL, /* stall_ms */ 600UL, \
      /* cruise_mm_s */ 450U, /* approach_mm_s */ 150U }

typedef enum {
    TRAVEL_IDLE = 0,
    TRAVEL_RUN,
    TRAVEL_DONE,
    TRAVEL_FAULT
} TravelState;

typedef struct {
    TravelConfig config;
    uint32_t     start;
    uint32_t     progress_at;
    uint32_t     mm;           /* 本段已行驶相对里程（mm） */
    uint32_t     origin_left;  /* 本段起点左轮里程基准（mm） */
    uint32_t     origin_right; /* 本段起点右轮里程基准（mm） */
    TravelState  state;
} Travel;

/* 启动一段定距（以 0 为里程起点，兼容旧调用） */
void Travel_Start(Travel *t, const TravelConfig *cfg, uint32_t now);

/* 推荐：从当前 Odom 累计里程启动新一段定距，自动扣减起点偏移，支持连续多段 */
void Travel_StartFrom(Travel *t, const TravelConfig *cfg, uint32_t now,
                      uint32_t current_left_mm, uint32_t current_right_mm);

/* 每周期更新，返回当前应给轮速环的目标速度（mm/s）；返回 0 表示到达或故障，必须立即刹车 */
uint16_t Travel_Update(Travel *t, uint32_t now, uint32_t left_mm, uint32_t right_mm,
                       uint8_t valid);

#endif
