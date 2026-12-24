#ifndef XC_CMD_TUNE_H
#define XC_CMD_TUNE_H
#include <stdint.h>

/* ============================================================================
 * 蓝牙/串口在线调参模块（CmdTune，免重新烧录实时改参 + 远程急停）
 * ----------------------------------------------------------------------------
 * 用途：手机蓝牙串口或电脑 USB-TTL 发送极简文本指令，实时修改车上 PID/速度/距离等参数，
 *       彻底告别“改一个数 -> 编译 -> 插线烧录 -> 放地上试跑”的重复折腾！
 *
 * 支持指令（不区分大小写，以换行 \n 或回车 \r 结束，支持空格）：
 *   - "KP=0.85\n"  : 把名为 KP 的注册变量改为 0.85（超出 [min_val, max_val] 自动拒绝保原值）
 *   - "STOP\n"     : 触发 CMD_TUNE_STOP，上层立刻刹车停车！
 *   - "GO\n"       : 触发 CMD_TUNE_GO，上层远程发车！
 *   - "?\n"        : 触发 CMD_TUNE_QUERY，上层可选择把当前参数通过串口回传打印
 *
 * 特点：纯 C99、不依赖 sscanf/malloc，Flash 占用极小，适合 STM32F103C8。
 * ============================================================================ */

#define CMD_TUNE_LINE_MAX 32U

typedef struct {
    const char *name;    /* 参数名（不含空格和等号，如 "KP"、"SPD"） */
    float      *target;  /* 要在线修改的浮点变量指针 */
    float       min_val; /* 允许最小值（超限拒绝，防误输入飞车） */
    float       max_val; /* 允许最大值 */
} TuneParam;

typedef enum {
    CMD_TUNE_NONE    = 0, /* 正在接收字符，尚未收到完整一行 */
    CMD_TUNE_PARAM   = 1, /* 成功修改了一个注册参数（查看 last_name / last_value） */
    CMD_TUNE_STOP    = 2, /* 收到 STOP 急停指令（任何状态均可执行） */
    CMD_TUNE_GO      = 3, /* 收到 GO 远程发车指令 */
    CMD_TUNE_QUERY   = 4, /* 收到 ? 或 LIST 查询指令 */
    CMD_TUNE_INVALID = 5, /* 指令无法识别、格式错误、含 NaN/Inf 或超出安全范围（原值未改动） */
    CMD_TUNE_RESET   = 6, /* 收到 RESET 或 DEFAULT 恢复默认参数指令 */
    CMD_TUNE_TRACE   = 7, /* 收到 TRACE 或 DUMP 停车后串口导出 CSV 指令 */
    CMD_TUNE_BENCH   = 8, /* 收到 BENCH ... 单轮架空调试指令（子参数见 last_arg） */
    CMD_TUNE_LOCKED  = 9  /* 运行态禁止在线修改参数/复位/点动（原值未改动） */
} CmdTuneEvent;

typedef struct {
    const TuneParam *table;
    uint8_t          count;
    char             line[CMD_TUNE_LINE_MAX];
    char             last_arg[CMD_TUNE_LINE_MAX];
    uint8_t          used;
    uint8_t          overflow;
    uint8_t          locked;     /* 1=运行态只读锁：仅放行 STOP/?，拒绝改参/RESET/BENCH */
    const char      *last_name;  /* 最近一次成功修改的参数名 */
    float            last_value; /* 最近一次成功修改后的数值 */
} CmdTune;

/* 初始化在线调参器（table 数组生命周期需覆盖整个运行期，如 static const） */
void CmdTune_Init(CmdTune *ct, const TuneParam *table, uint8_t count);

/* 设置只读锁定状态（1=车辆行驶中禁止改参，0=停车允许改参） */
void CmdTune_SetLocked(CmdTune *ct, uint8_t locked);

/* 每收到一个串口字节调用一次（例如从 SerialIO_Pop 取出），返回解析事件 */
CmdTuneEvent CmdTune_Push(CmdTune *ct, uint8_t byte);

#endif
