#include "wm.h"
#include "gfx.h"
#include "memory.h"
#include "timer.h"
#include "idt.h"
#include "audio.h"
#include "string.h"
#include "io.h"

static Window     g_windows[WM_MAX_WINDOWS];
static int32_t    g_z_order[WM_MAX_WINDOWS]; /* Bottom -> Top */
static int32_t    g_z_count = 0;
static uint32_t*  g_wallpaper = NULL;
static BootInfo   g_boot_info;
static char       g_cpu_brand[64];

static int32_t    g_drag_win = -1;
static int32_t    g_drag_ox = 0;
static int32_t    g_drag_oy = 0;
static int32_t    g_mouse_owner = -1;

static void detect_cpu_brand(void) {
    uint32_t a, b, c, d;
    cpuid(0x80000000U, &a, &b, &c, &d);
    if (a >= 0x80000004U) {
        uint32_t regs[12];
        cpuid(0x80000002U, &regs[0], &regs[1], &regs[2], &regs[3]);
        cpuid(0x80000003U, &regs[4], &regs[5], &regs[6], &regs[7]);
        cpuid(0x80000004U, &regs[8], &regs[9], &regs[10], &regs[11]);
        memcpy(g_cpu_brand, regs, 48);
        g_cpu_brand[48] = '\0';
        /* Trim leading spaces */
        char* p = g_cpu_brand;
        while (*p == ' ') p++;
        if (p != g_cpu_brand) memmove(g_cpu_brand, p, strlen(p) + 1);
    } else {
        cpuid(0, &a, &b, &c, &d);
        uint32_t v[3] = { b, d, c };
        memcpy(g_cpu_brand, v, 12);
        g_cpu_brand[12] = '\0';
    }
    if (g_cpu_brand[0] == '\0') strcpy(g_cpu_brand, "x86_64 Generic CPU");
}

void wm_get_cpu_brand(char* out, size_t max_len) {
    strncpy(out, g_cpu_brand, max_len - 1);
    out[max_len - 1] = '\0';
}

const BootInfo* wm_get_boot_info(void) {
    return &g_boot_info;
}

static void generate_wallpaper(void) {
    int32_t w = gfx_width();
    int32_t h = gfx_height();
    g_wallpaper = (uint32_t*)kmalloc((size_t)w * (size_t)h * 4);
    if (!g_wallpaper) return;

    /* Render rich cosmic neon wallpaper into backbuffer, then snapshot it */
    gfx_reset_clip();
    gfx_fill_gradient_v(0, 0, w, h * 2 / 3, rgb(6, 10, 26), rgb(16, 22, 56));
    gfx_fill_gradient_v(0, h * 2 / 3, w, h - h * 2 / 3, rgb(18, 16, 52), rgb(10, 8, 28));

    /* Glowing aurora orbs */
    gfx_fill_circle_alpha(w / 4,     h / 3,     240, rgb(0, 175, 255), 14);
    gfx_fill_circle_alpha(w / 4,     h / 3,     150, rgb(0, 220, 255), 16);
    gfx_fill_circle_alpha(w * 3 / 4, h / 3 + 30, 260, rgb(170, 40, 240), 14);
    gfx_fill_circle_alpha(w * 3 / 4, h / 3 + 30, 150, rgb(255, 45, 160), 14);
    gfx_fill_circle_alpha(w / 2,     h * 2 / 3, 280, rgb(40, 120, 255), 12);

    /* Subtle starfield */
    ksrand(0xAE042026U);
    for (int i = 0; i < 120; i++) {
        int32_t sx = (int32_t)(krand() % (uint32_t)w);
        int32_t sy = (int32_t)(krand() % (uint32_t)(h * 2 / 3));
        uint8_t br = (uint8_t)(100 + (krand() % 155));
        uint32_t col = rgb(br, (uint8_t)(br > 20 ? br : 20), 255);
        gfx_put_pixel(sx, sy, col);
        if (i % 7 == 0) {
            gfx_blend_pixel(sx + 1, sy, col, 140);
            gfx_blend_pixel(sx - 1, sy, col, 140);
            gfx_blend_pixel(sx, sy + 1, col, 140);
            gfx_blend_pixel(sx, sy - 1, col, 140);
        }
    }

    /* Futuristic synthwave horizon grid in lower third */
    int32_t hy = h * 2 / 3;
    gfx_fill_rect_alpha(0, hy, w, 2, rgb(0, 235, 255), 110);
    for (int i = 1; i <= 9; i++) {
        int32_t gy = hy + i * i * 3;
        if (gy < h) {
            gfx_fill_rect_alpha(0, gy, w, 1, rgb(0, 210, 255), (uint8_t)(40 + i * 5));
        }
    }
    for (int i = -10; i <= 10; i++) {
        int32_t tx = w / 2 + i * 58;
        int32_t bx = w / 2 + i * 210;
        gfx_draw_line(tx, hy, bx, h, rgb(28, 38, 84));
    }

    memcpy(g_wallpaper, gfx_backbuffer(), (size_t)w * (size_t)h * 4);
}

