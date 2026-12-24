#include "stm32f10x.h"
#include "PWM.h"
#include "Motor.h"
#include "MotorConfig.h"
#include <stdlib.h>

// 电机方向控制引脚定义（保持原有定义，详见 Ports/F103/BoardPins.h）
#define MOTOR_A_IN1_PIN    GPIO_Pin_4      // PA4（单块双路模式下代表左路）
#define MOTOR_A_IN2_PIN    GPIO_Pin_5      // PA5
#define MOTOR_B_IN1_PIN    GPIO_Pin_3      // PB3（单块双路模式下代表右路）
#define MOTOR_B_IN2_PIN    GPIO_Pin_4      // PB4
#define MOTOR_C_IN1_PIN    GPIO_Pin_8      // PB8（仅双块四路模式启用）
#define MOTOR_C_IN2_PIN    GPIO_Pin_9      // PB9
#define MOTOR_D_IN1_PIN    GPIO_Pin_12     // PB12（仅双块四路模式启用）
#define MOTOR_D_IN2_PIN    GPIO_Pin_13     // PB13
#define TB6612_1_STBY_PIN  GPIO_Pin_6      // PA6
#define TB6612_2_STBY_PIN  GPIO_Pin_7      // PA7（仅双块四路模式启用）

// 内部变量
static MotorMode current_mode = MODE_ALL_SYNC;

// 初始化所有电机
void Motor_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStructure;

    // 使能GPIOA和GPIOB时钟
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA | RCC_APB2Periph_GPIOB | RCC_APB2Periph_AFIO, ENABLE);
    /* PB3/PB4 are motor direction pins; keep SWD, release JTAG immediately. */
    GPIO_PinRemapConfig(GPIO_Remap_SWJ_JTAGDisable, ENABLE);
#if defined(XC_TB6612_SINGLE_2CH) && XC_TB6612_SINGLE_2CH
    GPIO_ResetBits(GPIOA, TB6612_1_STBY_PIN);
#else
    GPIO_ResetBits(GPIOA, TB6612_1_STBY_PIN | TB6612_2_STBY_PIN);
#endif

    // 配置TB6612使能引脚（始终保留MCU对STBY的故障关断）
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_Out_PP;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_InitStructure.GPIO_Pin = TB6612_1_STBY_PIN;
    GPIO_Init(GPIOA, &GPIO_InitStructure);
#if !(defined(XC_TB6612_SINGLE_2CH) && XC_TB6612_SINGLE_2CH)
    GPIO_InitStructure.GPIO_Pin = TB6612_2_STBY_PIN;
    GPIO_Init(GPIOA, &GPIO_InitStructure);
#endif

    // 配置电机方向控制引脚
    GPIO_InitStructure.GPIO_Pin = MOTOR_A_IN1_PIN | MOTOR_A_IN2_PIN;
    GPIO_Init(GPIOA, &GPIO_InitStructure);
    GPIO_InitStructure.GPIO_Pin = MOTOR_B_IN1_PIN | MOTOR_B_IN2_PIN;
    GPIO_Init(GPIOB, &GPIO_InitStructure);
#if !(defined(XC_TB6612_SINGLE_2CH) && XC_TB6612_SINGLE_2CH)
    GPIO_InitStructure.GPIO_Pin = MOTOR_C_IN1_PIN | MOTOR_C_IN2_PIN;
    GPIO_Init(GPIOB, &GPIO_InitStructure);
    GPIO_InitStructure.GPIO_Pin = MOTOR_D_IN1_PIN | MOTOR_D_IN2_PIN;
    GPIO_Init(GPIOB, &GPIO_InitStructure);
#endif

    // 初始化PWM
    PWM_Init();

    // 初始状态：所有电机刹车，并保持 STBY 拉低禁用（须经上层明确启动才使能驱动）
    Motor_BrakeAll();
    Motor_DisableStandby();
}

void Motor_EnableStandby(void)
{
#if defined(XC_TB6612_SINGLE_2CH) && XC_TB6612_SINGLE_2CH
    GPIO_SetBits(GPIOA, TB6612_1_STBY_PIN);
#else
    GPIO_SetBits(GPIOA, TB6612_1_STBY_PIN | TB6612_2_STBY_PIN);
#endif
}

void Motor_DisableStandby(void)
{
#if defined(XC_TB6612_SINGLE_2CH) && XC_TB6612_SINGLE_2CH
    GPIO_ResetBits(GPIOA, TB6612_1_STBY_PIN);
#else
    GPIO_ResetBits(GPIOA, TB6612_1_STBY_PIN | TB6612_2_STBY_PIN);
#endif
}

uint8_t Motor_IsStandbyEnabled(void)
{
#if defined(XC_TB6612_SINGLE_2CH) && XC_TB6612_SINGLE_2CH
    return (uint8_t)((GPIOA->ODR & TB6612_1_STBY_PIN) != 0U);
#else
    return (uint8_t)((GPIOA->ODR & (TB6612_1_STBY_PIN | TB6612_2_STBY_PIN)) ==
                     (TB6612_1_STBY_PIN | TB6612_2_STBY_PIN));
#endif
}

