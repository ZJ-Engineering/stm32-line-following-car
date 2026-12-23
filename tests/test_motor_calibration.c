/* Non-default calibration: verify the real driver, including zero and reverse. */
#include <assert.h>
#include <stdio.h>
#include "stm32f10x.h"
GPIO_TypeDef test_ports[3];
TIM_TypeDef test_timers[2];
#include "../Hardware/PWM.c"
#include "../Hardware/motor.c"
int main(void)
{
    int speed;
    Motor_Init();
    Motor_SetAllSpeed(50);
    /* gain A=80%, B=120%; min C=20%, D=30%, gain C/D=100%. */
    assert(TIM2->ccr[2] == 40);
    assert(TIM1->ccr[0] == 60);
    assert(TIM2->ccr[3] == 60);
    assert(TIM1->ccr[3] == 65);
    for(speed = 1; speed <= 100; speed++)
    {
        uint16_t positive;
        Motor_SetSpeed(MOTOR_C, (int8_t)speed);
        positive = TIM2->ccr[3];
        assert(positive >= 20 && positive <= 100);
        Motor_SetSpeed(MOTOR_C, (int8_t)-speed);
        assert(TIM2->ccr[3] == positive);
    }
    Motor_SetAllSpeed(100);
    assert(TIM1->ccr[0] == 100); /* Gain cannot overflow PWM. */
    Motor_SetAllSpeed(0);
    assert(TIM1->ccr[0] == 0 && TIM1->ccr[3] == 0);
    assert(TIM2->ccr[2] == 0 && TIM2->ccr[3] == 0);
    Motor_SetSpeed((MotorID)99, 50); /* Invalid ID cannot index calibration arrays. */
    assert(TIM2->ccr[2] == 0);
    puts("PASS: non-default per-wheel gain/minimum, reverse symmetry, zero brake and bounds");
    return 0;
}