void wm_init(const BootInfo* info) {
    g_boot_info = *info;
    memset(g_windows, 0, sizeof(g_windows));
    g_z_count = 0;
    detect_cpu_brand();
    generate_wallpaper();
    serial_printf("[WM] Desktop compositor ready; CPU: %s\n", g_cpu_brand);
}

Window* wm_register_app(AppId id, const char* title, int32_t x, int32_t y,
                        int32_t w, int32_t h, uint32_t accent,
                        WinRenderFn on_render, WinMouseFn on_mouse,
                        WinKeyFn on_key, WinTickFn on_tick, void* state) {
    if ((int)id < 0 || (int)id >= WM_MAX_WINDOWS) return NULL;
    Window* win = &g_windows[id];
    win->id = id;
    strncpy(win->title, title, sizeof(win->title) - 1);
    win->title[sizeof(win->title) - 1] = '\0';
    win->x = x;
    win->y = y;
    win->w = w;
    win->h = h;
    win->accent_color = accent;
    win->open = false;
    win->minimized = false;
    win->on_render = on_render;
    win->on_mouse = on_mouse;
    win->on_key = on_key;
    win->on_tick = on_tick;
    win->state = state;
    return win;
}

static void z_remove(int32_t id) {
    for (int32_t i = 0; i < g_z_count; i++) {
        if (g_z_order[i] == id) {
            for (int32_t j = i; j < g_z_count - 1; j++) {
                g_z_order[j] = g_z_order[j + 1];
            }
            g_z_count--;
            return;
        }
    }
}

void wm_focus_app(AppId id) {
    if ((int)id < 0 || (int)id >= APP_COUNT) return;
    if (!g_windows[id].open) return;
    g_windows[id].minimized = false;
    z_remove((int32_t)id);
    g_z_order[g_z_count++] = (int32_t)id;
}

void wm_open_app(AppId id) {
    if ((int)id < 0 || (int)id >= APP_COUNT) return;
    bool was_open = g_windows[id].open;
    g_windows[id].open = true;
    g_windows[id].minimized = false;
    wm_focus_app(id);
    if (!was_open) audio_play_open();
}

void wm_close_app(AppId id) {
    if ((int)id < 0 || (int)id >= APP_COUNT) return;
    g_windows[id].open = false;
    g_windows[id].minimized = false;
    z_remove((int32_t)id);
    audio_play_click();
}

void wm_toggle_app(AppId id) {
    if ((int)id < 0 || (int)id >= APP_COUNT) return;
    Window* w = &g_windows[id];
    if (!w->open) {
        wm_open_app(id);
    } else if (w->minimized) {
        w->minimized = false;
        wm_focus_app(id);
        audio_play_click();
    } else if (g_z_count > 0 && g_z_order[g_z_count - 1] == (int32_t)id) {
        w->minimized = true;
        audio_play_click();
    } else {
        wm_focus_app(id);
        audio_play_click();
    }
}

