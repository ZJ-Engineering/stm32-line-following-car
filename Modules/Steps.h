#ifndef XC_STEPS_H
#define XC_STEPS_H
#include <stdint.h>
/* 程序表寿命须覆盖执行期。action 与 value 由调用方定义。
 * wait_event=0 到时切下一步，非零等待本步 completed，超时锁停。
 * 每帧最多转移一步，进入新步骤的那帧不得复用上步事件。 */
typedef struct {
    uint8_t action;
    int16_t value;
    uint32_t duration_ms;
    uint8_t wait_event;
} Step;
typedef enum { STEPS_IDLE, STEPS_RUNNING, STEPS_DONE, STEPS_TIMEOUT, STEPS_ABORTED } StepsState;
typedef struct {
    const Step *table;
    uint32_t since;
    uint16_t count, index;
    uint8_t entered;
    StepsState state;
} Steps;
void Steps_Start(Steps *s, const Step *table, uint16_t count, uint32_t now);
const Step *Steps_Current(const Steps *s);
StepsState Steps_Update(Steps *s, uint32_t now, uint8_t completed, uint8_t abort_run);
#endif
