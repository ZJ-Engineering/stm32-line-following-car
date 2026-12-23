#include "ContestCombos.h"
#include <string.h>

/* ==================== 组合 ①：路线执行器实现 ==================== */

static void RouteRunner_EnterStep(RouteRunner *rr, const Step *step, uint32_t now)
{
    const TurnConfig cfg90  = TURN_CONFIG_90_SKID;
    const TurnConfig cfg180 = TURN_CONFIG_180_UTURN;

    switch(step->action)
    {
        case ROUTE_ACT_PASS_MARKS:
            Tracker_Reset(&rr->tracker, now);
            /* 命中确认 10 ms、离开回窄线确认 30 ms、两次路口最小锁定期 250 ms（防同一路口重复计数） */
            Marker_Init(&rr->marker, 10UL, 30UL, 250UL);
            rr->target_marks = (step->value > 0) ? (uint16_t)step->value : 1U;
            break;

        case ROUTE_ACT_TURN:
            if(step->value >= 2 || step->value <= -2)
            {
                Turn_StartUturn(&rr->turn, &cfg180, (step->value > 0) ? 1 : -1, now);
            }
            else
            {
                Turn_Start(&rr->turn, &cfg90, (step->value >= 0) ? 1 : -1, now);
            }
            break;

        case ROUTE_ACT_HOLD_WAIT:
        default:
            /* 到点停稳提示 2 声 */
            Pulse_Start(&rr->beep, now, 60U, 60U, 2U);
            break;
    }
}

void RouteRunner_Start(RouteRunner *rr, const Step *table, uint16_t count,
                       uint8_t cruise_pwm, uint32_t now)
{
    if(!rr) return;
    memset(rr, 0, sizeof(*rr));
    rr->cruise_pwm = (cruise_pwm == 0U || cruise_pwm > 100U) ? 50U : cruise_pwm;
    Line7_Init(&rr->line);
    Tracker_Init(&rr->tracker, now);
    Stopwatch_Start(&rr->watch, now);
    Pulse_Start(&rr->beep, now, 0U, 0U, 0U);
    Steps_Start(&rr->steps, table, count, now);
}

StepsState RouteRunner_Tick(RouteRunner *rr, uint32_t now, uint8_t raw_bits,
                            uint8_t emergency, int8_t *left_pwm, int8_t *right_pwm,
                            uint8_t *beep_on)
{
    const Step *cur;
    uint8_t bits, done = 0U, abort_run = (uint8_t)(emergency != 0U);
    int8_t l = 0, r = 0;

    if(left_pwm)  *left_pwm = 0;
    if(right_pwm) *right_pwm = 0;
    if(!rr)
    {
        if(beep_on) *beep_on = 0U;
        return STEPS_ABORTED;
    }

    Line7_Push(&rr->line, raw_bits);
    bits = rr->line.pattern;

    /* 急停具有最高优先级，可在任何步骤（循迹/转向/停等）立即打断 */
    if(abort_run)
    {
        (void)Steps_Update(&rr->steps, now, 0U, 1U);
        Stopwatch_Pause(&rr->watch, now);
        if(beep_on) *beep_on = Pulse_Update(&rr->beep, now);
        return rr->steps.state;
    }

    cur = Steps_Current(&rr->steps);
    if(!cur)
    {
        if(beep_on) *beep_on = Pulse_Update(&rr->beep, now);
        return rr->steps.state;
    }

    if(rr->steps.entered)
    {
        RouteRunner_EnterStep(rr, cur, now);
    }

    switch(cur->action)
    {
        case ROUTE_ACT_PASS_MARKS:
        {
            uint8_t is_junction = (uint8_t)(Line7_JunctionType(bits) != LINE7_JUNCTION_NONE);
            uint8_t is_narrow   = (uint8_t)(bits == 0x08U || bits == 0x0CU || bits == 0x18U);
            Tracker_Update(&rr->tracker, &rr->line, now, rr->cruise_pwm, &l, &r);
            if(Marker_Update(&rr->marker, now, is_junction, is_narrow))
            {
                rr->last_lap_ms = Stopwatch_Lap(&rr->watch, now);
                Pulse_Start(&rr->beep, now, 50U, 50U, 1U);
                if(rr->marker.count >= rr->target_marks)
                {
                    done = 1U;
                    l = r = 0;
                }
            }
            if(rr->tracker.stopped) abort_run = 1U;
            break;
        }
        case ROUTE_ACT_TURN:
        {
            uint8_t departed = (uint8_t)((bits & 0x08U) == 0U);
            uint8_t centered = (uint8_t)(bits == 0x08U || bits == 0x0CU || bits == 0x18U);
            TurnState ts = Turn_Update(&rr->turn, now, departed, centered, &l, &r);
            if(ts == TURN_DONE)
            {
                done = 1U;
                l = r = 0;
            }
            else if(ts == TURN_FAILED)
            {
                abort_run = 1U;
                l = r = 0;
            }
            break;
        }
        case ROUTE_ACT_HOLD_WAIT:
        default:
            l = r = 0;
            break;
    }

    if(Steps_Update(&rr->steps, now, done, abort_run) != STEPS_RUNNING)
    {
        l = r = 0;
        Stopwatch_Pause(&rr->watch, now);
    }

    if(left_pwm)  *left_pwm = l;
    if(right_pwm) *right_pwm = r;
    if(beep_on)   *beep_on = Pulse_Update(&rr->beep, now);
    return rr->steps.state;
}

