#ifndef XC_RANGE_GATE_H
#define XC_RANGE_GATE_H
#include <stdint.h>

/* ============================================================================
 * 测距限速与跟车停车模块（RangeGate，支持三点中值滤波与严格连续近距双规则）
 * ----------------------------------------------------------------------------
 * 一、两种近距停车防误触发规则（按赛道需求二选一，实车刹车距离须另行标定）：
 *   1. 三点中值滤波（median3 = 1, stop_confirm = 1，默认推荐）：
 *      窗口填满后，按最近 3 条有效距离取中位数（等价于最近 3 条有效读数中至少 2 条
 *      <= stop_mm 即触发停车，可滤除“远-近-远”单帧尖刺）。
 *      延迟说明：从干净远距窗口进入连续近距时，第 1 帧近距不停车、第 2 帧近距立即停，
 *      停车最多多延迟 1 个测距周期（如 URM09 60 ms 采样周期下最多延迟 60 ms）。
 *   2. 严格连续 N 帧近距（median3 = 0, stop_confirm = 2）：
 *      必须严格连续 2 帧有效读数 <= stop_mm 才停车；若中间夹 1 帧远距（“近-远-近”）
 *      会清零近距计数，不触发停车。
 *
 * 二、无效样本、超时与恢复规则：
 *   - 避障模式（RANGE_MODE_AVOID）：超出 max_mm 或 URM09 空旷无回波（SampleOpenAir）
 *     视为前方畅通全速；单次总线/无效帧在 <= max_bad_frames 内容错，超出则故障停。
 *   - 跟车模式（RANGE_MODE_FOLLOW）：超出 max_mm 或无回波按无效帧计，连续超限或超过
 *     stale_ms 未更新则置 fault=1 停机。
 *   - 恢复规则：auto_recover=1 时，故障后收到新的有效读数会自动解除 fault，但保持
 *     blocked=1，需连续 confirm 帧高于 release_mm 才允许重新起步。
 *
 * 三、驱动仲裁保护范围（RangeGate_Apply）：
 *   - 凡具有前向运动分量（left + right > 0）的动作——包括直行、弯道差速、单侧前转
 *     (0, +60) 及带前向分量的差速转弯 (-10, +60)——一律受前方测距限速/急停保护。
 *   - 纯原地旋转（left + right == 0，如 -50/+50）与倒车（left + right < 0）允许脱困。
 * ============================================================================ */

typedef enum {
    RANGE_MODE_FOLLOW = 0,  /* 跟车模式：丢目标/超 max_mm 视为丢失前车并停车 */
    RANGE_MODE_AVOID  = 1   /* 避障模式：超 max_mm 或无回波视为前方空旷全速通行 */
} RangeMode;

typedef struct {
    uint16_t stop_mm;        /* 刹车距离（mm）：<= 此值触发近距停车（如 180） */
    uint16_t release_mm;     /* 解除刹车距离（mm，必须 > stop_mm，形成迟滞防抖，如 240） */
    uint16_t full_mm;        /* 满速距离（mm，>= release_mm）：>= 此值允许全速（如 500） */
    uint16_t max_mm;         /* 最大有效追踪距离（mm，>= full_mm，如 1500） */
    uint32_t stale_ms;       /* 数据超时上限（ms）：超过此时间无新数据则保护停车（如 250） */
    uint8_t  confirm;        /* 解除刹车需连续确认的新帧次数（如 2） */
    uint8_t  mode;           /* 工作模式：RANGE_MODE_AVOID 或 RANGE_MODE_FOLLOW */
    uint8_t  max_bad_frames; /* 允许连续无效帧容错次数（0 表示首帧无效即报错，建议 3） */
    uint8_t  auto_recover;   /* 1=后续恢复有效数据时自动解除故障；0=永久锁停需重新 Init */
    uint8_t  median3;        /* 1=开启 3 点中值滤波（滤单帧尖刺）；0=关闭 */
    uint8_t  stop_confirm;   /* 严格连续近距确认帧数（0 或 1=即时按当前/中值停；2=须连续2帧近距） */
} RangeConfig;

/* 推荐默认配置宏：默认开启 3 点中值滤波（median3=1, stop_confirm=1） */
#define RANGE_CONFIG_AVOID_DEFAULT \
    { /* stop_mm */ 180U, /* release_mm */ 240U, /* full_mm */ 500U, /* max_mm */ 1500U, \
      /* stale_ms */ 250UL, /* confirm */ 2U, /* mode */ RANGE_MODE_AVOID, \
      /* max_bad_frames */ 3U, /* auto_recover */ 1U, /* median3 */ 1U, /* stop_confirm */ 1U }

#define RANGE_CONFIG_FOLLOW_DEFAULT \
    { /* stop_mm */ 180U, /* release_mm */ 240U, /* full_mm */ 500U, /* max_mm */ 1500U, \
      /* stale_ms */ 250UL, /* confirm */ 2U, /* mode */ RANGE_MODE_FOLLOW, \
      /* max_bad_frames */ 3U, /* auto_recover */ 1U, /* median3 */ 1U, /* stop_confirm */ 1U }

typedef struct {
    RangeConfig config;
    uint32_t tick;       /* 最近一次有效数据时间戳（ms） */
    uint16_t mm;         /* 滤波后的当前有效距离（mm） */
    uint16_t hist[3];    /* 3 点中值滤波滑窗 */
    uint8_t  hist_count; /* 已填满的滑窗帧数（0..3） */
    uint8_t  hist_idx;   /* 滑窗写入游标（0..2） */
    uint8_t  seen;       /* 是否已收到过至少一次有效数据 */
    uint8_t  clear_count;/* 连续高于 release_mm 的确认计数 */
    uint8_t  stop_count; /* 连续 <= stop_mm 的确认计数（配合 stop_confirm 使用） */
    uint8_t  bad_count;  /* 连续无效采样计数 */
    uint8_t  blocked;    /* 1=当前因过近或未确认而处于限停状态 */
    uint8_t  fault;      /* 1=发生超时/配置错误/连续无效故障 */
    uint8_t  cfg_invalid;/* 1=初始化配置非法（不可自动恢复） */
} RangeGate;

/* 初始化测距限速模块 */
void RangeGate_Init(RangeGate *r, const RangeConfig *cfg);

/* 提交一次新测距数据 */
void RangeGate_Sample(RangeGate *r, uint32_t now, uint16_t mm, uint8_t valid);

/* 避障模式专用快捷接口：当超声波返回 URM09_OUT_OF_RANGE（前方空旷无障碍）时调用 */
void RangeGate_SampleOpenAir(RangeGate *r, uint32_t now);

/* 手动清除可恢复的传感器故障标志（配置非法故障不可清除） */
void RangeGate_ClearFault(RangeGate *r);

/* 每个控制周期调用：传入期望前进占空比 requested(0..100)，返回限速后的允许占空比 */
uint8_t RangeGate_Limit(RangeGate *r, uint32_t now, uint8_t requested);

/* 推荐驱动仲裁接口：对一切带前向运动分量（*left + *right > 0）的输出做避障限速或双轮急停；
 * 纯原地旋转（*left + *right == 0）与倒车（*left + *right < 0）保持原输出允许脱困。 */
void RangeGate_Apply(RangeGate *r, uint32_t now, int8_t *left, int8_t *right);

#endif
