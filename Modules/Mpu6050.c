#include "Mpu6050.h"

/* MPU6050 关键寄存器定义 */
#define MPU6050_REG_SMPLRT_DIV  0x19U  /* 采样率分频：1 kHz / (1 + 4) = 200 Hz */
#define MPU6050_REG_CONFIG      0x1AU  /* 数字低通滤波 DLPF=3（陀螺仪带宽 42 Hz） */
#define MPU6050_REG_GYRO_CONFIG 0x1BU  /* 陀螺仪量程：0x10 对应 ±1000 °/s */
#define MPU6050_REG_GYRO_ZOUT_H 0x47U  /* Z 轴角速度高字节 */
#define MPU6050_REG_PWR_MGMT_1  0x6BU  /* 电源管理：0x01 唤醒并使用 X 轴陀螺 PLL */
#define MPU6050_REG_WHO_AM_I    0x75U  /* 芯片识别码，固定返回 0x68 */

#define MPU6050_GYRO_FS_1000    0x10U
#define MPU6050_LSB_PER_DPS     32.8f  /* ±1000 °/s 量程下的换算系数 */

uint8_t Mpu6050_Init(const RegIO *io, uint8_t addr)
{
    uint8_t id = 0U, config = 0U;
    if(!io || !io->read || !io->write ||
       (addr != MPU6050_ADDR_AD0_LOW && addr != MPU6050_ADDR_AD0_HIGH))
    {
        return 0U;
    }
    return (uint8_t)(io->read(addr, MPU6050_REG_WHO_AM_I, &id, 1U) && id == 0x68U &&
                     io->write(addr, MPU6050_REG_PWR_MGMT_1, 0x01U) &&
                     io->write(addr, MPU6050_REG_CONFIG, 0x03U) &&
                     io->write(addr, MPU6050_REG_SMPLRT_DIV, 0x04U) &&
                     io->write(addr, MPU6050_REG_GYRO_CONFIG, MPU6050_GYRO_FS_1000) &&
                     io->read(addr, MPU6050_REG_GYRO_CONFIG, &config, 1U) &&
                     config == MPU6050_GYRO_FS_1000);
}

uint8_t Mpu6050_ReadZ(const RegIO *io, uint8_t addr, float *dps)
{
    uint8_t data[2];
    int32_t z;
    if(!dps) return 0U;
    *dps = 0.0f;
    if(!io || !io->read ||
       (addr != MPU6050_ADDR_AD0_LOW && addr != MPU6050_ADDR_AD0_HIGH) ||
       !io->read(addr, MPU6050_REG_GYRO_ZOUT_H, data, 2U))
    {
        return 0U;
    }
    z = ((int32_t)data[0] << 8) | (int32_t)data[1];
    if(z >= 32768) z -= 65536;
    /* 满量程饱和（-32768 或 +32767）说明发生剧烈撞击或读数异常 */
    if(z == -32768 || z == 32767) return 0U;
    *dps = (float)z / MPU6050_LSB_PER_DPS;
    return 1U;
}
