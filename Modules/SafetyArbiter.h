#ifndef XC_SAFETY_ARBITER_H
#define XC_SAFETY_ARBITER_H
#include <stdint.h>
#include "RangeGate.h"

/* ============================================================================
 * 任务必需外设就绪门禁与统一电机安全仲裁模块（SafetyArbiter）
 * ----------------------------------------------------------------------------
 * 解决痛点：
 *   1. 基础循迹任务（required_devs = 0）不接超声波、陀螺仪、编码器也能直接发车；
 *   2. 依赖避障/盲走/定距的任务（如 required_devs = SAFETY_DEV_GYRO | SAFETY_DEV_RANGE），
 *      若传感器没接好、陀螺仪还在校准、或数据过期：
 *      - 起步前：Safety_RequestStart() 拒绝起步并给出明确缺失原因；
 *      - 运行中：任一必需外设掉线/过期/故障，或触发急停/Runtime故障，
 *        Safety_Arbitrate() 立即将左右电机输出清零锁停并记录原因；
 *      - 确认后：Safety_Acknowledge() 仅解除故障锁存，严格保持待机停车，
 *        必须再次显式请求启动且外设恢复正常后才允许发车！
 *
 * 纯 C99 独立模块，不依赖单片机头文件，支持无实物时在主机注入故障测试。
 * ============================================================================ */

/* 外设位掩码（可按位或组合声明某个任务必需哪些外设） */
#define SAFETY_DEV_NONE    0x00U
#define SAFETY_DEV_GYRO    (1U << 0)  /* 陀螺仪（MPU6050+Gyro 或 WitImu） */
#define SAFETY_DEV_RANGE   (1U << 1)  /* 超声波测距（URM09+RangeGate） */
#define SAFETY_DEV_ODOM    (1U << 2)  /* 编码器测速里程（Odom+WheelPI） */
#define SAFETY_DEV_VISION  (1U << 3)  /* 视觉识别板（Vision） */

typedef enum {
    SAFETY_OK = 0,               /* 运行正常 */
    SAFETY_STOP_IDLE,            /* 待机未启动（或已确认故障等待重新发车） */
    SAFETY_STOP_RUNTIME,         /* Runtime 50 ms 周期超时或看门狗复位 */
    SAFETY_STOP_EMERGENCY,       /* 本地双键急停或串口远程 STOP */
    SAFETY_STOP_GYRO_UNREADY,    /* 陀螺仪未接入或仍在静止校准中 */
    SAFETY_STOP_GYRO_LOST,       /* 运行中陀螺仪通信失败、超量程或超时 */
    SAFETY_STOP_RANGE_MISSING,   /* 任务必需测距，但超声波未接入或尚无首帧有效数据 */
    SAFETY_STOP_RANGE_LOST,      /* 运行中测距通信断开或数据过期超时 */
    SAFETY_STOP_ODOM_LOST,       /* 任务必需编码器，但测速异常或轮速闭环报堵转 */
    SAFETY_STOP_VISION_LOST      /* 任务必需视觉，但视觉板未在线或帧超时 */
} SafetyReason;

/* 当前周期各外设实时健康快照（真车由硬件状态填充，主机测试可直接构造注入故障） */
typedef struct {
    uint8_t runtime_fault;  /* 1 = Runtime_GetFault() != RUNTIME_FAULT_NONE */
    uint8_t emergency_stop; /* 1 = 本地双键按下或收到远程 STOP */
    uint8_t ready_mask;     /* 已初始化且校准就绪的外设位掩码（如 GYRO_READY、Urm09_Init 成功） */
    uint8_t fresh_mask;     /* 数据仍在有效时效内的外设位掩码（如 !RangeGate.fault、Vision_Fresh） */
    uint8_t fault_mask;     /* 明确报错的外设位掩码（如 GYRO_FAULT、WheelPI.fault、ODOM_ERROR） */
} SafetyHealth;

typedef struct {
    uint8_t      required_devs; /* 当前任务声明必需的外设掩码 */
    uint8_t      running;       /* 1 = 允许电机驱动；0 = 强制停车 */
    uint8_t      latched_fault; /* 1 = 存在未人工确认的停机故障 */
    SafetyReason reason;        /* 当前状态或最近一次拒绝起步/故障停机原因 */
} SafetyArbiter;

/* 初始化仲裁器为安全待机停车态 */
void Safety_Init(SafetyArbiter *sa);

/* 检查指定必需外设掩码在此刻是否全部满足起步条件（不改变运行状态，仅返回原因） */
SafetyReason Safety_CheckReadiness(uint8_t required_devs, const SafetyHealth *h);

/* 显式请求启动任务：通过全部必需外设检查时进入运行态并返回 1；否则保持停车返回 0 */
uint8_t Safety_RequestStart(SafetyArbiter *sa, uint8_t required_devs, const SafetyHealth *h);

/* 正常完成任务返回待机态（不标故障） */
void Safety_StopNormal(SafetyArbiter *sa);

/* 人工确认故障（如单独长按 K2）：清除锁存故障，但严格保持 running=0 待机停车！ */
void Safety_Acknowledge(SafetyArbiter *sa);

/* 每控制周期唯一最终电机输出仲裁：
 *   - 若未运行、急停、Runtime故障或任一必需外设掉线/过期 -> *left = *right = 0 并锁存原因；
 *   - 若传入了 optional_rg 且测距功能处于启用/在线状态 -> 自动执行 RangeGate_Apply 前向避障限幅。 */
SafetyReason Safety_Arbitrate(SafetyArbiter *sa, const SafetyHealth *h,
                              RangeGate *optional_rg, uint32_t now,
                              int8_t *left, int8_t *right);

/* 返回简短英文/ASCII 状态码文本（16 字符以内，可直接送 OLED 第 3 行显示排查） */
const char *Safety_ReasonText(SafetyReason reason);

#endif
