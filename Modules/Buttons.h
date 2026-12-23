#ifndef XC_BUTTONS_H
#define XC_BUTTONS_H
#include <stdint.h>

/* 双键消抖、长按与双键组合急停模块（Buttons）
 * 传入的 up/down 需先归一化为“1=按下，0=松开”。
 * 上电若按键按着不放会先锁定，等两键都松开后才生效，防上电误发车。 */
typedef enum {
    KEY_NONE = 0,
    KEY_UP_SHORT,
    KEY_DOWN_SHORT,
    KEY_UP_LONG,
    KEY_DOWN_LONG,
    KEY_BOTH_SHORT
} KeyEvent;

typedef struct {
    uint32_t debounce_ms, long_ms;
    uint8_t candidate[2], stable[2], handled[2], combo_active, blocked;
    uint32_t changed_at[2], pressed_at[2];
} Buttons;
void Buttons_Init(Buttons *b, uint32_t debounce_ms, uint32_t long_ms);
KeyEvent Buttons_Update(Buttons *b, uint32_t now, uint8_t up, uint8_t down);
#endif