static int32_t get_focused_win(void) {
    for (int32_t i = g_z_count - 1; i >= 0; i--) {
        int32_t id = g_z_order[i];
        if (g_windows[id].open && !g_windows[id].minimized) return id;
    }
    return -1;
}

/* Draw sleek desktop system widget on top-right wallpaper area */
static void draw_desktop_hud(void) {
    int32_t w = gfx_width();
    int32_t hw = 248;
    int32_t hh = 132;
    int32_t hx = w - hw - 18;
    int32_t hy = WM_TOPBAR_H + 14;

    gfx_fill_rounded_rect_alpha(hx, hy, hw, hh, 10, rgb(9, 15, 34), 175);
    gfx_draw_rounded_rect(hx, hy, hw, hh, 10, rgb(36, 84, 140));

    gfx_draw_text(hx + 12, hy + 10, "NEONOS SYSTEM HUD", rgb(0, 238, 255));
    gfx_fill_rect_alpha(hx + 12, hy + 28, hw - 24, 1, rgb(0, 210, 255), 80);

    MemoryStats ms;
    memory_get_stats(&ms);
    uint64_t up_s = timer_ms() / 1000ULL;

    char buf[48];
    ksnprintf(buf, sizeof(buf), "ARCH:   x86_64 Long Mode");
    gfx_draw_text(hx + 12, hy + 36, buf, rgb(195, 220, 245));

    ksnprintf(buf, sizeof(buf), "RAM:    %lu MB (E820:%u)",
              (unsigned long)(ms.usable_ram_bytes / (1024 * 1024)), ms.e820_count);
    gfx_draw_text(hx + 12, hy + 54, buf, rgb(175, 235, 210));

    ksnprintf(buf, sizeof(buf), "HEAP:   %lu KB / %lu MB",
              (unsigned long)(ms.heap_used / 1024),
              (unsigned long)(ms.heap_total / (1024 * 1024)));
    gfx_draw_text(hx + 12, hy + 72, buf, rgb(200, 195, 255));

    ksnprintf(buf, sizeof(buf), "IRQs:   %lu  UP: %02lu:%02lu",
              (unsigned long)irq_get_total(),
              (unsigned long)(up_s / 60), (unsigned long)(up_s % 60));
    gfx_draw_text(hx + 12, hy + 90, buf, rgb(255, 195, 130));

    gfx_draw_text(hx + 12, hy + 110, "MODEL:  Gemini 4 Neon", rgb(255, 110, 195));
}

/* Draw Top Bar */
static void draw_topbar(const MouseState* m) {
    int32_t w = gfx_width();
    gfx_reset_clip();
    gfx_fill_rect_alpha(0, 0, w, WM_TOPBAR_H, rgb(8, 12, 28), 228);
    gfx_fill_rect(0, WM_TOPBAR_H - 1, w, 1, rgb(32, 86, 148));

    /* Left logo badge */
    gfx_fill_rounded_rect(10, 4, 22, 22, 5, rgb(0, 195, 255));
    gfx_draw_char(17, 7, 'N', rgb(6, 12, 28));
    gfx_draw_text(40, 7, "NeonOS", rgb(235, 248, 255));
    gfx_draw_text(96, 7, "x86_64", rgb(0, 230, 255));

    /* Active window indicator */
    int32_t foc = get_focused_win();
    if (foc >= 0) {
        gfx_draw_text(162, 7, "|", rgb(60, 88, 130));
        gfx_draw_text(178, 7, g_windows[foc].title, rgb(205, 225, 248));
    }

    /* Center badge */
    const char* mid = "GEMINI 4 NEON  *  1024x768 VBE";
    gfx_draw_text((w - gfx_text_width(mid)) / 2, 7, mid, rgb(140, 180, 230));

    /* Audio toggle button on right */
    int32_t aud_x = w - 186;
    bool aud_hov = (m->x >= aud_x && m->x < aud_x + 76 && m->y >= 3 && m->y < 27);
    gfx_fill_rounded_rect_alpha(aud_x, 4, 76, 22, 6,
        audio_is_muted() ? rgb(80, 28, 46) : (aud_hov ? rgb(24, 78, 118) : rgb(18, 48, 82)), 220);
    gfx_draw_rounded_rect(aud_x, 4, 76, 22, 6,
        audio_is_muted() ? rgb(255, 80, 110) : rgb(0, 220, 255));
    gfx_draw_text(aud_x + 12, 7, audio_is_muted() ? "MUTED" : "SFX ON",
                  audio_is_muted() ? rgb(255, 160, 180) : rgb(150, 248, 255));

    /* Real-time CMOS RTC clock */
    RtcTime rtc;
    rtc_read(&rtc);
    char clk[16];
    ksnprintf(clk, sizeof(clk), "%02u:%02u:%02u", rtc.hour, rtc.minute, rtc.second);
    gfx_fill_rounded_rect_alpha(w - 98, 4, 88, 22, 6, rgb(18, 28, 58), 220);
    gfx_draw_text(w - 86, 7, clk, rgb(235, 248, 255));
}

