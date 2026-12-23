#include "PID.h"
#include <float.h>

static int PID_Finite(float v)
{
    return v == v && v <= FLT_MAX && v >= -FLT_MAX;
}

static int PID_ConfigValid(const PID_Config *c)
{
    return PID_Finite(c->kp) && PID_Finite(c->ki) && PID_Finite(c->kd) &&
           PID_Finite(c->integral_limit) && PID_Finite(c->integration_window);
}

static float PID_Clamp(float value, float limit)
{
    if(value > limit) return limit;
    if(value < -limit) return -limit;
    return value;
}

void PID_Reset(PID_Controller *pid)
{
    if(pid == 0) return;
    pid->p_term = pid->i_term = pid->d_term = 0.0f;
    pid->previous_error = pid->output = 0.0f;
    pid->derivative_ready = 0;
}

void PID_Init(PID_Controller *pid, const PID_Config *config)
{
    if(pid == 0 || config == 0) return;
    pid->config = *config;
    if(pid->config.nominal_period_ms == 0) pid->config.nominal_period_ms = 10;
    if(pid->config.max_interval_ms < pid->config.nominal_period_ms)
        pid->config.max_interval_ms = pid->config.nominal_period_ms;
    if(pid->config.integral_limit < 0.0f) pid->config.integral_limit = 0.0f;
    if(pid->config.integration_window < 0.0f) pid->config.integration_window = 0.0f;
    PID_Reset(pid);
}

float PID_Compute(PID_Controller *pid, float error, uint32_t dt_ms, float output_limit)
{
    float dt, alpha, derivative, candidate_i, candidate_output, integral_limit;
    if(pid == 0) return 0.0f;
    if(!PID_Finite(output_limit) || output_limit <= 0.0f || !PID_Finite(error) || !PID_ConfigValid(&pid->config))
    {
        PID_Reset(pid);
        return 0.0f;
    }
    if(dt_ms == 0) return PID_Clamp(pid->output, output_limit);
    if(dt_ms > pid->config.max_interval_ms)
    {
        /* Never integrate a long scheduler pause or differentiate stale error. */
        PID_Reset(pid);
        dt_ms = pid->config.nominal_period_ms;
    }
    dt = (float)dt_ms / 1000.0f;

    /* P: present line-position error. */
    pid->p_term = pid->config.kp * error;
    if(!PID_Finite(pid->p_term)) { PID_Reset(pid); return 0.0f; }

    /* D: rate of error change, low-pass filtered to soften digital sensor steps. */
    if(pid->derivative_ready)
    {
        derivative = pid->config.kd * (error - pid->previous_error) / dt;
        alpha = (float)dt_ms / ((float)pid->config.derivative_filter_ms + (float)dt_ms);
        if(!PID_Finite(derivative)) { PID_Reset(pid); return 0.0f; }
        pid->d_term += alpha * (derivative - pid->d_term);
        if(!PID_Finite(pid->d_term)) { PID_Reset(pid); return 0.0f; }
    }
    else pid->d_term = 0.0f;

    /* I: accumulate only on ordinary bends/straight tracking; cap the I term. */
    integral_limit = pid->config.integral_limit;
    if(integral_limit > output_limit) integral_limit = output_limit;
    pid->i_term = PID_Clamp(pid->i_term, integral_limit);
    if(error > pid->config.integration_window || error < -pid->config.integration_window)
    {
        pid->i_term = 0.0f;
        candidate_i = 0.0f;
    }
    else
    {
        candidate_i = pid->i_term + pid->config.ki * error * dt;
        if(!PID_Finite(candidate_i)) { PID_Reset(pid); return 0.0f; }
        candidate_i = PID_Clamp(candidate_i, integral_limit);
    }

    /* Conditional integration: do not accumulate farther into output saturation.
       Opposite-sign error is allowed to unwind the integral. */
    candidate_output = pid->p_term + candidate_i + pid->d_term;
    if(!PID_Finite(candidate_output)) { PID_Reset(pid); return 0.0f; }
    if(!((candidate_output > output_limit && error > 0.0f) ||
         (candidate_output < -output_limit && error < 0.0f)))
        pid->i_term = candidate_i;

    candidate_output = pid->p_term + pid->i_term + pid->d_term;
    if(!PID_Finite(candidate_output)) { PID_Reset(pid); return 0.0f; }
    pid->output = PID_Clamp(candidate_output, output_limit);
    pid->previous_error = error;
    pid->derivative_ready = 1;
    return pid->output;
}
