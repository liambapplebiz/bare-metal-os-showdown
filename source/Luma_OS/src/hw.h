#ifndef HW_H
#define HW_H

#include "base.h"

enum { EV_KEY = 1, EV_UP, EV_MOUSE };
enum { MOD_SHIFT = 1, MOD_CTRL = 2, MOD_ALT = 4, MOD_SUPER = 8 };

/* Physical set 1 make codes. Extended keys have bit 7 set. */
enum {
    KEY_ESC = 0x01, KEY_BACKSPACE = 0x0e, KEY_TAB = 0x0f,
    KEY_ENTER = 0x1c, KEY_SPACE = 0x39,
    KEY_F1 = 0x3b, KEY_F2, KEY_F3, KEY_F4, KEY_F5,
    KEY_F6, KEY_F7, KEY_F8, KEY_F9, KEY_F10,
    KEY_F11 = 0x57, KEY_F12,
    KEY_HOME = 0xc7, KEY_UP, KEY_PGUP, KEY_LEFT = 0xcb,
    KEY_RIGHT = 0xcd, KEY_END = 0xcf, KEY_DOWN, KEY_PGDN,
    KEY_INSERT, KEY_DELETE
};

typedef struct {
    int type, key, ch, mods;       /* ch is printable US ASCII on make, else 0 */
    int dx, dy, buttons, wheel;    /* right/down positive, L/R/M = 1/2/4, wheel up positive */
} Event;

typedef struct {
    int year, month, day, weekday, hour, minute, second; /* Sunday = 0 */
} DateTime;

typedef struct {
    u32 timer, keyboard, mouse, discarded;
} IrqStats;
void irq_stats(IrqStats *snapshot);

void hw_init(void);
u32 millis(void);
bool poll_event(Event *ev);
bool key_down(int key);
bool mouse_ready(void);
void read_rtc(DateTime *dt);
void sound_enable(bool enabled);
bool sound_enabled(void);
void sound_click(void);
void sound_boot(void);
void sound_tone(u32 hz, u32 duration_ms);
void hw_reboot(void);
void hw_poweroff(void);

#endif
