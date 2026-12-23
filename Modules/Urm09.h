#ifndef XC_URM09_H
#define XC_URM09_H
#include "RegIO.h"

/* ============================================================================
 * URM09 超声波测距驱动（DFRobot SEN0304 I2C 版，不依赖具体单片机）
 * ----------------------------------------------------------------------------
 * 1. 默认 7 位 I2C 地址：0x11（与 MPU6050 的 0x68 不冲突，可共用两根 I2C 线）。
 * 2. 连续测距模式下建议每 60 ms 读取一次，切勿在 10 ms 主循环里高频狂读。
 * 3. 本驱动区分三种返回状态：
 *    - URM09_OK           : 读到有效障碍物距离（20 ~ 5000 mm）
 *    - URM09_OUT_OF_RANGE : 总线通信正常，但前方空旷超出量程（无障碍）
 *    - URM09_BUS_ERROR    : I2C 通信失败/无应答/参数无效
 * ============================================================================ */

#define URM09_DEFAULT_ADDR  0x11U  /* 默认 7 位 I2C 地址 */
#define URM09_MIN_CM        2U     /* 最小有效距离（cm，对应 20 mm） */
#define URM09_MAX_CM        500U   /* 最大有效距离（cm，对应 5000 mm） */

typedef enum {
    URM09_BUS_ERROR = 0,     /* I2C 总线通信失败或未接入 */
    URM09_OK = 1,            /* 读取成功，*mm 为真实毫米距离 */
    URM09_OUT_OF_RANGE = 2   /* 通信正常，但前方无障碍/超出量程 */
} Urm09Status;

/* 初始化 URM09 为自动连续测距模式；成功返回 1，失败返回 0 */
uint8_t Urm09_Init(const RegIO *io, uint8_t addr);

/* 推荐接口：读取距离并区分“总线故障”和“前方空旷超量程” */
Urm09Status Urm09_ReadStatus(const RegIO *io, uint8_t addr, uint16_t *mm);

/* 兼容旧接口：仅当测得 20..5000 mm 有效距离时返回 1，其余返回 0 */
uint8_t Urm09_ReadMM(const RegIO *io, uint8_t addr, uint16_t *mm);

#endif
