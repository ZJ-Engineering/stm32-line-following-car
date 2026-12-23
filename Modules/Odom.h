#ifndef XC_ODOM_H
#define XC_ODOM_H
#include <stdint.h>

/* ============================================================================
 * 编码器测速与里程积分模块（Odom）
 * ----------------------------------------------------------------------------
 * 每侧车轮建一个实例（如 enc[0] 左轮，enc[1] 右轮）。
 * 同时支持三种实车编码器接法：
 *   1. A/B 双相正交编码器（推荐）：调用 Odom_UpdateSigned(o, now, int32_count)
 *      正转加里程、反转减里程，原地差速掉头和倒车完全准确。
 *   2. 单相脉冲 + 电机方向融合：调用 Odom_UpdateWithDir(o, now, uint32_count, dir)
 *      dir = +1 前进 / -1 后退 / 0 静止，省引脚也能估算有符号位移。
 *   3. 纯单相脉冲（兼容旧接口）：调用 Odom_Update(o, now, uint32_t_count)
 *
 * 标定方法（必做）：
 *   把车在地面推直行恰好 1.00 米，读取左右编码器累计脉冲数，填入 ppm！
 *   例如实测走 1 米记了 1560 个脉冲，就填 ppm = 1560。
 * ============================================================================ */

typedef enum {
    ODOM_ERROR = 0, /* 采样断档超时、脉冲跳变超速或未初始化 */
    ODOM_WAIT  = 1, /* 未满测速时间窗 window_ms，继续等待累计脉冲 */
    ODOM_FRESH = 2  /* 本周期产出新的有效速度与里程数据 */
} OdomResult;

typedef struct {
    uint32_t ppm;        /* 每米脉冲数（pulses per meter，必须实车推 1 米标定！） */
    uint32_t count;      /* 上一次无符号累计计数 */
    int32_t  scount;     /* 上一次有符号累计计数（正交/带方向模式使用） */
    uint32_t tick;       /* 上一次刷新时刻（ms） */
    uint32_t window_ms;  /* 测速采样窗口（ms，建议 20..50；太小低速量化抖动大） */
    uint32_t max_gap_ms; /* 最大允许采样间隔（ms，超时判异常，如 120） */
    uint32_t max_mm_s;   /* 物理允许最大速度（mm/s，超出判毛刺故障，如 2500） */

    uint32_t mm;         /* 累计行驶总路程（始终递增，单位 mm） */
    uint32_t mm_s;       /* 当前速率大小（无符号，单位 mm/s） */
    int32_t  signed_mm;  /* 有符号净位移（正转加、反转减，单位 mm） */
    int32_t  signed_mm_s;/* 有符号当前速度（正转 +、反转 -，单位 mm/s） */

    uint32_t remainder;  /* 无符号路程余数（保留亚毫米精度，长距离不丢步） */
    int32_t  sremainder; /* 有符号位移余数 */
    uint8_t  valid;      /* 1=有效，0=故障（需重新 Init） */
} Odom;

/* 初始化（兼容无符号单相接口）
 * 推荐参数：ppm=1500(实测替换), window_ms=30, max_gap_ms=120, max_mm_s=2500 */
uint8_t Odom_Init(Odom *o, uint32_t now, uint32_t count, uint32_t ppm,
                  uint32_t window_ms, uint32_t max_gap_ms, uint32_t max_mm_s);

/* 初始化（有符号正交编码器模式） */
uint8_t Odom_InitSigned(Odom *o, uint32_t now, int32_t count, uint32_t ppm,
                        uint32_t window_ms, uint32_t max_gap_ms, uint32_t max_mm_s);

/* 清零当前段里程（保留标定参数 ppm 和当前脉冲基准，方便开始下一段定距） */
void Odom_ResetDistance(Odom *o);

/* 更新 1：纯单相无符号累计脉冲（兼容旧调用） */
OdomResult Odom_Update(Odom *o, uint32_t now, uint32_t count);

/* 更新 2（推荐）：A/B 双相有符号累计脉冲（支持倒车与原地差速旋转） */
OdomResult Odom_UpdateSigned(Odom *o, uint32_t now, int32_t count);

/* 更新 3：单相脉冲 + 电机指令方向（dir=+1 前进，-1 后退，0 保持） */
OdomResult Odom_UpdateWithDir(Odom *o, uint32_t now, uint32_t count, int8_t dir);

#endif