/* Custom crisp vector icon renderer for each of the 6 dock apps */
static void draw_dock_icon(AppId id, int32_t x, int32_t y, int32_t sz, bool hovered) {
    uint32_t bg = rgb(18, 28, 56);
    uint32_t border = hovered ? rgb(0, 245, 255) : rgb(52, 90, 148);
    if (hovered) bg = rgb(28, 46, 92);

    gfx_fill_rounded_rect(x, y, sz, sz, 9, bg);
    gfx_draw_rounded_rect(x, y, sz, sz, 9, border);

    int32_t cx = x + sz / 2;
    int32_t cy = y + sz / 2;
    switch (id) {
        case APP_TERMINAL:
            gfx_fill_rounded_rect(x + 5, y + 6, sz - 10, sz - 12, 4, rgb(8, 16, 24));
            gfx_draw_text(x + 9, y + 10, ">_", rgb(0, 255, 175));
            break;
        case APP_3D:
            gfx_draw_rect(cx - 9, cy - 9, 13, 13, rgb(0, 235, 255));
            gfx_draw_rect(cx - 4, cy - 4, 13, 13, rgb(255, 65, 185));
            gfx_draw_line(cx - 9, cy - 9, cx - 4, cy - 4, rgb(160, 190, 255));
            gfx_draw_line(cx + 3, cy - 9, cx + 8, cy - 4, rgb(160, 190, 255));
            gfx_draw_line(cx - 9, cy + 3, cx - 4, cy + 8, rgb(160, 190, 255));
            gfx_draw_line(cx + 3, cy + 3, cx + 8, cy + 8, rgb(160, 190, 255));
            break;
        case APP_PAINT:
            gfx_fill_circle(cx - 5, cy - 4, 4, rgb(255, 65, 145));
            gfx_fill_circle(cx + 5, cy - 4, 4, rgb(0, 235, 255));
            gfx_fill_circle(cx - 4, cy + 5, 4, rgb(255, 210, 45));
            gfx_fill_circle(cx + 5, cy + 5, 4, rgb(80, 255, 140));
            break;
        case APP_GAME:
            gfx_fill_rect(x + 7, y + 8, 7, 4, rgb(255, 65, 155));
            gfx_fill_rect(x + 16, y + 8, 7, 4, rgb(0, 235, 255));
            gfx_fill_rect(x + 25, y + 8, 6, 4, rgb(255, 200, 40));
            gfx_fill_circle(cx, cy + 1, 3, rgb(255, 255, 255));
            gfx_fill_rounded_rect(cx - 10, y + sz - 10, 20, 4, 2, rgb(0, 245, 255));
            break;
        case APP_CALC:
            gfx_fill_rect(x + 8, y + 7, sz - 16, 7, rgb(0, 210, 180));
            gfx_fill_rect(x + 8, y + 17, 6, 5, rgb(170, 200, 240));
            gfx_fill_rect(x + 16, y + 17, 6, 5, rgb(170, 200, 240));
            gfx_fill_rect(x + 24, y + 17, 6, 5, rgb(255, 140, 60));
            gfx_fill_rect(x + 8, y + 24, 6, 5, rgb(170, 200, 240));
            gfx_fill_rect(x + 16, y + 24, 6, 5, rgb(170, 200, 240));
            gfx_fill_rect(x + 24, y + 24, 6, 5, rgb(255, 80, 165));
            break;
        case APP_SYSMON:
            gfx_draw_line(x + 6, cy + 2, x + 12, cy + 2, rgb(0, 255, 165));
            gfx_draw_line(x + 12, cy + 2, x + 16, cy - 8, rgb(0, 255, 165));
            gfx_draw_line(x + 16, cy - 8, x + 21, cy + 8, rgb(0, 240, 255));
            gfx_draw_line(x + 21, cy + 8, x + 25, cy - 3, rgb(0, 240, 255));
            gfx_draw_line(x + 25, cy - 3, x + 31, cy - 3, rgb(255, 90, 190));
            break;
        default:
            break;
    }
}

