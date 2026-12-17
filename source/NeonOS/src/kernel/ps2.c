#include "ps2.h"
#include "idt.h"
#include "io.h"
#include "string.h"

#define KEY_BUF_CAP 128

static volatile KeyEvent g_key_buf[KEY_BUF_CAP];
static volatile uint32_t g_key_head = 0;
static volatile uint32_t g_key_tail = 0;
static volatile bool     g_key_held[128];
static volatile bool     g_shift = false;
static volatile bool     g_ctrl = false;
static volatile bool     g_caps = false;
static volatile bool     g_ext_prefix = false;

static volatile int32_t  g_mouse_x = 512;
static volatile int32_t  g_mouse_y = 384;
static volatile int32_t  g_mouse_dx = 0;
static volatile int32_t  g_mouse_dy = 0;
static volatile uint8_t  g_mouse_btns = 0;
static volatile uint8_t  g_mouse_prev_btns = 0;
static volatile bool     g_left_pressed_latch = false;
static volatile bool     g_left_released_latch = false;
static volatile bool     g_right_pressed_latch = false;
static volatile uint8_t  g_mouse_cycle = 0;
static volatile uint8_t  g_mouse_pkt[3];
static int32_t           g_scr_w = 1024;
static int32_t           g_scr_h = 768;

static const char g_scancode_norm[128] = {
    0,  27, '1','2','3','4','5','6','7','8','9','0','-','=', '\b',
    '\t','q','w','e','r','t','y','u','i','o','p','[',']','\n', 0,
    'a','s','d','f','g','h','j','k','l',';','\'','`', 0, '\\',
    'z','x','c','v','b','n','m',',','.','/', 0, '*', 0, ' ',
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    '7','8','9','-','4','5','6','+','1','2','3','0','.', 0, 0, 0,
    0, 0
};

static const char g_scancode_shift[128] = {
    0,  27, '!','@','#','$','%','^','&','*','(',')','_','+', '\b',
    '\t','Q','W','E','R','T','Y','U','I','O','P','{','}','\n', 0,
    'A','S','D','F','G','H','J','K','L',':','"','~', 0, '|',
    'Z','X','C','V','B','N','M','<','>','?', 0, '*', 0, ' ',
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    '7','8','9','-','4','5','6','+','1','2','3','0','.', 0, 0, 0,
    0, 0
};

static void ps2_wait_write(void) {
    int timeout = 100000;
    while ((inb(0x64) & 0x02) && --timeout > 0) {}
}

static void ps2_wait_read(void) {
    int timeout = 100000;
    while (!(inb(0x64) & 0x01) && --timeout > 0) {}
}

static void ps2_mouse_write(uint8_t val) {
    ps2_wait_write();
    outb(0x64, 0xD4);
    ps2_wait_write();
    outb(0x60, val);
}

static uint8_t ps2_mouse_read(void) {
    ps2_wait_read();
    return inb(0x60);
}

static void key_push(uint8_t sc, uint8_t key, bool pressed) {
    uint32_t next = (g_key_tail + 1) % KEY_BUF_CAP;
    if (next == g_key_head) return;
    g_key_buf[g_key_tail].scancode = sc;
    g_key_buf[g_key_tail].key = key;
    g_key_buf[g_key_tail].pressed = pressed;
    g_key_buf[g_key_tail].shift = g_shift;
    g_key_buf[g_key_tail].ctrl = g_ctrl;
    g_key_tail = next;
}

static void ps2_keyboard_irq(InterruptFrame* frame) {
    (void)frame;
    uint8_t status = inb(0x64);
    if (!(status & 0x01) || (status & 0x20)) return;

    uint8_t sc = inb(0x60);
    if (sc == 0xE0) {
        g_ext_prefix = true;
        return;
    }

    bool released = (sc & 0x80) != 0;
    uint8_t code = sc & 0x7F;

    if (g_ext_prefix) {
        g_ext_prefix = false;
        uint8_t key = 0;
        if (code == 0x48) key = KEY_UP;
        else if (code == 0x50) key = KEY_DOWN;
        else if (code == 0x4B) key = KEY_LEFT;
        else if (code == 0x4D) key = KEY_RIGHT;
        else if (code == 0x47) key = KEY_HOME;
        else if (code == 0x4F) key = KEY_END;
        else if (code == 0x53) key = KEY_DELETE;
        if (code < 128) g_key_held[code] = !released;
        if (key) key_push(code, key, !released);
        return;
    }

    if (code < 128) g_key_held[code] = !released;

    if (code == 0x2A || code == 0x36) {
        g_shift = !released;
        return;
    }
    if (code == 0x1D) {
        g_ctrl = !released;
        return;
    }
    if (code == 0x3A && !released) {
        g_caps = !g_caps;
        return;
    }

    uint8_t ch = 0;
    if (code == 0x3B) ch = KEY_F1;
    else if (code == 0x3C) ch = KEY_F2;
    else if (code < 128) {
        char base = g_scancode_norm[code];
        if (base >= 'a' && base <= 'z') {
            bool upper = g_shift ^ g_caps;
            ch = (uint8_t)(upper ? g_scancode_shift[code] : base);
        } else {
            ch = (uint8_t)(g_shift ? g_scancode_shift[code] : base);
        }
    }

    if (ch) {
        key_push(code, ch, !released);
    }
}

