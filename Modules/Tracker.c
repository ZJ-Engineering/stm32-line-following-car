#include "Tracker.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

static PID_Config Tracker_DefaultPIDConfig(void)
{
    PID_Config config = {
        TRACK_PID_KP, TRACK_PID_KI, TRACK_PID_KD,
        TRACK_PID_I_LIMIT, TRACK_PID_I_WINDOW, TRACK_PID_D_FILTER_MS,
        TRACK_CONTROL_PERIOD_MS, TRACK_PID_MAX_INTERVAL_MS
    };
    return config;
}

void Tracker_Init(Tracker *t, uint32_t now)
{
    memset(t, 0, sizeof(*t));
    t->pid_config = Tracker_DefaultPIDConfig();
    Tracker_Reset(t, now);
}

void Tracker_Reset(Tracker *t, uint32_t now)
{
    if(t->pid_config.nominal_period_ms == 0UL)
        t->pid_config = Tracker_DefaultPIDConfig();
    PID_Init(&t->tracking_pid, &t->pid_config);
    t->pid_clock_ready = 0;
    t->last_pid_tick = 0;
    t->output_left = t->output_right = 0;
    t->last_direction = 0;
    t->lost_active = t->black_active = t->stopped = 0;
    t->lost_since = t->black_since = 0;
    t->wide_since = t->branch_since = 0;
    t->wide_active = t->branch_active = t->line_seen = 0;
    t->branch_direction = 0;
    t->last_normal_error = t->gap_left = t->gap_right = 0;
    t->stop_reason = TRACK_STOP_NONE;
    t->previous_status = TRACKING_STRAIGHT;
    t->started = t->start_pending = t->start_clock_ready = 0;
    t->clear_pending = t->recovery_active = t->ambiguous_active = t->control_clock_ready = 0;
    t->start_since = t->start_wait_since = t->clear_since = t->recovery_since = t->ambiguous_since = 0;
    t->control_tick = t->control_interval = 0;
    t->tracking_phase = TRACK_PHASE_WAIT_LINE;
    t->phase_since = now;
}

uint8_t Tracker_SetPIDGains(Tracker *t, float kp, float ki, float kd)
{
    if(!t) return 0U;
    if(!isfinite(kp) || !isfinite(ki) || !isfinite(kd)) return 0U;
    if(kp < 0.0f || kp > 5.0f || ki < 0.0f || ki > 5.0f || kd < 0.0f || kd > 0.5f) return 0U;
    if(t->pid_config.nominal_period_ms == 0UL)
        t->pid_config = Tracker_DefaultPIDConfig();
    t->pid_config.kp = kp;
    t->pid_config.ki = ki;
    t->pid_config.kd = kd;
    /* 参数更新后必须重置 PID 历史积分与微分滤波状态，避免旧误差突跳 */
    PID_Init(&t->tracking_pid, &t->pid_config);
    t->pid_clock_ready = 0;
    return 1U;
}

void Tracker_GetPIDGains(const Tracker *t, float *kp, float *ki, float *kd)
{
    PID_Config cfg = (t && t->pid_config.nominal_period_ms != 0UL) ?
                     t->pid_config : Tracker_DefaultPIDConfig();
    if(kp) *kp = cfg.kp;
    if(ki) *ki = cfg.ki;
    if(kd) *kd = cfg.kd;
}

void Tracker_ResetPIDDefaults(Tracker *t)
{
    if(!t) return;
    t->pid_config = Tracker_DefaultPIDConfig();
    PID_Init(&t->tracking_pid, &t->pid_config);
    t->pid_clock_ready = 0;
}

static void ResetTrackingPID(Tracker *t)
{
    PID_Reset(&t->tracking_pid);
    t->pid_clock_ready = 0;
}

TrackingDiagnostics Tracker_Diagnostics(const Tracker *t, const Line7 *line, uint32_t now)
{
    TrackingDiagnostics result;
    result.phase = t->tracking_phase;
    result.raw_pattern = line->raw_pattern;
    result.filtered_pattern = line->pattern;
    result.selected_pattern = Line7_Trunk(result.filtered_pattern);
    result.confidence = Line7_Confidence(line);
    result.control_interval_ms = t->control_interval;
    result.phase_time_ms = (uint32_t)(now - t->phase_since);
    result.left_pwm = (int8_t)t->output_left;
    result.right_pwm = (int8_t)t->output_right;
    return result;
}