static const char* const g_dock_labels[APP_COUNT] = {
    "Term", "3D", "Paint", "Arcade", "Calc", "SysMon"
};

static void get_dock_metrics(int32_t* dock_x, int32_t* dock_y, int32_t* dock_w, int32_t* slot_w) {
    *slot_w = 64;
    *dock_w = APP_COUNT * (*slot_w) + 24;
    *dock_x = (gfx_width() - *dock_w) / 2;
    *dock_y = gfx_height() - WM_DOCK_H - 8;
}

static void draw_dock(const MouseState* m) {
    int32_t dock_x, dock_y, dock_w, slot_w;
    get_dock_metrics(&dock_x, &dock_y, &dock_w, &slot_w);

    gfx_reset_clip();
    gfx_draw_shadow(dock_x, dock_y, dock_w, WM_DOCK_H, 16);
    gfx_fill_rounded_rect_alpha(dock_x, dock_y, dock_w, WM_DOCK_H, 16, rgb(10, 16, 36), 215);
    gfx_draw_rounded_rect(dock_x, dock_y, dock_w, WM_DOCK_H, 16, rgb(48, 102, 170));

    for (int i = 0; i < APP_COUNT; i++) {
        int32_t ix = dock_x + 12 + i * slot_w + (slot_w - 38) / 2;
        int32_t iy = dock_y + 5;
        bool hov = (m->x >= dock_x + 12 + i * slot_w &&
                    m->x <  dock_x + 12 + (i + 1) * slot_w &&
                    m->y >= dock_y && m->y < dock_y + WM_DOCK_H);

        draw_dock_icon((AppId)i, ix, iy, 38, hov);

        const char* lbl = g_dock_labels[i];
        int32_t lx = dock_x + 12 + i * slot_w + (slot_w - gfx_text_width(lbl)) / 2;
        gfx_draw_text(lx, dock_y + 43, lbl, hov ? rgb(0, 245, 255) : rgb(185, 210, 238));

        if (g_windows[i].open) {
            uint32_t dot = g_windows[i].minimized ? rgb(255, 190, 60) : rgb(0, 245, 255);
            gfx_fill_rounded_rect(dock_x + 12 + i * slot_w + slot_w / 2 - 8, dock_y + WM_DOCK_H - 5, 16, 3, 1, dot);
        }
    }
}

