#ifndef XC_VISION_H
#define XC_VISION_H
#include <stdint.h>

/* ============================================================================
 * 视觉识别结果串口解帧模块（Vision）
 * ----------------------------------------------------------------------------
 * 约定 8 字节二进制帧（OpenMV / K210 / 树莓派端按此格式发送即可）：
 *   字节 0 : 0xA5  帧头 1
 *   字节 1 : 0x5A  帧头 2
 *   字节 2 : seq   帧序号（0..255）
 *   字节 3 : id    识别到的目标编号（0 表示无目标；如数字 1~8、颜色编号等）
 *   字节 4 : off_L 目标水平偏移低字节（int16 小端，向左为正）
 *   字节 5 : off_H 目标水平偏移高字节
 *   字节 6 : qual  识别置信度/质量（0..100）
 *   字节 7 : xor   字节 0..6 的逐字节异或校验
 *
 * OpenMV Python 发送示例（3 行搞定）：
 *   import ustruct
 *   buf = bytearray(ustruct.pack('<BBBBhB', 0xA5, 0x5A, seq & 0xFF, obj_id, offset, qual))
 *   chk = 0
 *   for b in buf: chk ^= b
 *   uart.write(buf + bytes([chk]))
 *
 * 序号模式说明：
 *   - 默认 strict_sequence = 0：即使视觉脚本把 seq 固定填 0，也不会丢帧！
 *   - 如需严格过滤重复帧，调用 Vision_SetStrictSeq(&v, 1)。
 * ============================================================================ */

typedef struct {
    uint8_t  data[8];
    uint8_t  used;
    uint8_t  seen;
    uint8_t  strict_sequence; /* 0=允许固定序号(默认，更稳)；1=严格丢弃相同序号重发帧 */
    uint8_t  sequence;
    uint8_t  id;              /* 目标 ID，0 表示无目标 */
    uint8_t  quality;         /* 识别质量 0..100 */
    int16_t  offset;          /* 目标水平偏差（有符号，向左为正） */
    uint32_t tick;            /* 最近一帧成功解析的时间戳（ms） */
    uint32_t byte_tick;       /* 最近一字节到达时间戳（用于断包超时复位） */
} Vision;

/* 初始化视觉解帧器（默认允许固定序号，方便考场快速对接 OpenMV） */
void Vision_Init(Vision *v);

/* 可选配置：strict=1 开启严格序号去重；strict=0 允许固定序号 */
void Vision_SetStrictSeq(Vision *v, uint8_t strict);

/* 逐字节喂入串口收到的字节及到达毫秒时间戳；收到完整有效帧时返回 1 */
uint8_t Vision_Push(Vision *v, uint32_t now, uint8_t byte);

/* 判断当前视觉目标是否新鲜可信（未超时、id!=0 且质量 >= min_quality） */
uint8_t Vision_Fresh(const Vision *v, uint32_t now, uint32_t stale_ms, uint8_t min_quality);

/* 辅助打包函数：把数据打包成 8 字节视觉协议帧（方便自测或双车互发） */
void Vision_PackFrame(uint8_t seq, uint8_t id, int16_t offset, uint8_t quality, uint8_t out[8]);

#endif
