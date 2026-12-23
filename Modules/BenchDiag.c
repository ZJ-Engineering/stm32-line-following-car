#include "BenchDiag.h"
#include <string.h>

void BenchDiag_Init(BenchDiag *bd, uint8_t test_duty, uint32_t pulse_ms)
{
    if(!bd) return;
    memset(bd, 0, sizeof(*bd));
    bd->test_duty = (test_duty == 0U || test_duty > 60U) ? 25U : test_duty;
    bd->pulse_ms  = (pulse_ms == 0UL || pulse_ms > 5000UL) ? 1500UL : pulse_ms;
    bd->step = BENCH_OFF;
}

void BenchDiag_Enter(BenchDiag *bd, uint32_t now)
{
    if(!bd) return;
    bd->step = BENCH_SENSORS;
    bd->motor_on = 0U;
    bd->motor_since = now;
}

void BenchDiag_Exit(BenchDiag *bd)
{
    if(!bd) return;
    bd->step = BENCH_OFF;
    bd->motor_on = 0U;
}

BenchStep BenchDiag_Update(BenchDiag *bd, uint32_t now, KeyEvent evt, int8_t motor_out[4])
{
    if(motor_out)
    {
        motor_out[0] = motor_out[1] = motor_out[2] = motor_out[3] = 0;
    }
    if(!bd || bd->step == BENCH_OFF) return BENCH_OFF;

    /* 双键急停或长按 K2：立刻停转全部电机并退出诊断 */
    if(evt == KEY_BOTH_SHORT || evt == KEY_DOWN_LONG)
    {
        BenchDiag_Exit(bd);
        return BENCH_OFF;
    }

    /* K1 短按：依次循环切换 灰度 -> A左前 -> B右前 -> C左后 -> D右后 -> 灰度 */
    if(evt == KEY_UP_SHORT)
    {
        if(bd->step == BENCH_MOTOR_D) bd->step = BENCH_SENSORS;
        else bd->step = (BenchStep)(bd->step + 1);

        if(bd->step >= BENCH_MOTOR_A && bd->step <= BENCH_MOTOR_D)
        {
            bd->motor_on = 1U;
            bd->motor_since = now;
        }
        else
        {
            bd->motor_on = 0U;
        }
    }
    /* K2 短按：在某个电机步骤下重新点动一次脉冲 */
    else if(evt == KEY_DOWN_SHORT && bd->step >= BENCH_MOTOR_A && bd->step <= BENCH_MOTOR_D)
    {
        bd->motor_on = 1U;
        bd->motor_since = now;
    }

    /* 点动超时自动停转保护 */
    if(bd->motor_on && (uint32_t)(now - bd->motor_since) >= bd->pulse_ms)
    {
        bd->motor_on = 0U;
    }

    if(bd->motor_on && motor_out && bd->step >= BENCH_MOTOR_A && bd->step <= BENCH_MOTOR_D)
    {
        uint8_t idx = (uint8_t)(bd->step - BENCH_MOTOR_A);
        motor_out[idx] = (int8_t)bd->test_duty;
    }
    return bd->step;
}

const char *BenchDiag_StepText(BenchStep step)
{
    switch(step)
    {
        case BENCH_SENSORS: return "DIAG: 7 SENSORS";
        case BENCH_MOTOR_A: return "DIAG: A L-FRONT";
        case BENCH_MOTOR_B: return "DIAG: B R-FRONT";
        case BENCH_MOTOR_C: return "DIAG: C L-REAR";
        case BENCH_MOTOR_D: return "DIAG: D R-REAR";
        default:            return "DIAG: OFF";
    }
}
