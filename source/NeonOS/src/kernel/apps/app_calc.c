#include "../apps.h"
#include "../wm.h"
#include "../gfx.h"
#include "../audio.h"
#include "../string.h"

typedef struct {
    int64_t acc;
    int64_t cur;
    char    op;
    bool    entering;
    bool    div_zero;
} CalcState;

static CalcState g_calc;

static const char* const g_calc_keys[16] = {
    "7","8","9","/",
    "4","5","6","*",
    "1","2","3","-",
    "C","0","=","+"
};

static void calc_apply(void) {
    if (g_calc.op == 0) {
        g_calc.acc = g_calc.cur;
    } else if (g_calc.op == '+') {
        g_calc.acc += g_calc.cur;
    } else if (g_calc.op == '-') {
        g_calc.acc -= g_calc.cur;
    } else if (g_calc.op == '*') {
        g_calc.acc *= g_calc.cur;
    } else if (g_calc.op == '/') {
        if (g_calc.cur == 0) {
            g_calc.div_zero = true;
            g_calc.acc = 0;
        } else {
            g_calc.acc /= g_calc.cur;
        }
    }
    g_calc.cur = g_calc.acc;
}

static void calc_press(char ch) {
    if (ch == 'C' || ch == 'c') {
        memset(&g_calc, 0, sizeof(g_calc));
        audio_play_click();
        return;
    }
    g_calc.div_zero = false;
    if (ch >= '0' && ch <= '9') {
        if (!g_calc.entering) {
            g_calc.cur = 0;
            g_calc.entering = true;
        }
        if (g_calc.cur < 999999999LL && g_calc.cur > -999999999LL) {
            g_calc.cur = g_calc.cur * 10 + (ch - '0');
        }
        audio_play_click();
    } else if (ch == '\b') {
        g_calc.cur /= 10;
        audio_play_click();
    } else if (ch == '+' || ch == '-' || ch == '*' || ch == '/') {
        if (g_calc.entering) {
            calc_apply();
            g_calc.entering = false;
        }
        g_calc.op = ch;
        audio_play_click();
    } else if (ch == '=' || ch == '\n') {
        calc_apply();
        g_calc.op = 0;
        g_calc.entering = false;
        audio_play_open();
    }
}

static void calc_render(Window* win, int32_t cx, int32_t cy, int32_t cw, int32_t ch) {
    (void)win;
    gfx_fill_rect(cx, cy, cw, ch, rgb(12, 18, 36));

    /* Display screen */
    int32_t dw = cw - 20;
    gfx_fill_rounded_rect(cx + 10, cy + 10, dw, 50, 7, rgb(7, 13, 26));
    gfx_draw_rounded_rect(cx + 10, cy + 10, dw, 50, 7, rgb(0, 215, 235));

    char disp[32];
    if (g_calc.div_zero) {
        strcpy(disp, "ERR: DIV/0");
    } else {
        ksnprintf(disp, sizeof(disp), "%ld", (long)g_calc.cur);
    }
    int32_t tw = gfx_text_width(disp) * 2;
    gfx_draw_text_scaled(cx + 10 + dw - tw - 10, cy + 20, disp, rgb(0, 250, 220), 2);
    if (g_calc.op) {
        gfx_draw_char(cx + 18, cy + 16, g_calc.op, rgb(255, 110, 195));
    }

    /* 4x4 Button Grid */
    int32_t bw = (cw - 20 - 18) / 4;
    int32_t bh = 38;
    for (int r = 0; r < 4; r++) {
        for (int c = 0; c < 4; c++) {
            int idx = r * 4 + c;
            int32_t bx = cx + 10 + c * (bw + 6);
            int32_t by = cy + 70 + r * (bh + 6);
            const char* k = g_calc_keys[idx];
            bool is_op = (c == 3 || k[0] == '=');
            bool is_clr = (k[0] == 'C');
            uint32_t bg = is_clr ? rgb(128, 32, 62)
                        : (is_op ? rgb(30, 56, 112) : rgb(22, 32, 60));
            uint32_t br = is_clr ? rgb(255, 85, 130)
                        : (is_op ? rgb(0, 225, 255) : rgb(52, 78, 124));
            gfx_fill_rounded_rect(bx, by, bw, bh, 6, bg);
            gfx_draw_rounded_rect(bx, by, bw, bh, 6, br);
            gfx_draw_text(bx + (bw - 8) / 2, by + (bh - 16) / 2, k, rgb(242, 250, 255));
        }
    }
}

static void calc_mouse(Window* win, int32_t lx, int32_t ly, const MouseState* m) {
    if (!m->left_pressed) return;
    int32_t cw = win->w - 4;
    int32_t bw = (cw - 20 - 18) / 4;
    int32_t bh = 38;
    for (int r = 0; r < 4; r++) {
        for (int c = 0; c < 4; c++) {
            int32_t bx = 10 + c * (bw + 6);
            int32_t by = 70 + r * (bh + 6);
            if (lx >= bx && lx < bx + bw && ly >= by && ly < by + bh) {
                calc_press(g_calc_keys[r * 4 + c][0]);
                return;
            }
        }
    }
}

static void calc_key(Window* win, const KeyEvent* ev) {
    (void)win;
    if (!ev->pressed) return;
    calc_press((char)ev->key);
}

void app_calc_register(void) {
    memset(&g_calc, 0, sizeof(g_calc));
    g_calc.cur = 0;
    wm_register_app(APP_CALC, "NeonCalc",
                    752, 376, 250, 282, rgb(155, 95, 255),
                    calc_render, calc_mouse, calc_key, NULL, &g_calc);
}
