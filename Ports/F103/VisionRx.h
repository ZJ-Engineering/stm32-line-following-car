#ifndef XC_VISION_RX_H
#define XC_VISION_RX_H
#include <stdint.h>

/* ============================================================================
 * STM32F103 串口只收接口（VisionRx，兼容旧工程）
 * ----------------------------------------------------------------------------
 * 若只需单向接收 OpenMV 视觉帧，可用本文件（仅占 PA10 = USART1_RX）。
 * 若需要给视觉板回发切换命令、或接蓝牙做双车双向通信，请直接改用同目录的 SerialIO！
 * 注意：VisionRx 与 SerialIO 不可同时加入同一个 Keil 工程。
 * ============================================================================ */

#ifndef VISION_RX_BAUDRATE
#define VISION_RX_BAUDRATE 115200UL
#endif

void VisionRx_Init(void);
uint8_t VisionRx_Pop(uint8_t *byte, uint32_t *tick);
uint32_t VisionRx_Errors(void);

#endif
