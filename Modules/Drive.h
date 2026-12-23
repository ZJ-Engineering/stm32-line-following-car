#ifndef XC_DRIVE_H
#define XC_DRIVE_H
#include <stdint.h>

/* 正修正向左。signed_drive 为 0 时不允许倒车。所有值单位均为 PWM 百分点。
 * 输出超限时等比缩小。Drive_Ramp 每周期调用一次，零指令立即制动，换向先归零。 */
typedef struct { int8_t left, right; } Drive;
Drive Drive_Mix(int16_t base, int16_t steer, uint8_t limit, uint8_t signed_drive);
Drive Drive_Ramp(Drive previous, Drive target, uint8_t rise, uint8_t fall);
#endif
