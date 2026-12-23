#ifndef XC_BENCH_DIAG_H
#define XC_BENCH_DIAG_H
#include <stdint.h>
#include "Buttons.h"

/* ============================================================================
 * 架空验车与上车自检模块（BenchDiag）
 * ----------------------------------------------------------------------------
 * 用途：第一天装车或换电池/电机后，把车架空，不用改代码即可逐项排查：
 *   1. BENCH_SENSORS ：电机强制归零，实时看七路灰度原始位图、左右物理顺序与黑白极性；
 *   2. BENCH_MOTOR_A ：仅左前轮 A 以低占空比（如 25%）点动，核对是否向前转；
 *   3. BENCH_MOTOR_B ：仅右前轮 B 低占空比点动；
 *   4. BENCH_MOTOR_C ：仅左后轮 C 低占空比点动；
 *   5. BENCH_MOTOR_D ：仅右后轮 D 低占空比点动。
 *
 * 安全设计：
 *   - 默认处于 BENCH_OFF（不接管控制）；由本地按键显式调用 BenchDiag_Enter() 进入。
 *   - 每次切入某个单轮点动，最多持续 pulse_ms（如 1500 ms）就自动停转归零，
 *     防止架空验车忘了关一直空转；按 K2 短按可再次触发当前轮点动一次。
 *   - 按 K1 短按切下一项；按双键同时按或 K2 长按立即归零退出诊断！
 * ============================================================================ */

typedef enum {
    BENCH_OFF = 0,     /* 未处于诊断模式 */
    BENCH_SENSORS,     /* 1. 七路灰度顺序与极性检查（四轮全 0） */
    BENCH_MOTOR_A,     /* 2. 左前轮 A 单独点动 */
    BENCH_MOTOR_B,     /* 3. 右前轮 B 单独点动 */
    BENCH_MOTOR_C,     /* 4. 左后轮 C 单独点动 */
    BENCH_MOTOR_D      /* 5. 右后轮 D 单独点动 */
} BenchStep;

typedef struct {
    BenchStep step;
    uint8_t   test_duty;   /* 单轮点动测试占空比（建议 20..35） */
    uint32_t  pulse_ms;    /* 单次点动持续时长上限（ms，如 1500） */
    uint32_t  motor_since;
    uint8_t   motor_on;
} BenchDiag;

/* 初始化（默认关闭，不驱动任何电机） */
void BenchDiag_Init(BenchDiag *bd, uint8_t test_duty, uint32_t pulse_ms);

/* 显式进入架空诊断模式（从第 1 步灰度检查开始，四轮全停） */
void BenchDiag_Enter(BenchDiag *bd, uint32_t now);

/* 显式退出诊断模式（四轮全停） */
void BenchDiag_Exit(BenchDiag *bd);

/* 每控制周期更新：传入按键事件，输出 4 个独立电机的占空比 motor_out[0..3]（A,B,C,D）；
 * 返回当前所处诊断步骤（返回 BENCH_OFF 表示已退出诊断）。 */
BenchStep BenchDiag_Update(BenchDiag *bd, uint32_t now, KeyEvent evt, int8_t motor_out[4]);

/* 返回当前诊断步骤的 16 字符以内提示文本（方便 OLED 显示） */
const char *BenchDiag_StepText(BenchStep step);

#endif
