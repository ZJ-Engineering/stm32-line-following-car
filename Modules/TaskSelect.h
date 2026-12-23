#ifndef XC_TASK_SELECT_H
#define XC_TASK_SELECT_H
#include <stdint.h>
#include "Buttons.h"

/* ============================================================================
 * 比赛现场免烧录按键选模式/改参数模块（TaskSelect）
 * ----------------------------------------------------------------------------
 * 用途：配合原有 2 个按键（Buttons.h），测评现场无需连电脑改代码即可：
 *   - 选模式（如 题目1 / 题目2 / 题目3 / 题目4）
 *   - 调数值参数（如 设定跑圈数 1..5 圈、或速度档位）
 *   - 倒计时延迟发车（防止按发车键手还没离开小车就冲出去！）
 *   - 运行中按任意停车键（双键或长按 K2）立刻安全停机并回到选关页。
 *
 * 按键交互约定（两键全搞定）：
 *   - 待机选关态：
 *       * K1 短按（KEY_UP_SHORT）   : 切换当前选项（task_id 循环 1..task_count）
 *       * K2 短按（KEY_DOWN_SHORT） : 调节附加参数（param 循环 param_min..param_max）
 *       * K2 长按（KEY_DOWN_LONG）  : 锁定参数并进入倒计时发车（countdown_ms 后开始运行）
 *   - 倒计时 / 运行态：
 *       * 双键同时按 / K2 长按      : 立即取消或停车，返回待机态
 * ============================================================================ */

typedef enum {
    TASK_SEL_IDLE = 0,      /* 待机选关中（电机必须保持停车） */
    TASK_SEL_COUNTDOWN,     /* 发车倒计时中（蜂鸣器可嘀嘀提示，电机仍停车） */
    TASK_SEL_RUNNING        /* 正式运行中（按 task_id 与 param 执行任务） */
} TaskSelectState;

typedef struct {
    uint8_t  task_count;   /* 总任务/模式数量（如 4 表示 1..4） */
    int16_t  param_min;    /* 可调附加参数最小值（如圈数 1） */
    int16_t  param_max;    /* 可调附加参数最大值（如圈数 5） */
    int16_t  param_step;   /* 每次 K2 短按的步进（如 1） */
    uint32_t countdown_ms; /* 长按确认后的发车延时（ms，如 1500 = 1.5 秒留手撤离时间） */
} TaskSelectConfig;

/* 推荐默认配置：4 个模式、参数 1..5 圈、1.5 秒延时发车 */
#define TASK_SELECT_CONFIG_DEFAULT \
    { /* task_count */ 4U, /* param_min */ 1, /* param_max */ 5, \
      /* param_step */ 1, /* countdown_ms */ 1500UL }

typedef struct {
    TaskSelectConfig config;
    TaskSelectState  state;
    uint8_t          task_id;        /* 当前选中的模式编号（1..task_count） */
    int16_t          param;          /* 当前选中的附加参数（如圈数） */
    uint32_t         countdown_since;
    uint8_t          just_started;   /* 1=本帧刚刚进入 RUNNING，上层用来初始化本轮状态机 */
    uint8_t          just_stopped;   /* 1=本帧刚刚被按键叫停，上层用来立刻刹车 */
} TaskSelect;

/* 初始化菜单状态机 */
void TaskSelect_Init(TaskSelect *ts, const TaskSelectConfig *cfg);

/* 每周期喂入 Buttons_Update() 得到的按键事件，返回当前状态 */
TaskSelectState TaskSelect_Update(TaskSelect *ts, uint32_t now, KeyEvent evt);

/* 任务自行跑完时由上层调用，自动回到待机态等待下一次测评 */
void TaskSelect_Finish(TaskSelect *ts);

/* 查询倒计时还剩多少毫秒（可用于 OLED 显示或蜂鸣器提示） */
uint32_t TaskSelect_RemainMs(const TaskSelect *ts, uint32_t now);

#endif
