#include "CmdTune.h"
#include <math.h>
#include <string.h>

static char CmdTune_Upper(char c)
{
    return (c >= 'a' && c <= 'z') ? (char)(c - ('a' - 'A')) : c;
}

static uint8_t CmdTune_EqNoCase(const char *a, uint8_t a_len, const char *b)
{
    uint8_t i = 0U;
    if(!a || !b) return 0U;
    while(i < a_len && b[i] != '\0')
    {
        if(CmdTune_Upper(a[i]) != CmdTune_Upper(b[i])) return 0U;
        i++;
    }
    return (uint8_t)(i == a_len && b[i] == '\0');
}

/* 轻量浮点解析：支持可选符号 +/-、整数与小数部分，不依赖 sscanf */
static uint8_t CmdTune_ParseFloat(const char *s, uint8_t len, float *out)
{
    uint8_t i = 0U, neg = 0U, has_digit = 0U;
    double val = 0.0, scale = 0.1;
    if(!s || !out || len == 0U) return 0U;

    while(i < len && (s[i] == ' ' || s[i] == '\t')) i++;
    while(len > i && (s[len - 1U] == ' ' || s[len - 1U] == '\t')) len--;
    if(i >= len) return 0U;

    if(s[i] == '-') { neg = 1U; i++; }
    else if(s[i] == '+') { i++; }

    while(i < len && s[i] >= '0' && s[i] <= '9')
    {
        has_digit = 1U;
        val = val * 10.0 + (double)(s[i] - '0');
        if(val > 1e7) return 0U;
        i++;
    }
    if(i < len && s[i] == '.')
    {
        i++;
        while(i < len && s[i] >= '0' && s[i] <= '9')
        {
            has_digit = 1U;
            val += (double)(s[i] - '0') * scale;
            scale *= 0.1;
            i++;
        }
    }
    if(!has_digit || i != len) return 0U;
    {
        float res = (float)(neg ? -val : val);
        if(!isfinite(res)) return 0U;
        *out = res;
    }
    return 1U;
}

static uint8_t CmdTune_StartsWithNoCase(const char *a, uint8_t a_len, const char *prefix)
{
    uint8_t i = 0U;
    if(!a || !prefix) return 0U;
    while(prefix[i] != '\0')
    {
        if(i >= a_len || CmdTune_Upper(a[i]) != CmdTune_Upper(prefix[i])) return 0U;
        i++;
    }
    return (uint8_t)(i == a_len || a[i] == ' ' || a[i] == '\t');
}

static CmdTuneEvent CmdTune_EvalLine(CmdTune *ct)
{
    uint8_t start = 0U, end = ct->used, eq = 0U, name_end, i;
    float value = 0.0f;

    while(start < end && (ct->line[start] == ' ' || ct->line[start] == '\t')) start++;
    while(end > start && (ct->line[end - 1U] == ' ' || ct->line[end - 1U] == '\t')) end--;
    if(start == end) return CMD_TUNE_NONE; /* 空行静默忽略 */

    if(CmdTune_EqNoCase(&ct->line[start], (uint8_t)(end - start), "STOP")) return CMD_TUNE_STOP;
    if(CmdTune_EqNoCase(&ct->line[start], (uint8_t)(end - start), "GO"))   return CMD_TUNE_GO;
    if(CmdTune_EqNoCase(&ct->line[start], (uint8_t)(end - start), "?") ||
       CmdTune_EqNoCase(&ct->line[start], (uint8_t)(end - start), "LIST")) return CMD_TUNE_QUERY;
    if(CmdTune_EqNoCase(&ct->line[start], (uint8_t)(end - start), "TRACE") ||
       CmdTune_EqNoCase(&ct->line[start], (uint8_t)(end - start), "DUMP")) return CMD_TUNE_TRACE;
    if(CmdTune_EqNoCase(&ct->line[start], (uint8_t)(end - start), "RESET") ||
       CmdTune_EqNoCase(&ct->line[start], (uint8_t)(end - start), "DEFAULT"))
    {
        return ct->locked ? CMD_TUNE_LOCKED : CMD_TUNE_RESET;
    }
    if(CmdTune_StartsWithNoCase(&ct->line[start], (uint8_t)(end - start), "BENCH"))
    {
        uint8_t arg_start = (uint8_t)(start + 5U);
        uint8_t arg_len = 0U;
        while(arg_start < end && (ct->line[arg_start] == ' ' || ct->line[arg_start] == '\t')) arg_start++;
        while(arg_start + arg_len < end && arg_len < (CMD_TUNE_LINE_MAX - 1U))
        {
            ct->last_arg[arg_len] = ct->line[arg_start + arg_len];
            arg_len++;
        }
        ct->last_arg[arg_len] = '\0';
        return CMD_TUNE_BENCH;
    }

    /* 查找 '=' 分隔符 */
    for(eq = start; eq < end; eq++)
    {
        if(ct->line[eq] == '=') break;
    }
    if(eq == start || eq >= end - 1U) return CMD_TUNE_INVALID;

    name_end = eq;
    while(name_end > start && (ct->line[name_end - 1U] == ' ' || ct->line[name_end - 1U] == '\t'))
    {
        name_end--;
    }
    if(name_end == start) return CMD_TUNE_INVALID;

    if(!CmdTune_ParseFloat(&ct->line[eq + 1U], (uint8_t)(end - eq - 1U), &value))
    {
        return CMD_TUNE_INVALID;
    }

    for(i = 0U; i < ct->count; i++)
    {
        const TuneParam *p = &ct->table[i];
        if(p->name && p->target && CmdTune_EqNoCase(&ct->line[start], (uint8_t)(name_end - start), p->name))
        {
            if(ct->locked) return CMD_TUNE_LOCKED;
            /* 严格安全范围与有限性检查：超范围直接拒绝，绝不把原值改坏 */
            if(!isfinite(p->min_val) || !isfinite(p->max_val) ||
               value < p->min_val || value > p->max_val) return CMD_TUNE_INVALID;
            *(p->target) = value;
            ct->last_name = p->name;
            ct->last_value = value;
            return CMD_TUNE_PARAM;
        }
    }
    return CMD_TUNE_INVALID;
}

void CmdTune_Init(CmdTune *ct, const TuneParam *table, uint8_t count)
{
    memset(ct, 0, sizeof(*ct));
    ct->table = table;
    ct->count = count;
}

void CmdTune_SetLocked(CmdTune *ct, uint8_t locked)
{
    if(!ct) return;
    ct->locked = locked ? 1U : 0U;
}

CmdTuneEvent CmdTune_Push(CmdTune *ct, uint8_t byte)
{
    CmdTuneEvent evt;
    if(!ct) return CMD_TUNE_NONE;

    if(byte == '\r' || byte == '\n')
    {
        if(ct->overflow)
        {
            ct->used = 0U;
            ct->overflow = 0U;
            return CMD_TUNE_INVALID;
        }
        evt = CmdTune_EvalLine(ct);
        ct->used = 0U;
        return evt;
    }

    if(ct->overflow) return CMD_TUNE_NONE;
    if(ct->used >= CMD_TUNE_LINE_MAX)
    {
        ct->overflow = 1U;
        return CMD_TUNE_NONE;
    }
    ct->line[ct->used++] = (char)byte;
    return CMD_TUNE_NONE;
}
