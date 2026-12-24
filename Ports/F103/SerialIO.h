#ifndef XC_SERIAL_IO_H
#define XC_SERIAL_IO_H
#include <stdint.h>

/* ============================================================================
 * STM32F103 全双工串口硬件驱动（SerialIO，推荐替代单向 VisionRx）
 * ----------------------------------------------------------------------------
 * 1. 引脚：USART1_TX = PA9，USART1_RX = PA10（3.3V TTL 电平，必须共地）。
 * 2. 启用本模块时，请给整个工程添加编译宏 XC_USART1_FULL_DUPLEX=1，
 *    自动把原最左灰度探头（PA10）改到空闲脚，完整释放 PA9 + PA10 双工串口！
 * 3. 一套驱动同时满足三种用途：
 *    - 接 OpenMV / K210（收视觉帧 Vision_Push + 发切换命令 SerialLink_Pack）
 *    - 接蓝牙 HC-05 / 2.4G 串口透传（双车无线通信收发）
 *    - 接 USB-TTL 串口助手 / VOFA+ 打印实时调试波形
 * 4. 注意：SerialIO 与旧 VisionRx 均占用 USART1_IRQHandler，工程中二选一加入！
 * ============================================================================ */

#ifndef SERIAL_IO_BAUDRATE
#define SERIAL_IO_BAUDRATE   115200UL  /* 波特率：OpenMV/蓝牙常用 115200 或 9600 */
#endif

#ifndef SERIAL_IO_RX_SIZE
#define SERIAL_IO_RX_SIZE       128U   /* 接收环形缓冲大小（必须是 2 的幂） */
#endif

#ifndef SERIAL_IO_PREEMPT_PRIO
#define SERIAL_IO_PREEMPT_PRIO  2      /* 在全局 Group_2 下低于 SysTick(0) 和编码器(1) */
#endif

/* 初始化全双工 USART1（PA9 TX + PA10 RX）；驱动不修改全局 NVIC 分组，只设 USART1 自身优先级 */
void SerialIO_Init(void);

/* 非阻塞取出一个收到的字节及其到达毫秒时间戳；无数据时返回 0 */
uint8_t SerialIO_Pop(uint8_t *byte, uint32_t *tick);

/* 非阻塞尝试发送 1 字节：TXE 空则写入并返回 1，忙则立即返回 0（绝不阻塞主循环或看门狗） */
uint8_t SerialIO_TrySendByte(uint8_t byte);

/* 发送指定长度二进制字节（带单字节超时保护，绝不死等触发看门狗）；返回 1=成功 */
uint8_t SerialIO_SendBytes(const uint8_t *data, uint16_t len);

/* 发送以 '\0' 结尾的调试字符串（用于串口助手/VOFA+ 调参） */
uint8_t SerialIO_SendText(const char *text);

/* 查询累计接收错误/缓冲溢出次数 */
uint32_t SerialIO_Errors(void);

#endif
