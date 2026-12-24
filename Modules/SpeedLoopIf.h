#ifndef XC_SPEED_LOOP_IF_H
#define XC_SPEED_LOOP_IF_H
#include <stdint.h>

/* ============================================================================
 * 编码器速度闭环扩展接口设计（SpeedLoopIf.h，预留接口，不改变默认开环 PWM 逻辑）
 * ----------------------------------------------------------------------------
 * STM32F103C8T6 定时器与计数资源核查结论（见 docs/HARDWARE.md）：
 *   - TIM1 (PA8/PA11) : 已用于右侧双轮 10 kHz PWM，不可复用为编码器模式。
 *   - TIM2 (PA2/PA3)  : 已用于左侧双轮 10 kHz PWM，与 PA0/PA1 共用时基，不可同开编码器模式。
 *   - TIM3 (PA6/PA7)  : PA6/PA7 永久保留给 TB6612 STBY 故障关断，不可复用。
 *   - TIM4 (PB6~PB9)  : PB6/PB7 为 OLED I2C、PB8/PB9 为电机 C 方向脚，不可复用。
 *   - Hardware/CountSensor.c : 为 PB14 单路学习模板，且内部违规调用 NVIC 分组，
 *     严禁直接编译进主固件；工程已由 Ports/F103/EncoderIO.h/.c（PA0/PA1 EXTI0/1，
 *     可选 PB0/PB1 AB 正交判向）替代。
 *
 * 未来接入编码器速度闭环时，只需实现下方接口并复用现有 Modules/Odom + WheelPI +
 * SpeedTrack，即可在不修改上层巡迹与安全状态机的前提下从开环 PWM 平滑升级为闭环控速。
 * ============================================================================ */

typedef enum {
    SPEED_LOOP_OPEN_PWM = 0,     /* 当前默认：基础车开环占空比控制（不依赖编码器） */
    SPEED_LOOP_CLOSED_SINGLE_A,  /* 扩展 A：单相编码器 (PA0/PA1) + 指令方向推断 + WheelPI */
    SPEED_LOOP_CLOSED_AB_QUAD    /* 扩展 B：AB 双相正交编码器 (PA0/1+PB0/1) + WheelPI */
} SpeedLoopMode;

typedef struct {
    int32_t  left_ticks;         /* 累计左轮有符号脉冲（单相模式由指令方向融合） */
    int32_t  right_ticks;        /* 累计右轮有符号脉冲 */
    int16_t  left_mm_s;          /* 左轮实测线速度（mm/s，不可得时为 0） */
    int16_t  right_mm_s;         /* 右轮实测线速度（mm/s，不可得时为 0） */
    uint32_t distance_mm;        /* 累计中线里程（mm） */
    uint8_t  valid;              /* 1=编码器有效，0=未接入或超时 */
} SpeedLoopFeedback;

typedef struct {
    int16_t  left_target_mm_s;   /* 目标左轮线速度（mm/s） */
    int16_t  right_target_mm_s;  /* 目标右轮线速度（mm/s） */
    uint8_t  max_pwm_percent;    /* 闭环输出占空比硬上限（0..100） */
} SpeedLoopTarget;

typedef struct {
    SpeedLoopMode mode;
    void    (*reset)(void *ctx, uint32_t now_ms);
    void    (*sample)(void *ctx, uint32_t now_ms, int8_t last_left_pwm, int8_t last_right_pwm,
                      SpeedLoopFeedback *out_fb);
    uint8_t (*compute_pwm)(void *ctx, uint32_t now_ms, const SpeedLoopTarget *target,
                           const SpeedLoopFeedback *fb, int8_t *out_left_pwm, int8_t *out_right_pwm);
} SpeedLoopBackend;

#endif