static int16_t ClampSpeed(int16_t speed)
{
    if(speed < 0) return 0;
    if(speed > 100) return 100;
    return speed;
}

static int16_t SlewSpeed(const Tracker *t, int16_t target, int16_t previous)
{
    uint32_t elapsed = t->control_interval;
    int16_t step;
    /* Scale with actual elapsed time, but do not turn a long stall into a jump. */
    if(elapsed > TRACK_CONTROL_PERIOD_MS * 3UL) elapsed = TRACK_CONTROL_PERIOD_MS * 3UL;
    step = (int16_t)((target < previous ? TRACK_DECEL_STEP : TRACK_SPEED_STEP) *
                     elapsed / TRACK_CONTROL_PERIOD_MS);
    if(target > previous + step) return previous + step;
    if(target < previous - step) return previous - step;
    return target;
}

static void SetPhase(Tracker *t, TrackingPhase phase, uint32_t now)
{
    if(phase != t->tracking_phase) { t->tracking_phase = phase; t->phase_since = now; }
}

static void RecordStatus(Tracker *t, TrackingStatus status, uint32_t elapsed)
{
    t->stats.total_time += elapsed;
    if(status == TRACKING_STRAIGHT) t->stats.straight_time += elapsed;
    if(elapsed > t->stats.max_control_interval_ms) t->stats.max_control_interval_ms = elapsed;
    if(status != t->previous_status)
    {
        if(status == TRACKING_ALL_WHITE) t->stats.line_lost_count++;
        else if(status == TRACKING_AMBIGUOUS) t->stats.ambiguous_count++;
        else if(status == TRACKING_CROSS_ROAD) t->stats.crossroad_count++;
        else if(status == TRACKING_LEFT_SHARP || status == TRACKING_RIGHT_SHARP ||
                status == TRACKING_LEFT_90 || status == TRACKING_RIGHT_90) t->stats.sharp_turn_count++;
        else if(status != TRACKING_STRAIGHT && status != TRACKING_ALL_BLACK) t->stats.turn_count++;
    }
    t->previous_status = status;
}

static uint8_t TrustedLine(const Line7 *line, TrackingStatus status, uint8_t pattern)
{
    return status != TRACKING_ALL_WHITE && status != TRACKING_ALL_BLACK &&
           status != TRACKING_CROSS_ROAD && status != TRACKING_AMBIGUOUS &&
           Line7_Count(Line7_Trunk(pattern)) <= 3 && line->raw_pattern == pattern &&
           Line7_Confidence(line) >= 66;
}

