#ifndef XC_CONTEST_COMBOS_H
#define XC_CONTEST_COMBOS_H
#include <stdint.h>
#include "Tracker.h"
#include "Marker.h"
#include "Turn.h"
#include "Steps.h"
#include "Stopwatch.h"
#include "Pulse.h"
#include "Odom.h"
#include "WheelPI.h"
#include "Travel.h"
#include "GyroCruise.h"

/* ============================================================================
 * 比赛高频组合示例库（Examples/ContestCombos.h/.c）
 * ----------------------------------------------------------------------------
 * 全部基于已有独立模块拼装，纯 C99 无 MCU 头文件依赖，可整段或拆段复制到任务代码中。
 *
 * 【组合 ①：RouteRunner —— 可配置路口转向、计 N 圈、到站停等与声光路线执行器】
 *   - 所需文件：ContestCombos.h/.c, Tracker.h/.c, Line7.h/.c, TrackConfig.h,
 *               PID.h/.c, Marker.h/.c, Turn.h/.c, Steps.h/.c, Stopwatch.h/.c, Pulse.h/.c
 *   - 硬件接线：基础车四轮 TB6612 + HJ-XJ7 七路灰度 + 可选 SignalIO(PB0/PB1) 声光
 *   - 参数单位：占空比 PWM%(0..100)，时间 ms(uint32_t)，计数 次数(int16_t)
 *   - 最小调用示例：
 *       static const Step route[] = {
 *           { ROUTE_ACT_PASS_MARKS, 2, 10000UL, 1U }, // 循迹通过2个路口/跑2圈
 *           { ROUTE_ACT_TURN,      +1,  1500UL, 1U }, // 四轮差速左转90°
 *           { ROUTE_ACT_HOLD_WAIT,  0,  1000UL, 0U }, // 到站停等1秒并鸣响提示
 *           { ROUTE_ACT_TURN,      +2,  2200UL, 1U }  // 原地180°掉头
 *       };
 *       RouteRunner rr;
 *       RouteRunner_Start(&rr, route, 4U, 55U, now);
 *       // 每 10 ms：
 *       StepsState st = RouteRunner_Tick(&rr, now, gray_bits, emergency, &l_pwm, &r_pwm, &beep);
 *
 * 【组合 ②：BlindTravelRunner —— 定距减速与无引导线航向保持直行器】
 *   - 所需文件：ContestCombos.h/.c, Odom.h/.c, WheelPI.h/.c, Travel.h/.c,
 *               GyroCruise.h/.c, Heading.h/.c, Drive.h/.c, Stopwatch.h/.c
 *   - 硬件选配与接线（3 档按需选）：
 *       1. BLIND_MODE_ODOM_AND_GYRO : EncoderIO(PA0/PA1 [+PB0/PB1]) + SoftBus(PB14/15)+MPU6050(或WitImu)
 *       2. BLIND_MODE_ODOM_ONLY     : 仅接 EncoderIO 编码器
 *       3. BLIND_MODE_TIME_AND_GYRO : 无编码器，仅接陀螺仪（只报告实测耗时 elapsed_ms，reported_mm=0）
 *   - 参数单位：距离 mm，速度 mm/s，角度 deg，角速度 deg/s，时间 ms，输出 PWM%(-100..100)
 *   - 最小调用示例：
 *       BlindTravelRunner bt;
 *       BlindTravelParams p = BLIND_TRAVEL_PARAMS_DEFAULT;
 *       p.mode = BLIND_MODE_ODOM_AND_GYRO;
 *       p.target_mm = 1000UL; // 定距走 1.00 米缓停
 *       BlindTravel_Start(&bt, &p, now, left_cnt, right_cnt, gyro.total_yaw_deg);
 *       // 每 10 ms：
 *       BlindTravelState s = BlindTravel_Tick(&bt, now, left_cnt, right_cnt,
 *                                             gyro.total_yaw_deg, gyro.last_dps, 1U,
 *                                             gray_bits != 0U, &l_pwm, &r_pwm);
 * ============================================================================ */

/* ==================== 组合 ①：路线执行器（RouteRunner） ==================== */
typedef enum {
    ROUTE_ACT_HOLD_WAIT  = 0, /* 原地停稳等待 duration_ms 毫秒，进入时蜂鸣提示 */
    ROUTE_ACT_PASS_MARKS = 1, /* 循迹并在看到 value 次路口/横线后切下一步（单次路口绝不重复计数） */
    ROUTE_ACT_TURN       = 2  /* 路口动作：value=+1 左转90°, -1 右转90°, +2 左掉头180°, -2 右掉头180° */
} RouteAction;

typedef struct {
    Steps      steps;
    Line7      line;
    Tracker    tracker;
    Marker     marker;
    Turn       turn;
    Stopwatch  watch;
    Pulse      beep;
    uint8_t    cruise_pwm;    /* 循迹巡航基础占空比（PWM%） */
    uint16_t   target_marks;  /* 当前步骤目标路口/横线次数 */
    uint32_t   last_lap_ms;   /* 最近一次过点分段耗时（ms） */
} RouteRunner;