// 设置单个电机速度（-100到100）
void Motor_SetSpeed(MotorID motor, int8_t speed)
{
    uint16_t pwm_value;
    int8_t direction;
    int8_t actual_direction;
    static const uint16_t gain[4] = {
        MOTOR_A_GAIN_PERCENT, MOTOR_B_GAIN_PERCENT, MOTOR_C_GAIN_PERCENT, MOTOR_D_GAIN_PERCENT
    };
    static const uint16_t minimum[4] = {
        MOTOR_A_MIN_DUTY, MOTOR_B_MIN_DUTY, MOTOR_C_MIN_DUTY, MOTOR_D_MIN_DUTY
    };
    if((unsigned int)motor >= 4U) return;

    // 限制速度范围
    if(speed > 100) speed = 100;
    if(speed < -100) speed = -100;

    // ARR=99: compare 100 is truly 100 percent duty.
    pwm_value = (uint16_t)((abs((int)speed) * gain[motor] + 50U) / 100U);
    if(pwm_value > 100U) pwm_value = 100U;
    if(speed != 0)
        pwm_value = (uint16_t)(minimum[motor] +
                    (pwm_value * (100U - minimum[motor]) + 50U) / 100U);

    if(speed == 0)
    {
        Motor_Brake(motor);
        return;
    }

    // 确定方向
    if(speed > 0) direction = DIR_FORWARD;
    else if(speed < 0) direction = DIR_BACKWARD;
    else direction = DIR_STOP;

    // 根据电机编号、方向和硬件校正设置
    switch(motor)
    {
        case MOTOR_A:  // 左前轮（或单块双路左路）
            if(direction == DIR_FORWARD) {
                actual_direction = CORRECT_MOTOR_A_DIR ? DIR_BACKWARD : DIR_FORWARD;
            } else if(direction == DIR_BACKWARD) {
                actual_direction = CORRECT_MOTOR_A_DIR ? DIR_FORWARD : DIR_BACKWARD;
            } else {
                actual_direction = DIR_STOP;
            }

            if(actual_direction == DIR_FORWARD) {
                GPIO_SetBits(GPIOA, MOTOR_A_IN1_PIN);
                GPIO_ResetBits(GPIOA, MOTOR_A_IN2_PIN);
            } else if(actual_direction == DIR_BACKWARD) {
                GPIO_ResetBits(GPIOA, MOTOR_A_IN1_PIN);
                GPIO_SetBits(GPIOA, MOTOR_A_IN2_PIN);
            } else {
                GPIO_ResetBits(GPIOA, MOTOR_A_IN1_PIN | MOTOR_A_IN2_PIN);
            }
            PWM_SetMotorA(pwm_value);
            break;

        case MOTOR_B:  // 右前轮（或单块双路右路）
            if(direction == DIR_FORWARD) {
                actual_direction = CORRECT_MOTOR_B_DIR ? DIR_BACKWARD : DIR_FORWARD;
            } else if(direction == DIR_BACKWARD) {
                actual_direction = CORRECT_MOTOR_B_DIR ? DIR_FORWARD : DIR_BACKWARD;
            } else {
                actual_direction = DIR_STOP;
            }

            if(actual_direction == DIR_FORWARD) {
                GPIO_SetBits(GPIOB, MOTOR_B_IN1_PIN);
                GPIO_ResetBits(GPIOB, MOTOR_B_IN2_PIN);
            } else if(actual_direction == DIR_BACKWARD) {
                GPIO_ResetBits(GPIOB, MOTOR_B_IN1_PIN);
                GPIO_SetBits(GPIOB, MOTOR_B_IN2_PIN);
            } else {
                GPIO_ResetBits(GPIOB, MOTOR_B_IN1_PIN | MOTOR_B_IN2_PIN);
            }
            PWM_SetMotorB(pwm_value);
            break;

        case MOTOR_C:  // 左后轮
#if !(defined(XC_TB6612_SINGLE_2CH) && XC_TB6612_SINGLE_2CH)
            if(direction == DIR_FORWARD) {
                actual_direction = CORRECT_MOTOR_C_DIR ? DIR_BACKWARD : DIR_FORWARD;
            } else if(direction == DIR_BACKWARD) {
                actual_direction = CORRECT_MOTOR_C_DIR ? DIR_FORWARD : DIR_BACKWARD;
            } else {
                actual_direction = DIR_STOP;
            }

            if(actual_direction == DIR_FORWARD) {
                GPIO_SetBits(GPIOB, MOTOR_C_IN1_PIN);
                GPIO_ResetBits(GPIOB, MOTOR_C_IN2_PIN);
            } else if(actual_direction == DIR_BACKWARD) {
                GPIO_ResetBits(GPIOB, MOTOR_C_IN1_PIN);
                GPIO_SetBits(GPIOB, MOTOR_C_IN2_PIN);
            } else {
                GPIO_ResetBits(GPIOB, MOTOR_C_IN1_PIN | MOTOR_C_IN2_PIN);
            }
            PWM_SetMotorC(pwm_value);
#endif
            break;

        case MOTOR_D:  // 右后轮
#if !(defined(XC_TB6612_SINGLE_2CH) && XC_TB6612_SINGLE_2CH)
            if(direction == DIR_FORWARD) {
                actual_direction = CORRECT_MOTOR_D_DIR ? DIR_BACKWARD : DIR_FORWARD;
            } else if(direction == DIR_BACKWARD) {
                actual_direction = CORRECT_MOTOR_D_DIR ? DIR_FORWARD : DIR_BACKWARD;
            } else {
                actual_direction = DIR_STOP;
            }

            if(actual_direction == DIR_FORWARD) {
                GPIO_SetBits(GPIOB, MOTOR_D_IN1_PIN);
                GPIO_ResetBits(GPIOB, MOTOR_D_IN2_PIN);
            } else if(actual_direction == DIR_BACKWARD) {
                GPIO_ResetBits(GPIOB, MOTOR_D_IN1_PIN);
                GPIO_SetBits(GPIOB, MOTOR_D_IN2_PIN);
            } else {
                GPIO_ResetBits(GPIOB, MOTOR_D_IN1_PIN | MOTOR_D_IN2_PIN);
            }
            PWM_SetMotorD(pwm_value);
#endif
            break;
    }
}

