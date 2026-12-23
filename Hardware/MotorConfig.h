#ifndef CAR_MOTOR_CONFIG_H
#define CAR_MOTOR_CONFIG_H
/* Per-wheel open-loop calibration. PWM is not measured wheel speed.
   Defaults preserve the existing output exactly. Tune with wheels raised first. */
#ifndef MOTOR_A_GAIN_PERCENT
#define MOTOR_A_GAIN_PERCENT 100
#endif
#ifndef MOTOR_B_GAIN_PERCENT
#define MOTOR_B_GAIN_PERCENT 100
#endif
#ifndef MOTOR_C_GAIN_PERCENT
#define MOTOR_C_GAIN_PERCENT 100
#endif
#ifndef MOTOR_D_GAIN_PERCENT
#define MOTOR_D_GAIN_PERCENT 100
#endif
#ifndef MOTOR_A_MIN_DUTY
#define MOTOR_A_MIN_DUTY 0
#endif
#ifndef MOTOR_B_MIN_DUTY
#define MOTOR_B_MIN_DUTY 0
#endif
#ifndef MOTOR_C_MIN_DUTY
#define MOTOR_C_MIN_DUTY 0
#endif
#ifndef MOTOR_D_MIN_DUTY
#define MOTOR_D_MIN_DUTY 0
#endif
#if MOTOR_A_GAIN_PERCENT < 50 || MOTOR_A_GAIN_PERCENT > 150 || \
    MOTOR_B_GAIN_PERCENT < 50 || MOTOR_B_GAIN_PERCENT > 150 || \
    MOTOR_C_GAIN_PERCENT < 50 || MOTOR_C_GAIN_PERCENT > 150 || \
    MOTOR_D_GAIN_PERCENT < 50 || MOTOR_D_GAIN_PERCENT > 150
#error Motor gain must be in 50..150 percent
#endif
#if MOTOR_A_MIN_DUTY < 0 || MOTOR_A_MIN_DUTY > 50 || \
    MOTOR_B_MIN_DUTY < 0 || MOTOR_B_MIN_DUTY > 50 || \
    MOTOR_C_MIN_DUTY < 0 || MOTOR_C_MIN_DUTY > 50 || \
    MOTOR_D_MIN_DUTY < 0 || MOTOR_D_MIN_DUTY > 50
#error Motor minimum duty must be in 0..50 percent
#endif
#endif
