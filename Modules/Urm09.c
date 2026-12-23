#include "Urm09.h"

/* URM09 I2C 寄存器地址定义（来源：DFRobot SEN0304 寄存器表） */
#define URM09_REG_PID        0x01U  /* 设备 ID 寄存器，固定值 0x01 */
#define URM09_REG_DIST_H     0x03U  /* 距离高字节（单位：cm） */
#define URM09_REG_CFG        0x07U  /* 工作模式配置寄存器 */
#define URM09_CFG_AUTO_500CM 0xA0U  /* 自动连续测距 + 500 cm 量程 */

uint8_t Urm09_Init(const RegIO *io, uint8_t addr)
{
    uint8_t id = 0;
    if(!io || !io->read || !io->write || addr < 8U || addr > 0x77U) return 0;
    if(!io->read(addr, URM09_REG_PID, &id, 1U) || id != 1U) return 0;
    return io->write(addr, URM09_REG_CFG, URM09_CFG_AUTO_500CM);
}

Urm09Status Urm09_ReadStatus(const RegIO *io, uint8_t addr, uint16_t *mm)
{
    uint8_t data[2];
    uint16_t cm;
    if(!mm) return URM09_BUS_ERROR;
    *mm = 0;
    if(!io || !io->read || addr < 8U || addr > 0x77U) return URM09_BUS_ERROR;
    if(!io->read(addr, URM09_REG_DIST_H, data, 2U)) return URM09_BUS_ERROR;

    cm = (uint16_t)(((uint16_t)data[0] << 8) | data[1]);
    /* 超出量程或空旷场地通常返回 0xFFFF（65535）或 >500 cm，不等于总线坏了 */
    if(cm == 0xFFFFU || cm > URM09_MAX_CM) return URM09_OUT_OF_RANGE;
    if(cm < URM09_MIN_CM) return URM09_OUT_OF_RANGE;

    *mm = (uint16_t)(cm * 10U);
    return URM09_OK;
}

uint8_t Urm09_ReadMM(const RegIO *io, uint8_t addr, uint16_t *mm)
{
    return (uint8_t)(Urm09_ReadStatus(io, addr, mm) == URM09_OK);
}
