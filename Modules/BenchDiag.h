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
    BENCH_MOTOR_D,     /* 5. 右后轮 D 单独点动 */
    BENCH_REMOTE       /* 6. 串口受控单轮/单侧正反转点动（默认全停，须显式发指令） */
} BenchStep;

#define BENCH_MASK_A     0x01U
#define BENCH_MASK_B     0x02U
#define BENCH_MASK_C     0x04U
#define BENCH_MASK_D     0x08U
#define BENCH_MASK_LEFT  (BENCH_MASK_A | BENCH_MASK_C)
#define BENCH_MASK_RIGHT (BENCH_MASK_B | BENCH_MASK_D)

typedef struct {
    BenchStep step;
    uint8_t   test_duty;       /* 单轮点动最大允许占空比（建议 20..35，硬上限 50） */
    uint32_t  pulse_ms;        /* 单次点动持续时长上限（ms，硬上限 3000） */
    uint32_t  motor_since;
    uint8_t   motor_on;
    int8_t    active_duty;     /* 当前有符号占空比（>0 正转，<0 反转，0 停止） */
    uint8_t   target_mask;     /* 当前点动电机位掩码（bit0=A..bit3=D） */
    uint32_t  active_pulse_ms; /* 本次点动实际生效时长上限（<= pulse_ms） */
    uint32_t  comm_timeout_ms; /* 串口受控模式通信超时阈值（0=仅按 pulse_ms） */
    uint32_t  last_cmd_ms;     /* 最近一次串口控制/心跳时间戳 */
    uint8_t   remote_mode;     /* 1=串口受控点动，超时立即停机 */
} BenchDiag;

/* 初始化（默认关闭，不驱动任何电机） */
void BenchDiag_Init(BenchDiag *bd, uint8_t test_duty, uint32_t pulse_ms);

/* 设置串口点动模式通信超时（ms），超时无指令自动停机 */
void BenchDiag_SetCommTimeout(BenchDiag *bd, uint32_t timeout_ms);

/* 显式进入架空诊断模式（从第 1 步灰度检查开始，四轮全停） */
void BenchDiag_Enter(BenchDiag *bd, uint32_t now);

/* 显式退出诊断模式（四轮全停） */
void BenchDiag_Exit(BenchDiag *bd);

/* 串口/远程受控点动指令：须已处于诊断模式（step != BENCH_OFF）才生效。
 * motor_mask: BENCH_MASK_* 位掩码；dir: >0 正转，<0 反转，0 立刻停机；
 * duty_override: 0 表示用默认 test_duty，否则钳位至 [1, test_duty]；
 * pulse_override_ms: 0 表示用默认 pulse_ms，否则钳位至 [100, pulse_ms]。
 * 返回 1 表示已受理，0 表示未进入诊断模式或参数非法。 */
uint8_t BenchDiag_Command(BenchDiag *bd, uint32_t now, uint8_t motor_mask,
                          int8_t dir, uint8_t duty_override, uint32_t pulse_override_ms);

/* 刷新串口通信心跳时间（不延长单次 pulse_ms 上限） */
void BenchDiag_Heartbeat(BenchDiag *bd, uint32_t now);

/* 立刻停止当前点动（保持诊断模式，电机输出清零） */
void BenchDiag_StopMotors(BenchDiag *bd);

/* 每控制周期更新：传入按键事件，输出 4 个独立电机的占空比 motor_out[0..3]（A,B,C,D）；
 * 返回当前所处诊断步骤（返回 BENCH_OFF 表示已退出诊断）。 */
BenchStep BenchDiag_Update(BenchDiag *bd, uint32_t now, KeyEvent evt, int8_t motor_out[4]);

/* 返回当前诊断步骤的 16 字符以内提示文本（方便 OLED 显示） */
const char *BenchDiag_StepText(BenchStep step);

#endif
