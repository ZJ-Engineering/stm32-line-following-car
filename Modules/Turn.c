#include "Turn.h"
#include <string.h>

static void Turn_StartInternal(Turn *t, const TurnConfig *cfg, int8_t direction,
                               uint32_t now, uint8_t force_zero_advance)
{
    TurnConfig copy;
    memset(t, 0, sizeof(*t));
    t->state = TURN_FAILED;
    if(!cfg) return;
    copy = *cfg;
    if(force_zero_advance) copy.advance_ms = 0;

    t->config = copy;
    t->direction = direction;
    t->start = now;
    t->target_lines = copy.pass_lines ? copy.pass_lines : 1U;

    /* 参数合法性检查：防止非法方向、超限占空比或时间窗矛盾 */
    if((direction != 1 && direction != -1) ||
       !copy.duty || copy.duty > 100U ||
       copy.inner_duty < -100 || copy.inner_duty > 100 ||
       copy.advance_ms >= copy.timeout_ms ||
       copy.min_turn_ms >= copy.timeout_ms - copy.advance_ms ||
       copy.settle_ms >= copy.timeout_ms - copy.advance_ms - copy.min_turn_ms)
    {
        return;
    }

    if(copy.advance_ms == 0U)
    {
        t->turning_since = now;
        t->state = TURN_SEEK;
    }
    else
    {
        t->state = TURN_ADVANCE;
    }
}

void Turn_Start(Turn *t, const TurnConfig *cfg, int8_t direction, uint32_t now)
{
    Turn_StartInternal(t, cfg, direction, now, 0U);
}

void Turn_StartUturn(Turn *t, const TurnConfig *cfg, int8_t direction, uint32_t now)
{
    Turn_StartInternal(t, cfg, direction, now, 1U);
}

static TurnState Turn_Step(Turn *t, uint32_t now, uint8_t departed, uint8_t centered,
                           uint8_t angle_ready, int8_t *left, int8_t *right)
{
    int8_t outer, inner;
    if(!left || !right) return TURN_FAILED;
    *left = 0;
    *right = 0;
    if(!t || (t->state != TURN_SEEK && t->state != TURN_ADVANCE))
    {
        return t ? t->state : TURN_FAILED;
    }

    /* 超时具有最高优先级：立刻刹车并锁死失败状态 */
    if((uint32_t)(now - t->start) >= t->config.timeout_ms)
    {
        t->state = TURN_FAILED;
        return t->state;
    }

    /* 阶段 1：直行前移，让车体旋转中心压到路口中心 */
    if(t->state == TURN_ADVANCE)
    {
        if((uint32_t)(now - t->start) < t->config.advance_ms)
        {
            *left = (int8_t)t->config.duty;
            *right = (int8_t)t->config.duty;
            return t->state;
        }
        t->turning_since = now;
        t->state = TURN_SEEK;
    }

    /* 阶段 2：旋转找线，必须先看到“已离开旧线”才允许重新捕线 */
    if(departed && !centered)
    {
        t->left_line = 1U;
        t->on_line_prev = 0U;
    }

    if(t->left_line && centered && !departed && angle_ready &&
       (uint32_t)(now - t->turning_since) >= t->config.min_turn_ms)
    {
        /* 如果需要跨过中间线（pass_lines > 1），前几条线只计数不刹车 */
        if(!t->on_line_prev)
        {
            t->on_line_prev = 1U;
            if(t->lines_seen + 1U < t->target_lines)
            {
                t->lines_seen++;
                t->left_line = 0U; /* 必须再次离开这条中间线后，才接受下一条目标线 */
            }
        }

        if(t->lines_seen + 1U >= t->target_lines && t->on_line_prev)
        {
            if(!t->confirming)
            {
                t->confirming = 1U;
                t->center_since = now;
            }
            if((uint32_t)(now - t->center_since) >= t->config.settle_ms)
            {
                t->lines_seen = t->target_lines;
                t->state = TURN_DONE;
            }
            return t->state; /* 确认期间保持双轮刹车（0, 0），避免冲过新黑线 */
        }
    }

    t->confirming = 0U;
    outer = (int8_t)t->config.duty;
    inner = t->config.inner_duty;
    /* 左转 (+1)：右轮前进，左轮按 inner_duty（0 或反转）；右转 (-1) 镜像对称 */
    if(t->direction > 0)
    {
        *left = inner;
        *right = outer;
    }
    else
    {
        *left = outer;
        *right = inner;
    }
    return t->state;
}

TurnState Turn_Update(Turn *t, uint32_t now, uint8_t departed, uint8_t centered,
                      int8_t *left, int8_t *right)
{
    return Turn_Step(t, now, departed, centered, 1U, left, right);
}

TurnState Turn_UpdateWithGyro(Turn *t, uint32_t now, uint8_t departed, uint8_t centered,
                              float turned_abs_deg, float min_angle_deg,
                              int8_t *left, int8_t *right)
{
    uint8_t ready = (uint8_t)(turned_abs_deg >= min_angle_deg);
    return Turn_Step(t, now, departed, centered, ready, left, right);
}
