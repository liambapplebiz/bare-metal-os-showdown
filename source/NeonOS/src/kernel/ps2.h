#ifndef NEON_PS2_H
#define NEON_PS2_H

#include "types.h"

/* Special key codes (> 127) */
#define KEY_UP        0x80
#define KEY_DOWN      0x81
#define KEY_LEFT      0x82
#define KEY_RIGHT     0x83
#define KEY_HOME      0x84
#define KEY_END       0x85
#define KEY_DELETE    0x86
#define KEY_F1        0x91
#define KEY_F2        0x92

typedef struct {
    uint8_t scancode;
    uint8_t key;      /* ASCII or KEY_* */
    bool    pressed;
    bool    shift;
    bool    ctrl;
} KeyEvent;

typedef struct {
    int32_t x;
    int32_t y;
    int32_t dx;
    int32_t dy;
    bool    left;
    bool    right;
    bool    middle;
    bool    left_pressed;
    bool    left_released;
    bool    right_pressed;
} MouseState;

void ps2_init(int32_t screen_w, int32_t screen_h);

bool ps2_poll_key(KeyEvent* out);
bool ps2_key_down(uint8_t scancode);

void ps2_get_mouse(MouseState* out);
void ps2_clear_mouse_deltas(void);
void ps2_set_mouse_pos(int32_t x, int32_t y);

#endif
