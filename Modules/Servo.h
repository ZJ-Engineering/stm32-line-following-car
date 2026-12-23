#ifndef XC_SERVO_H
#define XC_SERVO_H
#include <stdint.h>

/* ============================================================================
 * 通用舵机角度映射与平滑限速模块（Servo，不依赖单片机）
 * ----------------------------------------------------------------------------
 * 用途：配合 50 Hz PWM 输出（如 Ports/F103/ServoIO.c 的 TIM3），
 *       控制二维云台、超声波摇头支架、简易推杆/夹爪。
 * 特性：
 *   1. 软件限位保护（min_deg ~ max_deg），防止舵机顶死机械限位烧舵机！
 *   2. 零点微调（trim_us），解决舵机装舵盘偏 2~5 度的机械安装误差。
 *   3. 平滑限速（max_deg_per_sec），防止云台猛甩震动或打坏激光/相机。
 * ============================================================================ */

typedef struct {
    uint16_t min_us;          /* 0° 对应脉宽（标准 180° 舵机为 500 us） */
    uint16_t max_us;          /* 180° 对应脉宽（标准 180° 舵机为 2500 us） */
    float    min_deg;         /* 软件安全下限角（度，如 15.0f） */
    float    max_deg;         /* 软件安全上限角（度，如 165.0f） */
    int16_t  trim_us;         /* 机械安装零点微调（us，如 -30..+30） */
    float    max_deg_per_sec; /* 最大转动角速度（°/s）：0=立即到位；>0=平滑匀速移动（如 180.0f） */
} ServoConfig;

/* 推荐标准 SG90 / MG90S / MG996R（180° 舵机）默认参数宏 */
#define SERVO_CONFIG_180_DEFAULT \
    { /* min_us */ 500U, /* max_us */ 2500U, /* min_deg */ 10.0f, /* max_deg */ 170.0f, \
      /* trim_us */ 0, /* max_deg_per_sec */ 180.0f }

typedef struct {
    ServoConfig config;
    float       current_deg; /* 当前输出角度（度） */
    float       target_deg;  /* 目标角度（度） */
    uint16_t    pulse_us;    /* 当前换算出的脉宽（500..2500 us），直接传给 ServoIO_SetPulseUs */
} Servo;

/* 初始化舵机并立即定位到初始角 init_deg（如 90.0f 居中） */
void Servo_Init(Servo *s, const ServoConfig *cfg, float init_deg);

/* 设置新的目标角度（自动按 min_deg..max_deg 限位） */
void Servo_SetTarget(Servo *s, float deg);

/* 每控制周期调用（传入 dt_ms，如 10），返回当前平滑后的脉宽（us） */
uint16_t Servo_Update(Servo *s, uint32_t dt_ms);

/* 静态换算辅助：直接把某个角度转换成脉宽（us） */
uint16_t Servo_AngleToUs(const ServoConfig *cfg, float deg);

#endif
