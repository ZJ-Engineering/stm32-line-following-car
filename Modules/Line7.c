#include "Line7.h"
#include <stdlib.h>
#include <string.h>

void Line7_Init(Line7 *line)
{
    uint8_t i;
    memset(line, 0, sizeof(*line));
    for(i = 0; i < GRAY_SENSOR_COUNT; i++) line->sensors[i].status = SENSOR_ON_WHITE;
}

void Line7_Push(Line7 *line, uint8_t bits)
{
    uint8_t i, j;
    line->raw_pattern = bits & 0x7FU;
    line->pattern = 0;
    for(i = 0; i < GRAY_SENSOR_COUNT; i++)
    {
        GraySensorData *s = &line->sensors[i];
        uint8_t votes = 0, black = (uint8_t)((bits >> i) & 1U);
        if(!line->filter_seeded) memset(s->history, black, sizeof(s->history));
        s->history[s->history_index] = black;
        s->history_index = (uint8_t)((s->history_index + 1U) % GRAY_FILTER_SAMPLES);
        for(j = 0; j < GRAY_FILTER_SAMPLES; j++) votes += s->history[j];
        s->digital_value = votes > GRAY_FILTER_SAMPLES / 2;
        s->status = s->digital_value ? SENSOR_ON_BLACK : SENSOR_ON_WHITE;
        if(s->digital_value) line->pattern |= (uint8_t)(1U << i);
        s->confidence = (uint8_t)((s->digital_value ? votes :
                              GRAY_FILTER_SAMPLES - votes) * 100 / GRAY_FILTER_SAMPLES);
    }
    line->filter_seeded = 1;
}

uint8_t Line7_Count(uint8_t value)
{
    uint8_t count = 0;
    while(value) { count += value & 1U; value >>= 1; }
    return count;
}

uint8_t Line7_Trunk(uint8_t pattern)
{
    uint8_t i = 0, selected = 0, closest = GRAY_SENSOR_COUNT;
    /* Prefer the connected segment nearest the centre. Equidistant segments
       remain marked together; Line7_Ambiguous rejects their fictitious centroid. */
    while(i < GRAY_SENSOR_COUNT)
    {
        uint8_t segment = 0, distance = GRAY_SENSOR_COUNT;
        while(i < GRAY_SENSOR_COUNT && (pattern & (1U << i)) == 0) i++;
        while(i < GRAY_SENSOR_COUNT && (pattern & (1U << i)) != 0)
        {
            uint8_t offset = (uint8_t)abs((int)i - 3);
            segment |= (uint8_t)(1U << i);
            if(offset < distance) distance = offset;
            i++;
        }
        if(segment && distance < closest) { selected = segment; closest = distance; }
        else if(segment && distance == closest) selected |= segment;
    }
    return selected;
}

static uint8_t Line7_SegmentCount(uint8_t pattern)
{
    uint8_t count = 0, previous = 0;
    while(pattern)
    {
        uint8_t bit = pattern & 1U;
        if(bit && !previous) count++;
        previous = bit;
        pattern >>= 1;
    }
    return count;
}

uint8_t Line7_Ambiguous(uint8_t pattern)
{
    return Line7_SegmentCount(Line7_Trunk(pattern)) > 1;
}

uint8_t Line7_Confidence(const Line7 *line)
{
    uint8_t i, confidence = 100;
    uint8_t pattern = line->pattern;
    if(pattern == 0 || Line7_Ambiguous(pattern)) return 0;
    for(i = 0; i < GRAY_SENSOR_COUNT; i++)
        if(line->sensors[i].confidence < confidence) confidence = line->sensors[i].confidence;
    /* Agreement across time does not make a broad black area a located line. */
    if(Line7_Cross(pattern) || pattern == 0x7F) return 30;
    return confidence;
}

int8_t Line7_Error(uint8_t bits)
{
    /* Index 0 is physically rightmost. Positive error means turn left. */
    static const int16_t weight[GRAY_SENSOR_COUNT] = {-100, -67, -33, 0, 33, 67, 100};
    uint8_t i, count = 0;
    uint8_t pattern = Line7_Trunk(bits);
    int16_t sum = 0;
    if(Line7_Ambiguous(pattern)) return 0;
    for(i = 0; i < GRAY_SENSOR_COUNT; i++)
        if(pattern & (1U << i)) { sum += weight[i]; count++; }
    /* Full white/black are handled as states, never as an overflowing sentinel. */
    return count ? (int8_t)(sum / count) : 0;
}

uint8_t Line7_Sharp(uint8_t bits)
{
    uint8_t pattern = Line7_Trunk(bits);
    uint8_t left = Line7_Count((uint8_t)((pattern >> 4) & 7U));
    uint8_t right = Line7_Count((uint8_t)(pattern & 7U));
    if((pattern & 8U) == 0)
    {
        if(left >= 2 && right == 0) return 1;
        if(right >= 2 && left == 0) return 2;
    }
    return 0;
}

uint8_t Line7_Cross(uint8_t pattern)
{
    if(pattern == 0x7F) return !TRACK_ALL_BLACK_IS_STOP;
    return (pattern & 0x3E) == 0x3E;
}

Line7Junction Line7_JunctionType(uint8_t bits)
{
    uint8_t pattern = bits & 0x7FU;
    /* 1. 十字路口 / T 字横线 / 全黑宽线：中间 5 路全黑，或总计 >=5 路且左右外侧均见黑 */
    if((pattern & 0x3EU) == 0x3EU ||
       (Line7_Count(pattern) >= 5U && (pattern & 0x60U) != 0U && (pattern & 0x03U) != 0U))
    {
        return LINE7_JUNCTION_CROSS_OR_T;
    }
    /* 2. 左岔口：最左 3 路（bit6..4）连续见黑，且最右 2 路（bit1..0）为白（如 0x70/0x78/0x7C） */
    if((pattern & 0x70U) == 0x70U && (pattern & 0x03U) == 0U)
    {
        return LINE7_JUNCTION_LEFT;
    }
    /* 3. 右岔口：与左岔口严格镜像对称（如 0x07/0x0F/0x1F） */
    if((pattern & 0x07U) == 0x07U && (pattern & 0x60U) == 0U)
    {
        return LINE7_JUNCTION_RIGHT;
    }
    return LINE7_JUNCTION_NONE;
}

TrackingStatus Line7_Status(uint8_t pattern)
{
    uint8_t sharp;
    int error, magnitude;
    if(pattern == 0) return TRACKING_ALL_WHITE;
    if(pattern == 0x7F && TRACK_ALL_BLACK_IS_STOP) return TRACKING_ALL_BLACK;
    if(Line7_Cross(pattern)) return TRACKING_CROSS_ROAD;
    if(Line7_Ambiguous(pattern)) return TRACKING_AMBIGUOUS;
    sharp = Line7_Sharp(pattern);
    if(sharp == 1) return TRACKING_LEFT_90;
    if(sharp == 2) return TRACKING_RIGHT_90;
    error = Line7_Error(pattern);
    magnitude = abs(error);
    if(magnitude <= 10) return TRACKING_STRAIGHT;
    if(magnitude >= 67) return error > 0 ? TRACKING_LEFT_SHARP : TRACKING_RIGHT_SHARP;
    if(magnitude >= 34) return error > 0 ? TRACKING_LEFT_TURN : TRACKING_RIGHT_TURN;
    return error > 0 ? TRACKING_LEFT_SLIGHT : TRACKING_RIGHT_SLIGHT;
}