/* ==================== 组合 ②：定距与无引导线直行实现 ==================== */

void BlindTravel_Start(BlindTravelRunner *bt, const BlindTravelParams *params, uint32_t now,
                       int32_t left_cnt, int32_t right_cnt, float lock_yaw_deg)
{
    const WheelConfig wcfg = WHEEL_CONFIG_DEFAULT;
    TravelConfig tcfg;
    GyroCruiseConfig gcfg;

    if(!bt) return;
    memset(bt, 0, sizeof(*bt));
    if(!params || !params->duration_ms)
    {
        bt->state = BLIND_FAULT;
        return;
    }

    bt->params = *params;
    bt->target_yaw_deg = lock_yaw_deg;
    Stopwatch_Start(&bt->watch, now);

    if(params->mode == BLIND_MODE_TIME_AND_GYRO)
    {
        /* 无编码器定时锁航向模式：复用 GyroCruise，距离明确固定报告为 0 */
        gcfg.base_pwm   = params->open_loop_pwm ? params->open_loop_pwm : 45U;
        gcfg.max_pwm    = 85U;
        gcfg.max_steer  = 30U;
        gcfg.kp         = params->heading_kp > 0.0f ? params->heading_kp : 1.2f;
        gcfg.kd         = params->heading_kd >= 0.0f ? params->heading_kd : 0.08f;
        gcfg.min_run_ms = params->stop_on_line ? params->min_line_ms : (params->duration_ms + 1UL);
        gcfg.confirm_ms = 20UL;
        /* GyroCruise 内部在 min_run_ms < timeout_ms 时才合法；若不踩线停则把 timeout 设大一点并在外层按时正常完成 */
        gcfg.timeout_ms = params->duration_ms + 100UL;
        gcfg.target_mm  = 0UL;
        if(gcfg.min_run_ms >= gcfg.timeout_ms) gcfg.min_run_ms = params->duration_ms;
        GyroCruise_Start(&bt->cruise, &gcfg, lock_yaw_deg, 0UL, now);
        bt->state = (bt->cruise.state == CRUISE_RUNNING) ? BLIND_RUN : BLIND_FAULT;
        return;
    }

    /* 有编码器定距模式（BLIND_MODE_ODOM_AND_GYRO 或 BLIND_MODE_ODOM_ONLY） */
    if(!Odom_InitSigned(&bt->enc[0], now, left_cnt,  params->ppm, 30UL, 120UL, 2500UL) ||
       !Odom_InitSigned(&bt->enc[1], now, right_cnt, params->ppm, 30UL, 120UL, 2500UL))
    {
        bt->state = BLIND_FAULT;
        return;
    }
    WheelPI_Init(&bt->pi[0], &wcfg);
    WheelPI_Init(&bt->pi[1], &wcfg);

    tcfg.target_mm     = params->target_mm;
    tcfg.slow_mm       = params->slow_mm;
    tcfg.max_skew_mm   = 180UL;
    tcfg.timeout_ms    = params->duration_ms;
    tcfg.stall_ms      = 600UL;
    tcfg.cruise_mm_s   = params->cruise_mm_s;
    tcfg.approach_mm_s = params->approach_mm_s;
    Travel_StartFrom(&bt->travel, &tcfg, now, 0UL, 0UL);
    bt->state = (bt->travel.state == TRAVEL_RUN) ? BLIND_RUN : BLIND_FAULT;
}

