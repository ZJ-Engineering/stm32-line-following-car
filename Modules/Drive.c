#include "Drive.h"
#include <stdlib.h>

Drive Drive_Mix(int16_t base, int16_t steer, uint8_t limit, uint8_t signed_drive)
{
    Drive result = {0, 0};
    int32_t l = (int32_t)base - steer, r = (int32_t)base + steer;
    int32_t peak;
    if(limit > 100) limit = 100;
    if(!signed_drive) { if(l < 0) l = 0; if(r < 0) r = 0; }
    peak = labs(l) > labs(r) ? labs(l) : labs(r);
    if(peak > limit) { l = l * limit / peak; r = r * limit / peak; }
    result.left = (int8_t)l;
    result.right = (int8_t)r;
    return result;
}

static int8_t Drive_One(int previous, int target, uint8_t rise, uint8_t fall)
{
    int step;
    if(!target || !rise || !fall || previous * target < 0) return 0;
    if(previous > 100) previous = 100;
    if(previous < -100) previous = -100;
    if(target > 100) target = 100;
    if(target < -100) target = -100;
    step = abs(target) > abs(previous) ? rise : fall;
    if(target > previous + step) return (int8_t)(previous + step);
    if(target < previous - step) return (int8_t)(previous - step);
    return (int8_t)target;
}

Drive Drive_Ramp(Drive previous, Drive target, uint8_t rise, uint8_t fall)
{
    Drive out;
    out.left = Drive_One(previous.left, target.left, rise, fall);
    out.right = Drive_One(previous.right, target.right, rise, fall);
    return out;
}
