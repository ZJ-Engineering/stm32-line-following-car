#ifndef CAR_TRACE_H
#define CAR_TRACE_H
#include <stdint.h>

#define TRACE_CAPACITY 128U

/* 运行黑匣子采样点（RAM 环形缓存，掉电清空；停车后可通过串口导出 CSV 分析失败原因） */
typedef struct {
    uint32_t tick_ms;
    uint8_t  raw_pattern, filtered_pattern, selected_pattern, confidence;
    uint8_t  phase, stop_reason, runtime_fault, reset_reason;
    int8_t   error, left_pwm, right_pwm;
    uint8_t  action_id;      /* 当前步骤动作编号（基础纯循迹为 0） */
    int16_t  p_x100, i_x100, d_x100;
    int16_t  left_mm_s;      /* 左轮实测速度 mm/s（未接编码器时为 0） */
    int16_t  right_mm_s;     /* 右轮实测速度 mm/s（未接编码器时为 0） */
    int16_t  yaw_x10;        /* 相对航向角 × 10（0.1 度单位，未接陀螺仪时为 0） */
    uint16_t vbat_mv;        /* 可选电池电压 mV（未启用 ADC 时为 0） */
    uint32_t dist_mm;        /* 累计行驶距离 mm（未接编码器时为 0） */
} TraceSample;

typedef struct {
    uint16_t next, count;
    uint8_t  frozen;
    TraceSample samples[TRACE_CAPACITY];
} TraceBuffer;

/* Keil Watch/Memory: trace_buffer. samples[next] 为满环时最老样本；Trace_Read 按时间先后读取。 */
extern volatile TraceBuffer trace_buffer;

void Trace_Reset(void);
void Trace_Record(uint32_t now, int8_t left, int8_t right);

/* 扩展记录接口：同时存入动作号、轮速、航向角(0.1°)、里程与可选电池电压 */
void Trace_RecordEx(uint32_t now, uint8_t action_id, int8_t left_pwm, int8_t right_pwm,
                    uint8_t custom_stop_reason, int16_t left_mm_s, int16_t right_mm_s,
                    int16_t yaw_x10, uint32_t dist_mm, uint16_t vbat_mv);

void Trace_Freeze(void);
uint8_t Trace_Read(uint16_t chronological_index, TraceSample *sample);

/* 停车后串口导出 CSV 格式化辅助（每行调用一次，避免运行中打串口拖慢 10 ms 控制周期） */
uint16_t Trace_FormatCSVHeader(char *buf, uint16_t size);
uint16_t Trace_FormatCSVRow(const TraceSample *s, char *buf, uint16_t size);

#endif
