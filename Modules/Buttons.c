#include "Buttons.h"
#include <string.h>

void Buttons_Init(Buttons *b, uint32_t debounce_ms, uint32_t long_ms)
{
    memset(b, 0, sizeof(*b));
    b->debounce_ms = debounce_ms;
    b->long_ms = long_ms;
    b->blocked = 1;
}

KeyEvent Buttons_Update(Buttons *b, uint32_t now, uint8_t up, uint8_t down)
{
    uint8_t i, released[2] = {0, 0};
    if(b->blocked)
    {
        /* A button held across reset must not arm a motor. */
        if(!up && !down) b->blocked = 0;
        return KEY_NONE;
    }
    for(i = 0; i < 2; i++)
    {
        uint8_t raw = (uint8_t)((i == 0 ? up : down) != 0);
        if(raw != b->candidate[i])
        {
            b->candidate[i] = raw;
            b->changed_at[i] = now;
        }
        if(b->stable[i] != b->candidate[i] &&
           (uint32_t)(now - b->changed_at[i]) >= b->debounce_ms)
        {
            b->stable[i] = b->candidate[i];
            if(b->stable[i])
            {
                b->pressed_at[i] = now;
                b->handled[i] = 0;
            }
            else released[i] = 1;
        }
    }

    /* A combination stops on press; suppress both individual releases. */
    if(b->stable[0] && b->stable[1] && !b->combo_active)
    {
        b->combo_active = 1;
        b->handled[0] = b->handled[1] = 1;
        return KEY_BOTH_SHORT;
    }
    if(b->combo_active)
    {
        if(!b->stable[0] && !b->stable[1]) b->combo_active = 0;
        return KEY_NONE;
    }
    for(i = 0; i < 2; i++)
    {
        if(!b->handled[i] && b->stable[i] && b->candidate[i] && !b->candidate[1 - i] &&
           (uint32_t)(now - b->pressed_at[i]) >= b->long_ms)
        {
            b->handled[i] = 1;
            return i == 0 ? KEY_UP_LONG : KEY_DOWN_LONG;
        }
        if(released[i] && !b->handled[i])
        {
            b->handled[i] = 1;
            return i == 0 ? KEY_UP_SHORT : KEY_DOWN_SHORT;
        }
    }
    return KEY_NONE;
}
