#ifndef XC_TURN_H
#define XC_TURN_H
#include <stdint.h>

/* ============================================================================
 * 路口转向与原地掉头模块（Turn）
 * ----------------------------------------------------------------------------
 * 适配四轮滑移差速小车，支持三种经典动作：
 *   1. 左转 90°（direction = +1, pass_lines = 1）
 *   2. 右转 90°（direction = -1, pass_lines = 1）
 *   3. 180° 原地掉头（Turn_StartUturn，跨线或配合陀螺仪最小转角防误捕线）
 *
 * 工作阶段：
 *   TURN_ADVANCE（先直行前移，让车体旋转中心压到路口中心）
 *     -> TURN_SEEK（左右轮差速旋转，支持内侧轮反转以克服四轮横向摩擦）
 *     -> 确认离开旧线（departed）并达到最小转弯时间/最小陀螺仪转角后，
 *        捕到目标黑线中心（centered）并刹车稳定 settle_ms -> TURN_DONE。
 *   任何阶段超时立即刹车锁定为 TURN_FAILED，避免失控乱转。
 * ============================================================================ */

typedef enum {
    TURN_IDLE = 0,
    TURN_ADVANCE,
    TURN_SEEK,
    TURN_DONE,
    TURN_FAILED
} TurnState;

typedef struct {
    uint32_t advance_ms;  /* 旋转前直行前移时间（ms）：把车轮轴心移到路口中心，原地掉头填 0 */
    uint32_t min_turn_ms; /* 旋转最少持续时间（ms）：屏蔽刚转出时对旧线的误捕（如 150） */
    uint32_t settle_ms;   /* 捕到目标线中心后的刹车稳定确认时间（ms，如 20） */
    uint32_t timeout_ms;  /* 本次转向总超时上限（ms）：超时立即锁停防飞车（如 1200） */
    uint8_t  duty;        /* 外侧轮推进占空比（1..100，如 55；越大转越快，过大易过冲） */
    int8_t   inner_duty;  /* 内侧轮占空比（-100..100）：
                           *   0      = 单侧轮刹死转向（转弯半径大，四轮车可能拧不动）
                           *   -50    = 四轮原地正反转差速旋转（推荐！半径最小、阻力小） */
    uint8_t  pass_lines;  /* 需要捕到中心线的次数：0 或 1 = 普通 90° 转弯；2 = 跨过一条岔线掉头 */
} TurnConfig;

/* 推荐默认参数宏：拿到实车后按车速和轮胎摩擦力微调即可 */
/* 四轮原地差速 90° 转弯（推荐） */
#define TURN_CONFIG_90_SKID \
    { /* advance_ms */ 80UL, /* min_turn_ms */ 150UL, /* settle_ms */ 20UL, \
      /* timeout_ms */ 1200UL, /* duty */ 55U, /* inner_duty */ -50, /* pass_lines */ 1U }

/* 四轮原地 180° 掉头（推荐配合陀螺仪最小角度，或用 min_turn_ms 屏蔽前 120°） */
#define TURN_CONFIG_180_UTURN \
    { /* advance_ms */ 0UL, /* min_turn_ms */ 350UL, /* settle_ms */ 30UL, \
      /* timeout_ms */ 2000UL, /* duty */ 55U, /* inner_duty */ -55, /* pass_lines */ 1U }

typedef struct {
    TurnConfig config;
    uint32_t   start;
    uint32_t   turning_since;
    uint32_t   center_since;
    TurnState  state;
    int8_t     direction;    /* +1=左转，-1=右转 */
    uint8_t    left_line;    /* 是否已看到离开旧线的证据 */
    uint8_t    confirming;   /* 是否正在刹车确认目标线中心 */
    uint8_t    lines_seen;   /* 已跨过/捕到的目标线次数 */
    uint8_t    target_lines; /* 本次需要捕到的总次数（>=1） */
    uint8_t    on_line_prev; /* 上一帧是否在线上，用于边沿计数 */
} Turn;

/* 启动一次转向动作：direction=+1 左转，-1 右转 */
void Turn_Start(Turn *t, const TurnConfig *cfg, int8_t direction, uint32_t now);

/* 快捷启动 180° 原地掉头：direction=+1 向左掉头，-1 向右掉头 */
void Turn_StartUturn(Turn *t, const TurnConfig *cfg, int8_t direction, uint32_t now);

/* 无陀螺仪纯灰度捕线更新（每 10 ms 调用一次）
 * departed : 1 表示已离开中心线（例如 (bits & 0x08) == 0）
 * centered : 1 表示已重新对准中心线（例如 bits == 0x08 || bits == 0x0C || bits == 0x18） */
TurnState Turn_Update(Turn *t, uint32_t now, uint8_t departed, uint8_t centered,
                      int8_t *left, int8_t *right);

/* 增强版（推荐有 MPU6050 时使用）：
 * 必须旋转角度达到 min_angle_deg（如 90° 转弯填 60°，180° 掉头填 140°）之后，
 * 才允许灰度捕线结束，彻底防止在十字路口或复杂线网里提前误捕旁边的线！
 * turned_abs_deg 为本次转向开始以来已转过的绝对角度（度）。 */
TurnState Turn_UpdateWithGyro(Turn *t, uint32_t now, uint8_t departed, uint8_t centered,
                              float turned_abs_deg, float min_angle_deg,
                              int8_t *left, int8_t *right);

#endif
