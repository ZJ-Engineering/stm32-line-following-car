#ifndef XC_REG_IO_H
#define XC_REG_IO_H
#include <stdint.h>
/* 7 位地址未左移。连续读取 len 个寄存器，写入一个字节。成功返回 1。
 * 任何通信超时或无应答都必须返回 0，不可无限等待。 */
typedef struct {
    uint8_t (*read)(uint8_t addr, uint8_t reg, uint8_t *data, uint8_t len);
    uint8_t (*write)(uint8_t addr, uint8_t reg, uint8_t value);
} RegIO;
#endif
