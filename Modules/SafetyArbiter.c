#include "SafetyArbiter.h"
#include <string.h>

void Safety_Init(SafetyArbiter *sa)
{
    if(!sa) return;
    memset(sa, 0, sizeof(*sa));
    sa->reason = SAFETY_STOP_IDLE;
}

static SafetyReason Safety_InspectDevices(uint8_t req, const SafetyHealth *h, uint8_t is_running)
{
    if(!h) return SAFETY_STOP_RUNTIME;
    if(h->runtime_fault)  return SAFETY_STOP_RUNTIME;
    if(h->emergency_stop) return SAFETY_STOP_EMERGENCY;

    if(req & SAFETY_DEV_GYRO)
    {
        if(h->fault_mask & SAFETY_DEV_GYRO) return SAFETY_STOP_GYRO_LOST;
        if(!(h->ready_mask & SAFETY_DEV_GYRO)) return is_running ? SAFETY_STOP_GYRO_LOST : SAFETY_STOP_GYRO_UNREADY;
        if(!(h->fresh_mask & SAFETY_DEV_GYRO)) return SAFETY_STOP_GYRO_LOST;
    }
    if(req & SAFETY_DEV_RANGE)
    {
        if(h->fault_mask & SAFETY_DEV_RANGE) return SAFETY_STOP_RANGE_LOST;
        if(!(h->ready_mask & SAFETY_DEV_RANGE)) return SAFETY_STOP_RANGE_MISSING;
        if(!(h->fresh_mask & SAFETY_DEV_RANGE)) return is_running ? SAFETY_STOP_RANGE_LOST : SAFETY_STOP_RANGE_MISSING;
    }
    if(req & SAFETY_DEV_ODOM)
    {
        if((h->fault_mask & SAFETY_DEV_ODOM) ||
           !(h->ready_mask & SAFETY_DEV_ODOM) ||
           !(h->fresh_mask & SAFETY_DEV_ODOM))
        {
            return SAFETY_STOP_ODOM_LOST;
        }
    }
    if(req & SAFETY_DEV_VISION)
    {
        if((h->fault_mask & SAFETY_DEV_VISION) ||
           !(h->ready_mask & SAFETY_DEV_VISION) ||
           !(h->fresh_mask & SAFETY_DEV_VISION))
        {
            return SAFETY_STOP_VISION_LOST;
        }
    }
    return SAFETY_OK;
}

SafetyReason Safety_CheckReadiness(uint8_t required_devs, const SafetyHealth *h)
{
    return Safety_InspectDevices(required_devs, h, 0U);
}

uint8_t Safety_RequestStart(SafetyArbiter *sa, uint8_t required_devs, const SafetyHealth *h)
{
    SafetyReason check;
    if(!sa) return 0U;
    sa->running = 0U;
    sa->required_devs = required_devs;

    /* 存在尚未人工确认的锁存故障时，禁止直接重启 */
    if(sa->latched_fault) return 0U;

    check = Safety_InspectDevices(required_devs, h, 0U);
    if(check != SAFETY_OK)
    {
        sa->reason = check;
        if(check == SAFETY_STOP_RUNTIME || check == SAFETY_STOP_EMERGENCY)
        {
            sa->latched_fault = 1U;
        }
        return 0U;
    }

    sa->running = 1U;
    sa->reason = SAFETY_OK;
    return 1U;
}

void Safety_StopNormal(SafetyArbiter *sa)
{
    if(!sa) return;
    sa->running = 0U;
    if(!sa->latched_fault) sa->reason = SAFETY_STOP_IDLE;
}

void Safety_Acknowledge(SafetyArbiter *sa)
{
    if(!sa) return;
    /* 只清锁存标志，严格保持停车态，防止清故障瞬间误冲出去 */
    sa->running = 0U;
    sa->latched_fault = 0U;
    sa->reason = SAFETY_STOP_IDLE;
}

SafetyReason Safety_Arbitrate(SafetyArbiter *sa, const SafetyHealth *h,
                              RangeGate *optional_rg, uint32_t now,
                              int8_t *left, int8_t *right)
{
    SafetyReason check;
    if(!left || !right) return SAFETY_STOP_RUNTIME;
    if(!sa)
    {
        *left = *right = 0;
        return SAFETY_STOP_RUNTIME;
    }

    /* 即使在待机态，若发生了 Runtime 故障或急停也立即更新锁存原因 */
    if(h && (h->runtime_fault || h->emergency_stop))
    {
        sa->running = 0U;
        sa->latched_fault = 1U;
        sa->reason = h->runtime_fault ? SAFETY_STOP_RUNTIME : SAFETY_STOP_EMERGENCY;
        *left = *right = 0;
        return sa->reason;
    }

    if(!sa->running || sa->latched_fault)
    {
        *left = *right = 0;
        return sa->reason;
    }

    check = Safety_InspectDevices(sa->required_devs, h, 1U);
    if(check != SAFETY_OK)
    {
        sa->running = 0U;
        sa->latched_fault = 1U;
        sa->reason = check;
        *left = *right = 0;
        return sa->reason;
    }

    /* 若任务声明必需测距，或可选测距当前在线有效，统一执行前向分量避障限幅 */
    if(optional_rg && ((sa->required_devs & SAFETY_DEV_RANGE) ||
                       (h && (h->ready_mask & SAFETY_DEV_RANGE) && (h->fresh_mask & SAFETY_DEV_RANGE))))
    {
        RangeGate_Apply(optional_rg, now, left, right);
        /* 若 RangeGate 在 Limit 内刚检测到 stale 超时且该外设是任务必需的，立即锁停 */
        if((sa->required_devs & SAFETY_DEV_RANGE) && optional_rg->fault)
        {
            sa->running = 0U;
            sa->latched_fault = 1U;
            sa->reason = SAFETY_STOP_RANGE_LOST;
            *left = *right = 0;
            return sa->reason;
        }
    }

    sa->reason = SAFETY_OK;
    return SAFETY_OK;
}

const char *Safety_ReasonText(SafetyReason reason)
{
    switch(reason)
    {
        case SAFETY_OK:                 return "RUN: OK";
        case SAFETY_STOP_IDLE:          return "IDLE: READY";
        case SAFETY_STOP_RUNTIME:       return "ERR: RUNTIME";
        case SAFETY_STOP_EMERGENCY:     return "STOP: EMERGENCY";
        case SAFETY_STOP_GYRO_UNREADY:  return "WAIT: GYRO CAL";
        case SAFETY_STOP_GYRO_LOST:     return "ERR: GYRO LOST";
        case SAFETY_STOP_RANGE_MISSING: return "ERR: NO RANGE";
        case SAFETY_STOP_RANGE_LOST:    return "ERR: RANGE LOST";
        case SAFETY_STOP_ODOM_LOST:     return "ERR: ODOM/STALL";
        case SAFETY_STOP_VISION_LOST:   return "ERR: NO VISION";
        default:                        return "ERR: UNKNOWN";
    }
}