static void ps2_mouse_irq(InterruptFrame* frame) {
    (void)frame;
    uint8_t status = inb(0x64);
    if (!(status & 0x01) || !(status & 0x20)) return;

    uint8_t data = inb(0x60);

    if (g_mouse_cycle == 0) {
        /* Mandatory PS/2 sync bit (bit 3) must be 1 */
        if (!(data & 0x08)) return;
        g_mouse_pkt[0] = data;
        g_mouse_cycle = 1;
    } else if (g_mouse_cycle == 1) {
        g_mouse_pkt[1] = data;
        g_mouse_cycle = 2;
    } else {
        g_mouse_pkt[2] = data;
        g_mouse_cycle = 0;

        uint8_t b0 = g_mouse_pkt[0];
        /* Discard overflow packets */
        if (b0 & 0xC0) return;

        int32_t dx = (int32_t)g_mouse_pkt[1];
        int32_t dy = (int32_t)g_mouse_pkt[2];
        if (b0 & 0x10) dx |= ~0xFF;
        if (b0 & 0x20) dy |= ~0xFF;

        g_mouse_dx += dx;
        g_mouse_dy -= dy; /* Screen Y grows downward */
        g_mouse_x = clamp_i32(g_mouse_x + dx, 0, g_scr_w - 1);
        g_mouse_y = clamp_i32(g_mouse_y - dy, 0, g_scr_h - 1);

        uint8_t new_btns = b0 & 0x07;
        uint8_t old_btns = g_mouse_btns;
        if ((new_btns & 1) && !(old_btns & 1)) g_left_pressed_latch = true;
        if (!(new_btns & 1) && (old_btns & 1)) g_left_released_latch = true;
        if ((new_btns & 2) && !(old_btns & 2)) g_right_pressed_latch = true;
        g_mouse_btns = new_btns;
    }
}

void ps2_init(int32_t screen_w, int32_t screen_h) {
    g_scr_w = screen_w;
    g_scr_h = screen_h;
    g_mouse_x = screen_w / 2;
    g_mouse_y = screen_h / 2;

    /* Flush controller output buffer */
    for (int i = 0; i < 64 && (inb(0x64) & 0x01); i++) {
        (void)inb(0x60);
    }

    /* Enable auxiliary PS/2 port (mouse) */
    ps2_wait_write();
    outb(0x64, 0xA8);

    /* Enable interrupts for both keyboard (bit 0) and mouse (bit 1) */
    ps2_wait_write();
    outb(0x64, 0x20);
    ps2_wait_read();
    uint8_t status = inb(0x60);
    status = (uint8_t)((status | 0x03) & ~0x30);
    ps2_wait_write();
    outb(0x64, 0x60);
    ps2_wait_write();
    outb(0x60, status);

    /* Mouse: Set Defaults (0xF6) */
    ps2_mouse_write(0xF6);
    (void)ps2_mouse_read();

    /* Mouse: Enable Packet Streaming (0xF4) */
    ps2_mouse_write(0xF4);
    (void)ps2_mouse_read();

    /* Register IRQ handlers */
    irq_register(1, ps2_keyboard_irq);
    irq_register(12, ps2_mouse_irq);

    serial_printf("[PS2] Keyboard (IRQ1) and Mouse (IRQ12) initialized (%dx%d bounds)\n",
                  screen_w, screen_h);
}

bool ps2_poll_key(KeyEvent* out) {
    if (g_key_head == g_key_tail) return false;
    *out = g_key_buf[g_key_head];
    g_key_head = (g_key_head + 1) % KEY_BUF_CAP;
    return true;
}

bool ps2_key_down(uint8_t scancode) {
    return (scancode < 128) ? g_key_held[scancode] : false;
}

void ps2_get_mouse(MouseState* out) {
    cli();
    out->x = g_mouse_x;
    out->y = g_mouse_y;
    out->dx = g_mouse_dx;
    out->dy = g_mouse_dy;
    out->left = (g_mouse_btns & 1) != 0;
    out->right = (g_mouse_btns & 2) != 0;
    out->middle = (g_mouse_btns & 4) != 0;
    out->left_pressed = g_left_pressed_latch;
    out->left_released = g_left_released_latch;
    out->right_pressed = g_right_pressed_latch;

    g_mouse_dx = 0;
    g_mouse_dy = 0;
    g_left_pressed_latch = false;
    g_left_released_latch = false;
    g_right_pressed_latch = false;
    g_mouse_prev_btns = g_mouse_btns;
    sti();
}

void ps2_clear_mouse_deltas(void) {
    cli();
    g_mouse_dx = 0;
    g_mouse_dy = 0;
    g_left_pressed_latch = false;
    g_left_released_latch = false;
    g_right_pressed_latch = false;
    sti();
}

void ps2_set_mouse_pos(int32_t x, int32_t y) {
    cli();
    g_mouse_x = clamp_i32(x, 0, g_scr_w - 1);
    g_mouse_y = clamp_i32(y, 0, g_scr_h - 1);
    sti();
}
