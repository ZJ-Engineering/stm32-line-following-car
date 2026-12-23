#ifndef XC_SERIAL_LINK_H
#define XC_SERIAL_LINK_H
#include <stdint.h>

/* ============================================================================
 * 通用 6 字节双向命令帧收发模块（SerialLink）
 * ----------------------------------------------------------------------------
 * 用途：
 *   1. 给 OpenMV / K210 视觉板下发切换指令（如“切到数字识别 / 切到巡红线”）。
 *   2. 双车无线串口通信（HC-05 蓝牙、JDY-31、2.4G 串口透传：发车、停车、让道、传编号）。
 *   3. 任意两块单片机之间的可靠短指令传输。
 *
 * 帧格式（固定 6 字节，极简稳定）：
 *   [0] 0xAA   帧头 1
 *   [1] 0x55   帧头 2
 *   [2] cmd    命令字（用户自定义，如 0x01=发车、0x02=停车、0x10=目标号）
 *   [3] arg_L  有符号 16 位参数低字节（int16 小端）
 *   [4] arg_H  有符号 16 位参数高字节
 *   [5] xor    前 5 字节异或校验
 * ============================================================================ */

#define SERIALLINK_FRAME_LEN 6U

typedef struct {
    uint8_t  buf[SERIALLINK_FRAME_LEN];
    uint8_t  used;
    uint8_t  cmd;       /* 最近一次收到的命令字 */
    int16_t  arg;       /* 最近一次收到的 16 位有符号参数 */
    uint32_t tick;      /* 最近一帧成功接收的时间戳（ms） */
    uint32_t byte_tick; /* 最近一字节到达的时间戳（用于断包超时复位） */
    uint8_t  seen;      /* 是否收到过有效帧 */
} SerialLink;

/* 初始化接收解帧器 */
void SerialLink_Init(SerialLink *link);

/* 打包发送：把 cmd 和 arg 打包成 6 字节帧存入 out[6]，再交给 SerialIO_SendBytes() 发出 */
void SerialLink_Pack(uint8_t cmd, int16_t arg, uint8_t out[SERIALLINK_FRAME_LEN]);

/* 逐字节接收解帧：收到完整校验通过的帧时返回 1，并更新 link->cmd 与 link->arg */
uint8_t SerialLink_Push(SerialLink *link, uint32_t now, uint8_t byte);

/* 判断最近收到的命令是否在 stale_ms 毫秒内仍然新鲜有效 */
uint8_t SerialLink_Fresh(const SerialLink *link, uint32_t now, uint32_t stale_ms);

#endif
