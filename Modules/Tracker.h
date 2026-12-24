#ifndef XC_TRACKER_H
#define XC_TRACKER_H
#include "Line7.h"
#include "PID.h"

typedef enum {
    TRACK_STOP_NONE = 0,
    TRACK_STOP_LOST,
    TRACK_STOP_LINE,
    TRACK_STOP_WIDE_TIMEOUT,
    TRACK_STOP_UNCERTAIN,
    TRACK_STOP_START_TIMEOUT
} TrackingStopReason;

// 循迹统计数据
typedef struct {
    uint32_t total_time;        // 总运行时间
    uint32_t straight_time;     // 直行时间
    uint32_t turn_count;        // 转弯次数
    uint32_t sharp_turn_count;  // 急转弯次数
    uint32_t crossroad_count;   // 十字路口次数
    uint32_t line_lost_count;   // 丢失线路次数
    uint32_t recovery_count;    // 连续确认的重新捕线次数
    uint32_t ambiguous_count;   // 无确定主干事件次数
    uint32_t max_control_interval_ms;
} TrackingStats;

/* Phases describe decisions, rather than claiming a geometric road element. */
typedef enum {
    TRACK_PHASE_WAIT_LINE = 0,
    TRACK_PHASE_FOLLOW,
    TRACK_PHASE_CROSS,
    TRACK_PHASE_BRANCH,
    TRACK_PHASE_GAP,
    TRACK_PHASE_SEARCH,
    TRACK_PHASE_REACQUIRE,
    TRACK_PHASE_RECOVER,
    TRACK_PHASE_AMBIGUOUS,
    TRACK_PHASE_STOPPED
} TrackingPhase;

typedef struct {
    TrackingPhase phase;
    uint8_t raw_pattern;
    uint8_t filtered_pattern;
    uint8_t selected_pattern;
    uint8_t confidence; /* Temporal agreement, not a probability of correctness. */
    uint32_t control_interval_ms;
    uint32_t phase_time_ms;
    int8_t left_pwm;
    int8_t right_pwm;
} TrackingDiagnostics;

/* 每台车使用自己的状态。调用方传入递增的 uint32_t 毫秒值，允许回绕。 */
typedef struct {
    TrackingStats stats;
    uint8_t started, start_pending, start_clock_ready;
    uint8_t clear_pending, recovery_active, ambiguous_active, control_clock_ready;
    uint32_t start_since, start_wait_since, clear_since, recovery_since, ambiguous_since;
    uint32_t control_tick, control_interval, phase_since;
    TrackingPhase tracking_phase;
    int16_t output_left, output_right;
    PID_Config pid_config;
    PID_Controller tracking_pid;
    uint32_t last_pid_tick;
    uint8_t pid_clock_ready;
    int8_t last_direction;
    uint8_t lost_active, black_active, stopped;
    uint32_t lost_since, black_since;
    uint32_t wide_since, branch_since;
    uint8_t wide_active, branch_active, line_seen;
    int8_t branch_direction;
    int16_t last_normal_error, gap_left, gap_right;
    TrackingStopReason stop_reason;
    TrackingStatus previous_status;
} Tracker;

/* Init 清空统计并恢复默认 PID 参数。Reset 只清控制历史，保留统计、在线调优后的 PID 增益和外部 Line7 滤波。 */
void Tracker_Init(Tracker *t, uint32_t now);
void Tracker_Reset(Tracker *t, uint32_t now);
uint8_t Tracker_SetPIDGains(Tracker *t, float kp, float ki, float kd);
void Tracker_GetPIDGains(const Tracker *t, float *kp, float *ki, float *kd);
void Tracker_ResetPIDDefaults(Tracker *t);
void Tracker_Update(Tracker *t, const Line7 *line, uint32_t now,
                    uint8_t base_speed, int8_t *left_speed, int8_t *right_speed);
TrackingDiagnostics Tracker_Diagnostics(const Tracker *t, const Line7 *line, uint32_t now);
#endif
