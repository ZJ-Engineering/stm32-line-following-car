#ifndef __MOTOR_H
#define __MOTOR_H

#include "stm32f10x.h"

// 电机编号定义
typedef enum {
    MOTOR_A = 0,    // 左前轮
    MOTOR_B,        // 右前轮
    MOTOR_C,        // 左后轮
    MOTOR_D         // 右后轮
} MotorID;

// 控制模式定义
typedef enum {
    MODE_ALL_SYNC = 0,      // 所有电机同步
    MODE_LEFT_RIGHT,        // 左右分组控制
    MODE_FRONT_BACK,        // 前后分组控制
    MODE_DIAGONAL           // 对角线控制
} MotorMode;

// 方向定义
#define DIR_FORWARD     1
#define DIR_BACKWARD   -1
#define DIR_STOP        0

// 硬件方向校正（如果电机转动方向与预期相反，修改这里或通过编译宏覆盖）
#ifndef CORRECT_MOTOR_A_DIR
#define CORRECT_MOTOR_A_DIR  0  // 左前（单块双路模式下代表左侧整组）
#endif
#ifndef CORRECT_MOTOR_B_DIR
#define CORRECT_MOTOR_B_DIR  0  // 右前（单块双路模式下代表右侧整组）
#endif
#ifndef CORRECT_MOTOR_C_DIR
#define CORRECT_MOTOR_C_DIR  0  // 左后
#endif
#ifndef CORRECT_MOTOR_D_DIR
#define CORRECT_MOTOR_D_DIR  0  // 右后
#endif

// 电机控制函数
void Motor_Init(void);
void Motor_EnableStandby(void);
void Motor_DisableStandby(void);
uint8_t Motor_IsStandbyEnabled(void);
void Motor_SetSpeed(MotorID motor, int8_t speed);
void Motor_SetAllSpeed(int8_t speed);
void Motor_SetLeftRight(int8_t left_speed, int8_t right_speed);
void Motor_SetFrontBack(int8_t front_speed, int8_t back_speed);
void Motor_SetDiagonal(int8_t diag1_speed, int8_t diag2_speed);
void Motor_Brake(MotorID motor);
void Motor_BrakeAll(void);

// 模式控制
void Motor_SetMode(MotorMode mode);
MotorMode Motor_GetMode(void);

#endif
