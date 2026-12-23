#ifndef CAR_PID_H
#define CAR_PID_H

#include <stdint.h>

/* Continuous-time units: output = Kp*e + Ki*integral(e dt) + Kd*de/dt.
   Time is measured in seconds, error in sensor position units (-100..100),
   and output in PWM percentage points. */
typedef struct {
    float kp;
    float ki;
    float kd;
    float integral_limit;       /* Maximum absolute I contribution, PWM points. */
    float integration_window;   /* Clear I outside this absolute error. */
    uint32_t derivative_filter_ms;
    uint32_t nominal_period_ms;
    uint32_t max_interval_ms;
} PID_Config;

typedef struct {
    PID_Config config;
    float p_term;
    float i_term;
    float d_term;
    float previous_error;
    float output;
    uint8_t derivative_ready;
} PID_Controller;

void PID_Init(PID_Controller *pid, const PID_Config *config);
void PID_Reset(PID_Controller *pid);
/* dt_ms=0 does not advance state; an excessive gap restarts I/D.
   output_limit is a nonnegative, symmetric limit for this control step.
   Nonfinite inputs, configuration or arithmetic reset state and return zero correction. */
float PID_Compute(PID_Controller *pid, float error, uint32_t dt_ms, float output_limit);

#endif