/* 启动一条多步骤路线表 */
void RouteRunner_Start(RouteRunner *rr, const Step *table, uint16_t count,
                       uint8_t cruise_pwm, uint32_t now);

/* 每 10 ms 调用：输入原始 7 位灰度 bits 与急停标志 emergency；
 * 输出左右轮占空比（-100..100）与蜂鸣器电平（0/1），返回整体步骤状态。 */
StepsState RouteRunner_Tick(RouteRunner *rr, uint32_t now, uint8_t raw_bits,
                            uint8_t emergency, int8_t *left_pwm, int8_t *right_pwm,
                            uint8_t *beep_on);

/* ==================== 组合 ②：定距与无引导线直行（BlindTravelRunner） ==================== */
typedef enum {
    BLIND_MODE_ODOM_AND_GYRO = 0, /* 编码器定距闭环 + 陀螺仪锁航向纠偏（满配推荐） */
    BLIND_MODE_ODOM_ONLY     = 1, /* 仅编码器定距闭环（无陀螺仪） */
    BLIND_MODE_TIME_AND_GYRO = 2  /* 无编码器：定时长 + 陀螺仪锁航向（只报告时间，不伪造距离） */
} BlindTravelMode;

typedef enum {
    BLIND_RUN = 0,       /* 正在行驶中 */
    BLIND_DONE_TARGET,   /* 已到达目标距离（或无编码器模式下到达目标时长）并停稳 */
    BLIND_DONE_HIT_LINE, /* 屏蔽期后稳定踩到引导黑线并停稳（上层可无缝切回循迹） */
    BLIND_FAULT          /* 超时、堵转、轮差过大或传感器离线故障保护停车 */
} BlindTravelState;

typedef struct {
    BlindTravelMode mode;
    uint32_t        ppm;           /* 编码器每米脉冲数（需实车推 1 米标定，无编码器模式忽略） */
    uint32_t        target_mm;     /* 目标距离（mm，无编码器模式忽略） */
    uint32_t        slow_mm;       /* 终点前线性减速区长度（mm，如 250） */
    uint16_t        cruise_mm_s;   /* 闭环巡航线速度（mm/s，如 450） */
    uint16_t        approach_mm_s; /* 临近终点爬行速度（mm/s，如 150） */
    uint8_t         open_loop_pwm; /* 无编码器模式下的基础占空比（PWM%，如 45） */
    uint32_t        duration_ms;   /* 无编码器模式下的定时行驶毫秒数（或有编码器模式的总超时上限） */
    float           heading_kp;    /* 航向纠偏比例增益（有编码器时单位 mm/s/deg，无编码器时 PWM%/deg） */
    float           heading_kd;    /* 角速度阻尼增益 */
    uint8_t         stop_on_line;  /* 1 = 屏蔽期 min_line_ms 后踩到黑线立即完成；0 = 忽略黑线走完定距 */
    uint32_t        min_line_ms;   /* 起步后屏蔽踩线判定的最短时间（ms，如 250） */
} BlindTravelParams;

#define BLIND_TRAVEL_PARAMS_DEFAULT \
    { /* mode */ BLIND_MODE_ODOM_AND_GYRO, /* ppm */ 1500UL, \
      /* target_mm */ 1000UL, /* slow_mm */ 250UL, \
      /* cruise_mm_s */ 450U, /* approach_mm_s */ 150U, \
      /* open_loop_pwm */ 45U, /* duration_ms */ 6000UL, \
      /* heading_kp */ 6.0f, /* heading_kd */ 0.3f, \
      /* stop_on_line */ 0U, /* min_line_ms */ 250UL }

typedef struct {
    BlindTravelParams params;
    Odom              enc[2];
    WheelPI           pi[2];
    Travel            travel;
    GyroCruise        cruise;
    Stopwatch         watch;
    float             target_yaw_deg;
    int8_t            last_left_pwm;
    int8_t            last_right_pwm;
    uint8_t           pi_primed;
    uint32_t          line_since;
    uint8_t           line_pending;
    uint32_t          elapsed_ms;    /* 实测已行驶耗时（ms） */
    uint32_t          reported_mm;   /* 实测已行驶距离（mm；无编码器模式下固定为 0，绝不虚报） */
    BlindTravelState  state;
} BlindTravelRunner;

/* 启动一段定距或无引导线直行 */
void BlindTravel_Start(BlindTravelRunner *bt, const BlindTravelParams *params, uint32_t now,
                       int32_t left_cnt, int32_t right_cnt, float lock_yaw_deg);

/* 每 10 ms 更新：输出最终左右轮 PWM 占空比，结束或故障时自动归零 */
BlindTravelState BlindTravel_Tick(BlindTravelRunner *bt, uint32_t now,
                                  int32_t left_cnt, int32_t right_cnt,
                                  float current_yaw_deg, float gyro_dps, uint8_t gyro_valid,
                                  uint8_t line_detected,
                                  int8_t *left_pwm, int8_t *right_pwm);

#endif
