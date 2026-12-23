#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "Mpu6050.h"
#include "Urm09.h"

static uint8_t regs[256], online;
static uint8_t Read(uint8_t addr, uint8_t reg, uint8_t *out, uint8_t len)
{
    assert(addr == 0x68 || addr == 0x11);
    if(!online) return 0;
    memcpy(out, regs + reg, len);
    return 1;
}
static uint8_t Write(uint8_t addr, uint8_t reg, uint8_t value)
{
    assert(addr == 0x68 || addr == 0x11);
    regs[reg] = value;
    return online;
}
int main(void)
{
    const RegIO io = {Read, Write};
    float z;
    uint16_t mm;
    assert(!Mpu6050_Init(&io, 0x68) && !Urm09_Init(&io, 0x11));
    online = 1;
    assert(!Mpu6050_Init(&io, 0x68) && !Urm09_Init(&io, 0x11));
    regs[0x75] = 0x68;
    regs[1] = 1;
    assert(Mpu6050_Init(&io, 0x68) && regs[0x6B] == 1 && regs[0x1B] == 16);
    assert(Urm09_Init(&io, 0x11) && regs[7] == 0xA0);
    regs[0x47] = 0xF3; regs[0x48] = 0x30;
    assert(Mpu6050_ReadZ(&io, 0x68, &z) && z < -99.9f && z > -100.1f);
    regs[3] = 1; regs[4] = 44;
    assert(Urm09_ReadStatus(&io, 0x11, &mm) == URM09_OK && mm == 3000);
    assert(Urm09_ReadMM(&io, 0x11, &mm) && mm == 3000);
    /* 空旷超量程返回 0xFFFF：应识别为 OUT_OF_RANGE 而非总线故障 */
    regs[3] = regs[4] = 255;
    assert(Urm09_ReadStatus(&io, 0x11, &mm) == URM09_OUT_OF_RANGE && mm == 0);
    assert(!Urm09_ReadMM(&io, 0x11, &mm) && !mm);
    online = 0;
    assert(Urm09_ReadStatus(&io, 0x11, &mm) == URM09_BUS_ERROR);
    assert(!Mpu6050_ReadZ(&io, 0x68, &z) && z == 0);
    puts("PASS: MPU6050/URM09 init, negative gyro, valid range, open-air out-of-range and bus failure");
    return 0;
}