static void draw_window(Window* win, bool focused) {
    gfx_reset_clip();
    gfx_draw_shadow(win->x, win->y, win->w, win->h, 10);

    /* Main window body */
    gfx_fill_rounded_rect(win->x, win->y, win->w, win->h, 10, rgb(12, 18, 36));

    /* Title bar */
    uint32_t tb_top = focused ? rgb(22, 34, 68) : rgb(16, 24, 46);
    uint32_t tb_bot = focused ? rgb(14, 24, 52) : rgb(12, 18, 36);
    gfx_fill_gradient_v(win->x + 1, win->y + 1, win->w - 2, WM_TITLEBAR_H - 1, tb_top, tb_bot);
    gfx_fill_rect(win->x + 1, win->y + WM_TITLEBAR_H, win->w - 2, 1,
                  focused ? win->accent_color : rgb(38, 56, 92));

    /* Accent dot + title text */
    gfx_fill_circle(win->x + 14, win->y + WM_TITLEBAR_H / 2, 4, win->accent_color);
    gfx_draw_text(win->x + 26, win->y + 6, win->title,
                  focused ? rgb(240, 250, 255) : rgb(150, 175, 210));

    /* Minimize button (-) & Close button (x) */
    int32_t close_x = win->x + win->w - 24;
    int32_t min_x   = win->x + win->w - 46;
    int32_t btn_y   = win->y + 6;
    gfx_fill_rounded_rect(min_x, btn_y, 16, 16, 4, rgb(42, 62, 102));
    gfx_fill_rect(min_x + 4, btn_y + 10, 8, 2, rgb(220, 235, 255));

    gfx_fill_rounded_rect(close_x, btn_y, 16, 16, 4, rgb(185, 42, 78));
    gfx_draw_line(close_x + 4, btn_y + 4, close_x + 11, btn_y + 11, rgb(255, 240, 245));
    gfx_draw_line(close_x + 11, btn_y + 4, close_x + 4, btn_y + 11, rgb(255, 240, 245));

    /* Outer border */
    gfx_draw_rounded_rect(win->x, win->y, win->w, win->h, 10,
                          focused ? win->accent_color : rgb(42, 62, 102));

    /* Client area */
    int32_t cx = win->x + 2;
    int32_t cy = win->y + WM_TITLEBAR_H + 1;
    int32_t cw = win->w - 4;
    int32_t ch = win->h - WM_TITLEBAR_H - 3;

    gfx_set_clip(cx, cy, cw, ch);
    if (win->on_render) {
        win->on_render(win, cx, cy, cw, ch);
    }
    gfx_reset_clip();
}

static void handle_mouse(const MouseState* m) {
    int32_t w = gfx_width();
    int32_t h = gfx_height();

    /* Continue dragging titlebar */
    if (g_drag_win >= 0) {
        if (m->left) {
            Window* win = &g_windows[g_drag_win];
            win->x = clamp_i32(m->x - g_drag_ox, 4, w - win->w - 4);
            win->y = clamp_i32(m->y - g_drag_oy, WM_TOPBAR_H + 2, h - WM_DOCK_H - 36);
        } else {
            g_drag_win = -1;
        }
        return;
    }

    /* Mouse press */
    if (m->left_pressed) {
        /* Top bar audio mute button */
        int32_t aud_x = w - 186;
        if (m->y < WM_TOPBAR_H && m->x >= aud_x && m->x < aud_x + 76) {
            audio_set_muted(!audio_is_muted());
            if (!audio_is_muted()) audio_play_click();
            return;
        }

        /* Dock icon click */
        int32_t dock_x, dock_y, dock_w, slot_w;
        get_dock_metrics(&dock_x, &dock_y, &dock_w, &slot_w);
        if (m->y >= dock_y && m->y < dock_y + WM_DOCK_H &&
            m->x >= dock_x + 12 && m->x < dock_x + dock_w - 12) {
            int32_t idx = (m->x - (dock_x + 12)) / slot_w;
            if (idx >= 0 && idx < APP_COUNT) {
                wm_toggle_app((AppId)idx);
                return;
            }
        }

        /* Hit-test windows top -> bottom */
        for (int32_t i = g_z_count - 1; i >= 0; i--) {
            int32_t id = g_z_order[i];
            Window* win = &g_windows[id];
            if (!win->open || win->minimized) continue;
            if (m->x >= win->x && m->x < win->x + win->w &&
                m->y >= win->y && m->y < win->y + win->h) {
                wm_focus_app((AppId)id);

                /* Titlebar hit? */
                if (m->y < win->y + WM_TITLEBAR_H) {
                    int32_t close_x = win->x + win->w - 24;
                    int32_t min_x   = win->x + win->w - 46;
                    if (m->x >= close_x && m->x < close_x + 18) {
                        wm_close_app((AppId)id);
                        return;
                    }
                    if (m->x >= min_x && m->x < min_x + 18) {
                        win->minimized = true;
                        audio_play_click();
                        return;
                    }
                    g_drag_win = id;
                    g_drag_ox = m->x - win->x;
                    g_drag_oy = m->y - win->y;
                    return;
                }

                /* Forward click into client area */
                g_mouse_owner = id;
                if (win->on_mouse) {
                    int32_t lx = m->x - (win->x + 2);
                    int32_t ly = m->y - (win->y + WM_TITLEBAR_H + 1);
                    win->on_mouse(win, lx, ly, m);
                }
                return;
            }
        }
    }

    /* Forward drag/hover to owner or focused window */
    int32_t target = (g_mouse_owner >= 0) ? g_mouse_owner : get_focused_win();
    if (!m->left) g_mouse_owner = -1;

    if (target >= 0) {
        Window* win = &g_windows[target];
        if (win->open && !win->minimized && win->on_mouse) {
            int32_t lx = m->x - (win->x + 2);
            int32_t ly = m->y - (win->y + WM_TITLEBAR_H + 1);
            if (m->left || (lx >= 0 && lx < win->w - 4 && ly >= 0 && ly < win->h - WM_TITLEBAR_H - 3)) {
                win->on_mouse(win, lx, ly, m);
            }
        }
    }
}

