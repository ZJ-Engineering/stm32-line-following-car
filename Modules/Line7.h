#ifndef XC_LINE7_H
#define XC_LINE7_H
#include <stdint.h>
#include "TrackConfig.h"

/* 输入已按黑线为 1 归一化。bit6 最左，bit0 最右。正误差向左。
 * 一个 Line7 对应一排探头，先 Line7_Init，再每个控制周期 Push 一次。 */
// 传感器状态
typedef enum {
    SENSOR_ON_BLACK = 0,
    SENSOR_ON_WHITE = 1
} SensorStatus;

// 循迹状态
typedef enum {
    TRACKING_STRAIGHT = 0,      // 直行
    TRACKING_LEFT_SLIGHT,       // 左小弯
    TRACKING_RIGHT_SLIGHT,      // 右小弯
    TRACKING_LEFT_TURN,         // 左转弯
    TRACKING_RIGHT_TURN,        // 右转弯
    TRACKING_LEFT_SHARP,        // 左急弯
    TRACKING_RIGHT_SHARP,       // 右急弯
    TRACKING_LEFT_90,           // 左直角弯
    TRACKING_RIGHT_90,          // 右直角弯
    TRACKING_CROSS_ROAD,        // 十字路口
    TRACKING_ALL_WHITE,         // 全白（出界）
    TRACKING_ALL_BLACK,         // 全黑（停车线）
    TRACKING_AMBIGUOUS          // 等距离分离暗区，无确定主干
} TrackingStatus;

// 传感器数据结构
typedef struct {
    uint8_t digital_value;      // 数字值
    uint8_t history[GRAY_FILTER_SAMPLES]; // 历史记录
    uint8_t history_index;      // 历史索引
    SensorStatus status;        // 状态
    uint8_t confidence;         // 置信度
} GraySensorData;

typedef struct {
    GraySensorData sensors[GRAY_SENSOR_COUNT];
    uint8_t filter_seeded, raw_pattern, pattern;
} Line7;

/* 路口几何形态识别结果（用于直接配合 Marker 计次或触发 Turn 转向，无需手算位掩码） */
typedef enum {
    LINE7_JUNCTION_NONE = 0,       /* 普通直线/曲线/丢线 */
    LINE7_JUNCTION_LEFT,           /* 左岔口 / 左直角 T 岔（左侧 3~5 路连黑，右外侧为白） */
    LINE7_JUNCTION_RIGHT,          /* 右岔口 / 右直角 T 岔（右侧 3~5 路连黑，左外侧为白） */
    LINE7_JUNCTION_CROSS_OR_T      /* 十字路口 / 丁字横线 / 宽停车线（左右同时延伸见黑） */
} Line7Junction;

void Line7_Init(Line7 *line);
void Line7_Push(Line7 *line, uint8_t bits);
uint8_t Line7_Count(uint8_t bits);
uint8_t Line7_Trunk(uint8_t bits);
uint8_t Line7_Ambiguous(uint8_t bits);
uint8_t Line7_Cross(uint8_t bits);
uint8_t Line7_Sharp(uint8_t bits);  /* 0 无, 1 左急弯, 2 右急弯 */
Line7Junction Line7_JunctionType(uint8_t bits);
uint8_t Line7_Confidence(const Line7 *line);
int8_t Line7_Error(uint8_t bits);
TrackingStatus Line7_Status(uint8_t bits);
#endif
