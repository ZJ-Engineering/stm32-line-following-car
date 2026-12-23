#ifndef XC_HEADING_H
#define XC_HEADING_H
#include <stdint.h>

/* ============================================================================
 * 航向误差计算与 PD 定角转弯模块（Heading）
 * ----------------------------------------------------------------------------
 * 1. 航向误差计算：Heading_Error(target_deg, current_deg) 返回最短路径 [-180, 180]。
 * 2. 原地定角转弯：支持两种启动方式：
 *    - Heading_Start()         : 转到指定绝对折返角 [-180, 180]（兼容旧接口）
 *    - Heading_StartRelative() : 推荐！搭配 Gyro.total_yaw_deg 转相对角度
 *                                （如 +90° 左转、-90° 右转、+180° 掉头），
 *                                彻底杜绝 ±180° 交界处左右满舵抽搐！
 * 3. PD 阻尼防过冲：Heading_UpdatePD() 引入实时角速度 gyro_dps 做微分阻尼，
 *    四轮车转到目标角度时能提前收力刹稳，不再来回摆动震荡。
 * ============================================================================ */

typedef struct {
    float    kp;            /* 比例系数（每度偏差对应的 PWM，如 0.85f；调大转快，过大震荡） */
    float    kd;            /* 角速度阻尼系数（如 0.08f；调大抑制过冲，设为 0 退化为纯 P） */
    float    tolerance_deg; /* 到位容差（度，如 2.0f：误差在此范围内即刹车稳定） */
    uint8_t  min_pwm;       /* 克服四轮静摩擦的最小起步占空比（如 25..35） */
    uint8_t  max_pwm;       /* 最大旋转占空比上限（如 60） */
    uint32_t settle_ms;     /* 停留在容差内多久算稳定到位（ms，如 60） */
    uint32_t timeout_ms;    /* 单次转弯最长超时时间（ms，如 1800） */
} HeadingConfig;

/* 推荐四轮小车定角转弯默认参数宏 */
#define HEADING_CONFIG_DEFAULT \
    { /* kp */ 0.85f, /* kd */ 0.08f, /* tolerance_deg */ 2.0f, \
      /* min_pwm */ 25U, /* max_pwm */ 60U, /* settle_ms */ 60UL, /* timeout_ms */ 1800UL }

typedef enum {
    HEADING_IDLE = 0,
    HEADING_TURN,
    HEADING_DONE,
    HEADING_FAILED
} HeadingState;

typedef struct {
    HeadingConfig config;
    float         target_deg;
    uint32_t      start;
    uint32_t      within_since;
    uint8_t       settling;
    uint8_t       use_continuous; /* 1=使用连续累计角（不折返）；0=使用 [-180,180] 折返角 */
    HeadingState  state;
} Heading;

/* 计算折返角度的最短有符号差值（范围 [-180, +180]，正值表示需向左转） */
float Heading_Error(float target_deg, float current_deg);

/* 启动绝对折返角转弯（target_deg 范围 [-180, 180]） */
void Heading_Start(Heading *h, const HeadingConfig *cfg, float target_deg, uint32_t now);

/* 推荐：启动相对角度转弯（传入 Gyro.total_yaw_deg 和相对变化量 delta_deg，如 +90 / -90 / +180） */
void Heading_StartRelative(Heading *h, const HeadingConfig *cfg,
                           float current_total_yaw, float delta_deg, uint32_t now);

/* 推荐：带陀螺仪角速度 D 阻尼的定角更新，返回有符号差速转向量（正值左转，0 表示刹车）
 * 若采用 Heading_StartRelative 启动，此处 current_deg 须传入 Gyro.total_yaw_deg；
 * gyro_dps 传入 Gyro.last_dps（已扣零偏的 °/s）。 */
int8_t Heading_UpdatePD(Heading *h, uint32_t now, float current_deg, float gyro_dps, uint8_t valid);

/* 兼容旧接口：纯比例定角更新（等同于 gyro_dps = 0 的 Heading_UpdatePD） */
int8_t Heading_Update(Heading *h, uint32_t now, float current_deg, uint8_t valid);

#endif