void wm_run_loop(void) {
    uint64_t last_ms = timer_ms();
    bool logged_ready = false;

    for (;;) {
        uint64_t now_ms = timer_ms();
        uint32_t dt = (uint32_t)(now_ms - last_ms);
        if (dt > 100) dt = 100;
        last_ms = now_ms;

        /* Poll PS/2 mouse */
        MouseState m;
        ps2_get_mouse(&m);
        handle_mouse(&m);

        /* Poll PS/2 keyboard -> route to focused window */
        KeyEvent kev;
        while (ps2_poll_key(&kev)) {
            int32_t foc = get_focused_win();
            if (foc >= 0 && g_windows[foc].on_key) {
                g_windows[foc].on_key(&g_windows[foc], &kev);
            }
        }

        /* Tick open windows */
        for (int i = 0; i < APP_COUNT; i++) {
            if (g_windows[i].open && !g_windows[i].minimized && g_windows[i].on_tick) {
                g_windows[i].on_tick(&g_windows[i], dt);
            }
        }

        /* Composite Frame: 1. Wallpaper */
        gfx_reset_clip();
        if (g_wallpaper) {
            memcpy(gfx_backbuffer(), g_wallpaper,
                   (size_t)gfx_width() * (size_t)gfx_height() * 4);
        } else {
            gfx_clear(rgb(8, 12, 28));
        }

        /* 2. Desktop System HUD */
        draw_desktop_hud();

        /* 3. Windows bottom -> top */
        int32_t foc = get_focused_win();
        for (int32_t i = 0; i < g_z_count; i++) {
            int32_t id = g_z_order[i];
            if (g_windows[id].open && !g_windows[id].minimized) {
                draw_window(&g_windows[id], id == foc);
            }
        }

        /* 4. Top Bar & Bottom Dock */
        draw_topbar(&m);
        draw_dock(&m);

        /* 5. Hardware-driven PS/2 Mouse Cursor */
        gfx_draw_cursor(m.x, m.y);

        /* 6. Flip double buffer to VESA LFB */
        gfx_present();

        if (!logged_ready) {
            logged_ready = true;
            serial_printf("[BOOT] DESKTOP_READY at %lu ms\n", (unsigned long)timer_ms());
        }

        /* Pace loop cleanly via HLT until next PIT/input interrupt (~50-100 FPS) */
        hlt();
    }
}
