#ifndef XC_SWITCH_IN_H
#define XC_SWITCH_IN_H
#include <stdint.h>

/* ============================================================================
 * 通用外部开关量传感器防抖模块（SwitchIn）
 * ----------------------------------------------------------------------------
 * 用途：
 *   - 光电对管/微动开关检测“放上物品自动发车、取走物品自动掉头返回”
 *   - 金属接近开关（检测铁片/磁铁）
 *   - 红外避障开关 / 前保险杠碰撞开关
 *
 * 特点：
 *   - 分别配置“触发确认时间 active_ms”和“释放确认时间 release_ms”，滤除机械抖动与反光毛刺。
 *   - 同时给出当前稳定状态、刚触发边沿（rising）、刚释放边沿（falling）及已保持时长。
 * ============================================================================ */

typedef enum {
    SWITCH_EVT_NONE     = 0, /* 无状态跳变 */
    SWITCH_EVT_ACTIVATED= 1, /* 刚确认触发（例如：刚放上物体 / 刚检测到铁片），仅持续 1 帧 */
    SWITCH_EVT_RELEASED = 2  /* 刚确认释放（例如：刚取走物体 / 刚离开铁片），仅持续 1 帧 */
} SwitchEvent;

typedef struct {
    uint32_t active_ms;  /* 连续高电平多久确认触发（ms，如 50；装卸物检测可设 200） */
    uint32_t release_ms; /* 连续低电平多久确认释放（ms，如 50；装卸物检测可设 200） */
    uint32_t changed_at;
    uint32_t stable_at;
    uint8_t  candidate;
    uint8_t  active;     /* 当前稳定状态：1=已触发，0=未触发 */
} SwitchIn;

/* 初始化开关防抖模块（init_raw 为上电瞬间已归一化的初始电平 0/1） */
void SwitchIn_Init(SwitchIn *sw, uint32_t active_ms, uint32_t release_ms,
                   uint8_t init_raw, uint32_t now);

/* 每周期调用（raw=1 表示硬件触发，0 表示未触发），返回本帧边沿事件 */
SwitchEvent SwitchIn_Update(SwitchIn *sw, uint32_t now, uint8_t raw);

/* 查询当前稳定状态已经持续了多少毫秒 */
uint32_t SwitchIn_HoldMs(const SwitchIn *sw, uint32_t now);

#endif
