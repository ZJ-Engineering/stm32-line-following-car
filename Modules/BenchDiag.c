#include "BenchDiag.h"
#include <string.h>

void BenchDiag_Init(BenchDiag *bd, uint8_t test_duty, uint32_t pulse_ms)
{
    if(!bd) return;
    memset(bd, 0, sizeof(*bd));
    bd->test_duty = (test_duty == 0U || test_duty > 50U) ? 25U : test_duty;
    bd->pulse_ms  = (pulse_ms == 0UL || pulse_ms > 3000UL) ? 1200UL : pulse_ms;
    bd->active_pulse_ms = bd->pulse_ms;
    bd->comm_timeout_ms = 1500UL;
    bd->step = BENCH_OFF;
}

void BenchDiag_SetCommTimeout(BenchDiag *bd, uint32_t timeout_ms)
{
    if(!bd) return;
    bd->comm_timeout_ms = (timeout_ms > 5000UL) ? 5000UL : timeout_ms;
}

void BenchDiag_StopMotors(BenchDiag *bd)
{
    if(!bd) return;
    bd->motor_on = 0U;
    bd->active_duty = 0;
    bd->target_mask = 0U;
    bd->remote_mode = 0U;
}

void BenchDiag_Enter(BenchDiag *bd, uint32_t now)
{
    if(!bd) return;
    bd->step = BENCH_SENSORS;
    BenchDiag_StopMotors(bd);
    bd->motor_since = now;
    bd->last_cmd_ms = now;
}

void BenchDiag_Exit(BenchDiag *bd)
{
    if(!bd) return;
    bd->step = BENCH_OFF;
    BenchDiag_StopMotors(bd);
}

uint8_t BenchDiag_Command(BenchDiag *bd, uint32_t now, uint8_t motor_mask,
                          int8_t dir, uint8_t duty_override, uint32_t pulse_override_ms)
{
    uint8_t duty;
    uint32_t pulse;
    if(!bd || bd->step == BENCH_OFF) return 0U;

    bd->last_cmd_ms = now;
    if(dir == 0 || (motor_mask & 0x0FU) == 0U)
    {
        BenchDiag_StopMotors(bd);
        return (dir == 0) ? 1U : 0U;
    }

    duty = (duty_override == 0U) ? bd->test_duty : duty_override;
    if(duty > bd->test_duty) duty = bd->test_duty;

    pulse = (pulse_override_ms == 0UL) ? bd->pulse_ms : pulse_override_ms;
    if(pulse < 100UL) pulse = 100UL;
    if(pulse > bd->pulse_ms) pulse = bd->pulse_ms;

    bd->step = BENCH_REMOTE;
    bd->target_mask = (uint8_t)(motor_mask & 0x0FU);
    bd->active_duty = (dir > 0) ? (int8_t)duty : (int8_t)(-(int8_t)duty);
    bd->active_pulse_ms = pulse;
    bd->motor_since = now;
    bd->motor_on = 1U;
    bd->remote_mode = 1U;
    return 1U;
}

void BenchDiag_Heartbeat(BenchDiag *bd, uint32_t now)
{
    if(!bd || bd->step == BENCH_OFF) return;
    bd->last_cmd_ms = now;
}

BenchStep BenchDiag_Update(BenchDiag *bd, uint32_t now, KeyEvent evt, int8_t motor_out[4])
{
    uint8_t i;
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
        if(bd->step == BENCH_MOTOR_D || bd->step == BENCH_REMOTE) bd->step = BENCH_SENSORS;
        else bd->step = (BenchStep)(bd->step + 1);

        if(bd->step >= BENCH_MOTOR_A && bd->step <= BENCH_MOTOR_D)
        {
            uint8_t idx = (uint8_t)(bd->step - BENCH_MOTOR_A);
            bd->motor_on = 1U;
            bd->remote_mode = 0U;
            bd->target_mask = (uint8_t)(1U << idx);
            bd->active_duty = (int8_t)bd->test_duty;
            bd->active_pulse_ms = bd->pulse_ms;
            bd->motor_since = now;
        }
        else
        {
            BenchDiag_StopMotors(bd);
        }
    }
    /* K2 短按：在某个电机步骤下重新点动一次脉冲 */
    else if(evt == KEY_DOWN_SHORT && bd->step >= BENCH_MOTOR_A && bd->step <= BENCH_MOTOR_D)
    {
        uint8_t idx = (uint8_t)(bd->step - BENCH_MOTOR_A);
        bd->motor_on = 1U;
        bd->remote_mode = 0U;
        bd->target_mask = (uint8_t)(1U << idx);
        bd->active_duty = (int8_t)bd->test_duty;
        bd->active_pulse_ms = bd->pulse_ms;
        bd->motor_since = now;
    }

    /* 点动持续时长上限自动停转保护 */
    if(bd->motor_on && (uint32_t)(now - bd->motor_since) >= bd->active_pulse_ms)
    {
        BenchDiag_StopMotors(bd);
    }

    /* 串口受控点动通信超时自动停转保护 */
    if(bd->motor_on && bd->remote_mode && bd->comm_timeout_ms > 0UL &&
       (uint32_t)(now - bd->last_cmd_ms) >= bd->comm_timeout_ms)
    {
        BenchDiag_StopMotors(bd);
    }

    if(bd->motor_on && motor_out)
    {
        for(i = 0U; i < 4U; i++)
        {
            if(bd->target_mask & (1U << i)) motor_out[i] = bd->active_duty;
        }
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
        case BENCH_REMOTE:  return "DIAG: SERIAL";
        default:            return "DIAG: OFF";
    }
}