void Tracker_Update(Tracker *t, const Line7 *line, uint32_t now,
                    uint8_t base_speed, int8_t *left_speed, int8_t *right_speed)
{
    TrackingStatus status = Line7_Status(line->pattern);
    uint8_t pattern = line->pattern;
    uint8_t trusted = TrustedLine(line, status, pattern);
    uint8_t immediate = 0, branch_hold = 0, duty;
    int16_t left = 0, right = 0, error, correction, cruise, limit;
    TrackingPhase phase = TRACK_PHASE_FOLLOW;

    if(left_speed == 0 || right_speed == 0) return;
    if(base_speed > 100) base_speed = 100;
    duty = base_speed;
    t->control_interval = t->control_clock_ready ? (uint32_t)(now - t->control_tick) : 0;
    t->control_tick = now;
    t->control_clock_ready = 1;
    if(t->stopped || base_speed == 0)
    {
        ResetTrackingPID(t);
        phase = TRACK_PHASE_STOPPED;
        immediate = 1;
        goto output;
    }
    RecordStatus(t, status, t->control_interval);

    /* Arming requires a real narrow line, never a disconnected pull-up board or
       a broad black patch. The driver remains stopped throughout confirmation. */
    if(!t->started)
    {
        if(!t->start_clock_ready) { t->start_clock_ready = 1; t->start_wait_since = now; }
        if(trusted)
        {
            if(!t->start_pending) { t->start_pending = 1; t->start_since = now; }
            if((uint32_t)(now - t->start_since) >= TRACK_START_CONFIRM_MS)
            {
                t->started = 1;
                t->recovery_active = 1;
                t->recovery_since = now;
            }
        }
        else t->start_pending = 0;
        if(!t->started)
        {
            if((uint32_t)(now - t->start_wait_since) >= TRACK_START_TIMEOUT_MS)
            {
                t->stopped = 1;
                t->stop_reason = TRACK_STOP_START_TIMEOUT;
            }
            phase = t->stopped ? TRACK_PHASE_STOPPED : TRACK_PHASE_WAIT_LINE;
            immediate = 1;
            ResetTrackingPID(t);
            goto output;
        }
    }

    /* An uncertain episode ends only after continuous trusted observations.
       One or two noise frames cannot buy another complete search timeout. */
    if(status == TRACKING_ALL_WHITE && !t->lost_active)
    {
        t->lost_active = 1;
        t->lost_since = now;
        t->gap_left = t->output_left * 75 / 100;
        t->gap_right = t->output_right * 75 / 100;
    }
    if(status == TRACKING_CROSS_ROAD && !t->wide_active)
    {
        t->wide_active = 1;
        t->wide_since = now;
    }
    if(status == TRACKING_AMBIGUOUS && !t->ambiguous_active)
    {
        t->ambiguous_active = 1;
        t->ambiguous_since = now;
    }
    if(t->lost_active || t->wide_active || t->ambiguous_active)
    {
        if(trusted)
        {
            if(!t->clear_pending) { t->clear_pending = 1; t->clear_since = now; }
            if((uint32_t)(now - t->clear_since) >= TRACK_REACQUIRE_CONFIRM_MS)
            {
                if(t->lost_active) t->stats.recovery_count++;
                t->lost_active = t->wide_active = t->ambiguous_active = t->clear_pending = 0;
                t->recovery_active = 1;
                t->recovery_since = now;
                ResetTrackingPID(t);
            }
        }
        else t->clear_pending = 0;
    }
    else t->clear_pending = 0;

    if(t->lost_active && (uint32_t)(now - t->lost_since) >= TRACK_LOST_TIMEOUT_MS)
    { t->stopped = 1; t->stop_reason = TRACK_STOP_LOST; }
    else if(t->wide_active && (uint32_t)(now - t->wide_since) >= TRACK_WIDE_TIMEOUT_MS)
    { t->stopped = 1; t->stop_reason = TRACK_STOP_WIDE_TIMEOUT; }
    else if(t->ambiguous_active && (uint32_t)(now - t->ambiguous_since) >= TRACK_AMBIGUOUS_TIMEOUT_MS)
    { t->stopped = 1; t->stop_reason = TRACK_STOP_UNCERTAIN; }
    if(t->stopped)
    {
        phase = TRACK_PHASE_STOPPED;
        immediate = 1;
        ResetTrackingPID(t);
        goto output;
    }
    if(t->recovery_active && (uint32_t)(now - t->recovery_since) >= TRACK_RECOVERY_MS)
        t->recovery_active = 0;
    if(t->recovery_active) duty = (uint8_t)(base_speed * TRACK_RECOVERY_PERCENT / 100);
    if(line->raw_pattern != pattern && duty > base_speed * TRACK_RECOVERY_PERCENT / 100)
        duty = (uint8_t)(base_speed * TRACK_RECOVERY_PERCENT / 100);
    if(t->clear_pending) duty = (uint8_t)(base_speed * TRACK_REACQUIRE_PERCENT / 100);
    if(status == TRACKING_ALL_WHITE || status == TRACKING_ALL_BLACK ||
       status == TRACKING_CROSS_ROAD || status == TRACKING_AMBIGUOUS)
        t->branch_active = 0;

    if(status == TRACKING_ALL_BLACK)
    {
        if(!t->black_active) { t->black_active = 1; t->black_since = now; }
        if((uint32_t)(now - t->black_since) >= TRACK_BLACK_CONFIRM_MS)
        { t->stopped = 1; t->stop_reason = TRACK_STOP_LINE; }
        ResetTrackingPID(t);
        phase = TRACK_PHASE_STOPPED;
        immediate = 1;
    }
    else if(status == TRACKING_ALL_WHITE)
    {
        t->black_active = 0;
        ResetTrackingPID(t);
        if(t->line_seen && (uint32_t)(now - t->lost_since) < TRACK_GAP_BRIDGE_MS)
        {
            left = t->gap_left;
            right = t->gap_right;
            phase = TRACK_PHASE_GAP;
        }
        else
        {
            int16_t search = base_speed * 65 / 100;
            if(t->last_direction > 0) right = search;
            else if(t->last_direction < 0) left = search;
            phase = TRACK_PHASE_SEARCH;
        }
        immediate = 1;
    }
    else if(status == TRACKING_AMBIGUOUS)
    {
        /* A symmetric split is not proof of a centred trunk. Keep a brief slow
           heading; never average absent centre probes into a fast straight. */
        left = right = base_speed * TRACK_AMBIGUOUS_PERCENT / 100;
        t->black_active = 0;
        phase = TRACK_PHASE_AMBIGUOUS;
        ResetTrackingPID(t);
    }
    else if(status == TRACKING_CROSS_ROAD)
    {
        left = right = duty * 75 / 100;
        t->black_active = 0;
        phase = TRACK_PHASE_CROSS;
        ResetTrackingPID(t);
    }
    else
    {
        t->black_active = 0;
        error = Line7_Error(pattern);
        if((pattern & 8U) && Line7_Count(pattern) >= 3 && abs(error) >= 30 &&
           t->line_seen && (abs(t->last_normal_error) <= 20 || t->branch_active))
        {
            int8_t direction = error > 0 ? 1 : -1;
            if(!t->branch_active || direction != t->branch_direction)
            { t->branch_active = 1; t->branch_direction = direction; t->branch_since = now; }
            branch_hold = (uint32_t)(now - t->branch_since) < TRACK_BRANCH_CONFIRM_MS;
        }
        else t->branch_active = 0;

        if(branch_hold)
        {
            left = right = duty * 80 / 100;
            phase = TRACK_PHASE_BRANCH;
            ResetTrackingPID(t);
        }
        else if(status == TRACKING_LEFT_90 || status == TRACKING_LEFT_SHARP)
        {
            left = (int16_t)(duty * TRACK_SHARP_INNER_PERCENT / 100);
            right = duty;
            ResetTrackingPID(t);
        }
        else if(status == TRACKING_RIGHT_90 || status == TRACKING_RIGHT_SHARP)
        {
            left = duty;
            right = (int16_t)(duty * TRACK_SHARP_INNER_PERCENT / 100);
            ResetTrackingPID(t);
        }
        else
        {
            float pid_output;
            uint32_t dt_ms = t->pid_clock_ready ? (uint32_t)(now - t->last_pid_tick) : TRACK_CONTROL_PERIOD_MS;
            cruise = (int16_t)(duty - abs(error) * duty / 300);
            pid_output = PID_Compute(&t->tracking_pid, (float)error, dt_ms, (float)cruise);
            correction = (int16_t)(pid_output >= 0.0f ? pid_output + 0.5f : pid_output - 0.5f);
            t->last_pid_tick = now;
            t->pid_clock_ready = 1;
            limit = duty + 15;
            if(limit > 100) limit = 100;
            left = ClampSpeed(cruise - correction);
            right = ClampSpeed(cruise + correction);
            if(left > limit) left = limit;
            if(right > limit) right = limit;
        }
        if(t->clear_pending) { phase = TRACK_PHASE_REACQUIRE; ResetTrackingPID(t); }
        else if(t->recovery_active) phase = TRACK_PHASE_RECOVER;
        if(!branch_hold && !t->clear_pending)
        {
            t->line_seen = 1;
            t->last_normal_error = error;
            if(error > 10) t->last_direction = 1;
            else if(error < -10) t->last_direction = -1;
        }
    }
output:
    left = ClampSpeed(left);
    right = ClampSpeed(right);
    t->output_left = immediate || left == 0 ? left : SlewSpeed(t, left, t->output_left);
    t->output_right = immediate || right == 0 ? right : SlewSpeed(t, right, t->output_right);
    SetPhase(t, phase, now);
    *left_speed = (int8_t)t->output_left;
    *right_speed = (int8_t)t->output_right;
}

