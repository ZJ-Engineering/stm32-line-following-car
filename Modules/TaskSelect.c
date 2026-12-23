#include "TaskSelect.h"
#include <string.h>

void TaskSelect_Init(TaskSelect *ts, const TaskSelectConfig *cfg)
{
    memset(ts, 0, sizeof(*ts));
    if(!cfg) return;
    ts->config = *cfg;
    if(ts->config.task_count == 0U) ts->config.task_count = 1U;
    if(ts->config.param_max < ts->config.param_min) ts->config.param_max = ts->config.param_min;
    if(ts->config.param_step <= 0) ts->config.param_step = 1;
    ts->task_id = 1U;
    ts->param = ts->config.param_min;
    ts->state = TASK_SEL_IDLE;
}

void TaskSelect_Finish(TaskSelect *ts)
{
    if(!ts) return;
    ts->state = TASK_SEL_IDLE;
    ts->just_started = 0U;
    ts->just_stopped = 1U;
}

uint32_t TaskSelect_RemainMs(const TaskSelect *ts, uint32_t now)
{
    uint32_t elapsed;
    if(!ts || ts->state != TASK_SEL_COUNTDOWN) return 0UL;
    elapsed = (uint32_t)(now - ts->countdown_since);
    return elapsed >= ts->config.countdown_ms ? 0UL : (ts->config.countdown_ms - elapsed);
}

TaskSelectState TaskSelect_Update(TaskSelect *ts, uint32_t now, KeyEvent evt)
{
    if(!ts) return TASK_SEL_IDLE;
    ts->just_started = 0U;
    ts->just_stopped = 0U;

    if(ts->state == TASK_SEL_IDLE)
    {
        if(evt == KEY_UP_SHORT)
        {
            ts->task_id = (uint8_t)((ts->task_id % ts->config.task_count) + 1U);
        }
        else if(evt == KEY_DOWN_SHORT)
        {
            int32_t next = (int32_t)ts->param + (int32_t)ts->config.param_step;
            if(next > (int32_t)ts->config.param_max) next = (int32_t)ts->config.param_min;
            ts->param = (int16_t)next;
        }
        else if(evt == KEY_DOWN_LONG)
        {
            if(ts->config.countdown_ms == 0UL)
            {
                ts->state = TASK_SEL_RUNNING;
                ts->just_started = 1U;
            }
            else
            {
                ts->state = TASK_SEL_COUNTDOWN;
                ts->countdown_since = now;
            }
        }
        return ts->state;
    }

    /* 倒计时或运行态中：双键急停或长按 K2 立即中止回到待机态 */
    if(evt == KEY_BOTH_SHORT || evt == KEY_DOWN_LONG)
    {
        ts->state = TASK_SEL_IDLE;
        ts->just_stopped = 1U;
        return ts->state;
    }

    if(ts->state == TASK_SEL_COUNTDOWN)
    {
        if((uint32_t)(now - ts->countdown_since) >= ts->config.countdown_ms)
        {
            ts->state = TASK_SEL_RUNNING;
            ts->just_started = 1U;
        }
    }
    return ts->state;
}
