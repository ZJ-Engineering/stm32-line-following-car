#include "CmdTune.h"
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
    *out = (float)(neg ? -val : val);
    return 1U;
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
            /* 严格安全范围检查：超范围直接拒绝，绝不把原值改坏 */
            if(value < p->min_val || value > p->max_val) return CMD_TUNE_INVALID;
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