BlindTravelState BlindTravel_Tick(BlindTravelRunner *bt, uint32_t now,
                                  int32_t left_cnt, int32_t right_cnt,
                                  float current_yaw_deg, float gyro_dps, uint8_t gyro_valid,
                                  uint8_t line_detected,
                                  int8_t *left_pwm, int8_t *right_pwm)
{
    uint32_t dt;
    OdomResult rl, rr;
    uint16_t base_mm_s;
    int32_t steer_mm_s = 0, target_l, target_r;

    if(left_pwm)  *left_pwm = 0;
    if(right_pwm) *right_pwm = 0;
    if(!bt) return BLIND_FAULT;
    if(bt->state != BLIND_RUN) return bt->state;

    bt->elapsed_ms = Stopwatch_Read(&bt->watch, now);

    /* 分支 A：无编码器定时 + 陀螺仪锁航向模式（只报告实测时间 elapsed_ms，reported_mm 始终为 0） */
    if(bt->params.mode == BLIND_MODE_TIME_AND_GYRO)
    {
        Drive d = {0, 0};
        GyroCruiseState gs;
        bt->reported_mm = 0UL;
        if(bt->elapsed_ms >= bt->params.duration_ms)
        {
            Stopwatch_Pause(&bt->watch, now);
            bt->state = BLIND_DONE_TARGET;
            return bt->state;
        }
        gs = GyroCruise_Update(&bt->cruise, now, current_yaw_deg, gyro_dps, gyro_valid,
                               bt->params.stop_on_line ? line_detected : 0U, 0UL, &d);
        if(gs == CRUISE_HIT_LINE)
        {
            Stopwatch_Pause(&bt->watch, now);
            bt->state = BLIND_DONE_HIT_LINE;
            return bt->state;
        }
        if(gs != CRUISE_RUNNING)
        {
            Stopwatch_Pause(&bt->watch, now);
            bt->state = BLIND_FAULT;
            return bt->state;
        }
        if(left_pwm)  *left_pwm = d.left;
        if(right_pwm) *right_pwm = d.right;
        return BLIND_RUN;
    }

    /* 分支 B：有编码器定距模式（叠加可选陀螺仪锁航向与踩线结束） */
    if(bt->params.mode == BLIND_MODE_ODOM_AND_GYRO && !gyro_valid)
    {
        Stopwatch_Pause(&bt->watch, now);
        bt->state = BLIND_FAULT;
        return bt->state;
    }

    dt = now - bt->enc[0].tick;
    rl = Odom_UpdateSigned(&bt->enc[0], now, left_cnt);
    rr = Odom_UpdateSigned(&bt->enc[1], now, right_cnt);

    base_mm_s = Travel_Update(&bt->travel, now, bt->enc[0].mm, bt->enc[1].mm,
                              (uint8_t)(rl != ODOM_ERROR && rr != ODOM_ERROR));
    bt->reported_mm = bt->travel.mm;

    if(bt->travel.state == TRAVEL_DONE)
    {
        Stopwatch_Pause(&bt->watch, now);
        bt->state = BLIND_DONE_TARGET;
        return bt->state;
    }
    if(bt->travel.state != TRAVEL_RUN || base_mm_s == 0U)
    {
        Stopwatch_Pause(&bt->watch, now);
        bt->state = BLIND_FAULT;
        return bt->state;
    }

    /* 可选踩黑线提前结束（屏蔽期过后连续 20 ms 确认） */
    if(bt->params.stop_on_line && bt->elapsed_ms >= bt->params.min_line_ms && line_detected)
    {
        if(!bt->line_pending) { bt->line_pending = 1U; bt->line_since = now; }
        if((uint32_t)(now - bt->line_since) >= 20UL)
        {
            Stopwatch_Pause(&bt->watch, now);
            bt->state = BLIND_DONE_HIT_LINE;
            return bt->state;
        }
    }
    else
    {
        bt->line_pending = 0U;
    }

    if(bt->params.mode == BLIND_MODE_ODOM_AND_GYRO)
    {
        float yaw_err = bt->target_yaw_deg - current_yaw_deg;
        float diff_f  = yaw_err * bt->params.heading_kp - gyro_dps * bt->params.heading_kd;
        if(diff_f > 200.0f)  diff_f = 200.0f;
        if(diff_f < -200.0f) diff_f = -200.0f;
        steer_mm_s = (int32_t)(diff_f >= 0.0f ? (diff_f + 0.5f) : (diff_f - 0.5f));
    }

    target_l = (int32_t)base_mm_s - steer_mm_s;
    target_r = (int32_t)base_mm_s + steer_mm_s;
    if(target_l < 60) target_l = 60;
    if(target_r < 60) target_r = 60;

    if(!bt->pi_primed)
    {
        bt->last_left_pwm  = WheelPI_Feedforward(&bt->pi[0], target_l);
        bt->last_right_pwm = WheelPI_Feedforward(&bt->pi[1], target_r);
        bt->pi_primed = 1U;
    }
    if(rl == ODOM_FRESH && rr == ODOM_FRESH)
    {
        bt->last_left_pwm  = WheelPI_UpdateSigned(&bt->pi[0], target_l, bt->enc[0].signed_mm_s, dt, 1U);
        bt->last_right_pwm = WheelPI_UpdateSigned(&bt->pi[1], target_r, bt->enc[1].signed_mm_s, dt, 1U);
    }
    if(bt->pi[0].fault || bt->pi[1].fault)
    {
        Stopwatch_Pause(&bt->watch, now);
        bt->state = BLIND_FAULT;
        return bt->state;
    }

    if(left_pwm)  *left_pwm  = bt->last_left_pwm;
    if(right_pwm) *right_pwm = bt->last_right_pwm;
    return BLIND_RUN;
}