// 设置所有电机相同速度
void Motor_SetAllSpeed(int8_t speed)
{
    Motor_SetSpeed(MOTOR_A, speed);
    Motor_SetSpeed(MOTOR_B, speed);
    Motor_SetSpeed(MOTOR_C, speed);
    Motor_SetSpeed(MOTOR_D, speed);
}

// 设置左右两组电机速度
void Motor_SetLeftRight(int8_t left_speed, int8_t right_speed)
{
    // 左前和左后
    Motor_SetSpeed(MOTOR_A, left_speed);
    Motor_SetSpeed(MOTOR_C, left_speed);

    // 右前和右后
    Motor_SetSpeed(MOTOR_B, right_speed);
    Motor_SetSpeed(MOTOR_D, right_speed);
}

// 设置前后两组电机速度
void Motor_SetFrontBack(int8_t front_speed, int8_t back_speed)
{
    // 左前和右前
    Motor_SetSpeed(MOTOR_A, front_speed);
    Motor_SetSpeed(MOTOR_B, front_speed);

    // 左后和右后
    Motor_SetSpeed(MOTOR_C, back_speed);
    Motor_SetSpeed(MOTOR_D, back_speed);
}

// 设置对角线电机速度
void Motor_SetDiagonal(int8_t diag1_speed, int8_t diag2_speed)
{
    // 对角线1：左前和右后
    Motor_SetSpeed(MOTOR_A, diag1_speed);
    Motor_SetSpeed(MOTOR_D, diag1_speed);

    // 对角线2：右前和左后
    Motor_SetSpeed(MOTOR_B, diag2_speed);
    Motor_SetSpeed(MOTOR_C, diag2_speed);
}

// 刹车指定电机
void Motor_Brake(MotorID motor)
{
    switch(motor)
    {
        case MOTOR_A:
            GPIO_SetBits(GPIOA, MOTOR_A_IN1_PIN | MOTOR_A_IN2_PIN);
            PWM_SetMotorA(0);
            break;

        case MOTOR_B:
            GPIO_SetBits(GPIOB, MOTOR_B_IN1_PIN | MOTOR_B_IN2_PIN);
            PWM_SetMotorB(0);
            break;

        case MOTOR_C:
#if !(defined(XC_TB6612_SINGLE_2CH) && XC_TB6612_SINGLE_2CH)
            GPIO_SetBits(GPIOB, MOTOR_C_IN1_PIN | MOTOR_C_IN2_PIN);
            PWM_SetMotorC(0);
#endif
            break;

        case MOTOR_D:
#if !(defined(XC_TB6612_SINGLE_2CH) && XC_TB6612_SINGLE_2CH)
            GPIO_SetBits(GPIOB, MOTOR_D_IN1_PIN | MOTOR_D_IN2_PIN);
            PWM_SetMotorD(0);
#endif
            break;
    }
}

// 刹车所有电机
void Motor_BrakeAll(void)
{
    Motor_Brake(MOTOR_A);
    Motor_Brake(MOTOR_B);
    Motor_Brake(MOTOR_C);
    Motor_Brake(MOTOR_D);
}

// 设置控制模式
void Motor_SetMode(MotorMode mode)
{
    current_mode = mode;
}

// 获取当前控制模式
MotorMode Motor_GetMode(void)
{
    return current_mode;
}
