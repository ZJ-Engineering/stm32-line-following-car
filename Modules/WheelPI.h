#ifndef XC_WHEEL_PI_H
#define XC_WHEEL_PI_H
#include <stdint.h>

/* ============================================================================
 * 轮速闭环 PI 控制器与堵转保护（WheelPI）
 * ----------------------------------------------------------------------------
 * 每侧（左/右）各建一个实例。输入目标速度与实测速度（单位 mm/s），输出 PWM 占空比。
 *
 * 调参指南（3 步调好）：
 *   1. 先测 feedforward（前馈）：给 50% PWM 测实车速度 V_50(mm/s)，
 *      则 feedforward ≈ 50.0f / V_50（例如 50% PWM 跑 625 mm/s -> 0.08f）。
 *   2. 再调 kp（比例）：从小往大加（如 0.03 -> 0.08），响应变快但无剧烈抖动即可。
 *   3. 最后调 ki（积分）：消除满载/电池掉电引起的稳态速度偏差（如 0.10 -> 0.30）。
 *   4. stall_ms（堵转保护时间）：实车建议设为 350..600 ms，避免重载起步静摩擦误判！
 * ============================================================================ */

typedef struct {
    float    feedforward;    /* 前馈系数：PWM% / (mm/s)，如 0.08f */
    float    kp;             /* 速度比例增益，如 0.04f */
    float    ki;             /* 速度积分增益（按秒），如 0.18f */
    float    integral_limit; /* 积分项最大贡献（PWM%），如 20.0f */
    uint32_t stall_ms;       /* 连续 0 速多久判定为电机堵转（ms），实车建议 400 */
    uint32_t max_dt_ms;      /* 最大允许更新周期（ms），须 >= 测速窗口，如 120 */
    uint8_t  limit;          /* 最大允许输出占空比上限（1..100），如 80 */
} WheelConfig;

/* 推荐实车起调参数宏（起步稳、不易误判堵转） */
#define WHEEL_CONFIG_DEFAULT \
    { /* feedforward */ 0.08f, /* kp */ 0.04f, /* ki */ 0.18f, \
      /* integral_limit */ 20.0f, /* stall_ms */ 400UL, /* max_dt_ms */ 120UL, \
      /* limit */ 80U }

typedef struct {
    WheelConfig config;
    float       integral;
    uint32_t    quiet_ms; /* 连续零速累计时间（ms） */
    uint8_t     fault;    /* 1=发生堵转/超时/配置错误 */
    uint8_t     cfg_invalid;
} WheelPI;

/* 初始化轮速控制器 */
void WheelPI_Init(WheelPI *w, const WheelConfig *cfg);

/* 清除堵转/传感器故障状态并清零积分（配置合法时有效） */
void WheelPI_ClearFault(WheelPI *w);

/* 起步首帧前馈估计：在第一个 Odom 测速窗口未满前立即给出平滑起步占空比，
 * 彻底解决前 30~40 ms 电机输出为 0 导致的起步迟滞与堵转误判！ */
int8_t WheelPI_Feedforward(const WheelPI *w, int32_t target_mm_s);

/* 单向前进闭环更新（兼容旧接口）：返回 0..limit 占空比 */
uint8_t WheelPI_Update(WheelPI *w, uint32_t target_mm_s, uint32_t measured_mm_s,
                       uint32_t dt_ms, uint8_t sensor_valid);

/* 双向有符号闭环更新（推荐正交编码器使用）：支持正转(+)/反转(-)，返回 -limit..+limit */
int8_t WheelPI_UpdateSigned(WheelPI *w, int32_t target_mm_s, int32_t measured_mm_s,
                            uint32_t dt_ms, uint8_t sensor_valid);

#endif
