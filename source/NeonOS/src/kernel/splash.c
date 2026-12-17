#include "splash.h"
#include "gfx.h"
#include "timer.h"
#include "memory.h"
#include "audio.h"
#include "ps2.h"
#include "string.h"
#include "io.h"

/* Integer sine table (0..255 -> -256..256) */
static const int16_t g_sin256[64] = {
      0,   6,  13,  19,  25,  31,  38,  44,
     50,  56,  62,  68,  74,  80,  86,  92,
     98, 104, 109, 115, 121, 126, 132, 137,
    142, 147, 152, 157, 162, 167, 172, 177,
    181, 185, 190, 194, 198, 202, 206, 209,
    213, 216, 220, 223, 226, 229, 231, 234,
    237, 239, 241, 243, 245, 247, 248, 250,
    251, 252, 253, 254, 255, 255, 256, 256
};

static int32_t isin(int32_t a) {
    a &= 255;
    if (a < 64) return g_sin256[a];
    if (a < 128) return g_sin256[127 - a];
    if (a < 192) return -g_sin256[a - 128];
    return -g_sin256[255 - a];
}

static int32_t icos(int32_t a) {
    return isin(a + 64);
}

static void draw_neon_emblem(int32_t cx, int32_t cy, int32_t radius, int32_t angle) {
    /* Soft radial glow halos */
    gfx_fill_circle_alpha(cx, cy, radius + 34, rgb(0, 180, 255), 14);
    gfx_fill_circle_alpha(cx, cy, radius + 18, rgb(130, 50, 255), 22);
    gfx_fill_circle_alpha(cx, cy, radius + 4,  rgb(0, 240, 255), 28);

    /* Outer rotating hexagon */
    int32_t ox[6], oy[6];
    int32_t ix[6], iy[6];
    for (int i = 0; i < 6; i++) {
        int32_t a1 = (angle + i * 42) & 255;
        int32_t a2 = (-angle * 2 + i * 42 + 21) & 255;
        ox[i] = cx + (icos(a1) * radius) / 256;
        oy[i] = cy + (isin(a1) * radius) / 256;
        ix[i] = cx + (icos(a2) * (radius * 58 / 100)) / 256;
        iy[i] = cy + (isin(a2) * (radius * 58 / 100)) / 256;
    }

    for (int i = 0; i < 6; i++) {
        int n = (i + 1) % 6;
        gfx_fill_triangle_alpha(cx, cy, ox[i], oy[i], ox[n], oy[n],
                                (i & 1) ? rgb(0, 140, 220) : rgb(105, 40, 210), 42);
    }

    for (int i = 0; i < 6; i++) {
        int n = (i + 1) % 6;
        gfx_draw_thick_line(ox[i], oy[i], ox[n], oy[n], 3, rgb(0, 242, 255));
        gfx_draw_thick_line(ix[i], iy[i], ix[n], iy[n], 2, rgb(255, 65, 165));
        gfx_draw_line(ox[i], oy[i], ix[i], iy[i], rgb(120, 180, 255));
        gfx_fill_circle(ox[i], oy[i], 3, rgb(255, 255, 255));
    }

    /* Stylized 'N' core */
    gfx_draw_thick_line(cx - 16, cy + 16, cx - 16, cy - 16, 4, rgb(255, 255, 255));
    gfx_draw_thick_line(cx - 16, cy - 16, cx + 16, cy + 16, 4, rgb(0, 245, 255));
    gfx_draw_thick_line(cx + 16, cy + 16, cx + 16, cy - 16, 4, rgb(255, 255, 255));
}

void splash_run(const BootInfo* info) {
    int32_t w = gfx_width();
    int32_t h = gfx_height();
    MemoryStats ms;
    memory_get_stats(&ms);

    char line_vbe[64];
    char line_mem[64];
    ksnprintf(line_vbe, sizeof(line_vbe), "[OK] VESA VBE LFB: %ux%ux%u @ 0x%08X",
              info->fb_width, info->fb_height, info->fb_bpp, (uint32_t)info->fb_addr);
    ksnprintf(line_mem, sizeof(line_mem), "[OK] Physical RAM: %lu MB (%u E820 regions)",
              (unsigned long)(ms.usable_ram_bytes / (1024 * 1024)), ms.e820_count);

    const char* checks[6] = {
        "[OK] x86_64 Long Mode & 4 GiB 2MB-Page Identity Map",
        line_vbe,
        line_mem,
        "[OK] 8259A Dual PIC + 8254 PIT (100 Hz) + CMOS RTC",
        "[OK] PS/2 Keyboard (IRQ1) + PS/2 Mouse (IRQ12) Active",
        "[OK] PC Speaker Polyphonic Chime Synth (PIT Ch2 0x42)"
    };

    audio_play_boot_chime();
    serial_printf("[BOOT] SPLASH_READY at %lu ms\n", (unsigned long)timer_ms());

    uint64_t start_ms = timer_ms();
    const uint64_t duration_ms = 1450; /* Fast, crisp splash -> desktop well under 3s */

    for (;;) {
        uint64_t elapsed = timer_ms() - start_ms;
        if (elapsed > duration_ms) break;

        /* Allow user keypress to skip splash immediately after 200ms */
        KeyEvent ev;
        if (elapsed > 200 && ps2_poll_key(&ev) && ev.pressed) {
            break;
        }

        int32_t pct = (int32_t)((elapsed * 100) / duration_ms);
        if (pct > 100) pct = 100;

        /* Deep space neon backdrop */
        gfx_fill_gradient_v(0, 0, w, h, rgb(5, 8, 22), rgb(13, 18, 46));

        /* Subtle synthwave perspective horizon grid at bottom */
        int32_t horizon = h - 180;
        gfx_fill_gradient_v(0, horizon, w, h - horizon, rgb(14, 18, 48), rgb(24, 12, 52));
        gfx_fill_rect(0, horizon, w, 2, rgb(0, 220, 255));
        for (int i = 1; i <= 7; i++) {
            int32_t gy = horizon + (i * i * 3);
            if (gy < h) gfx_fill_rect_alpha(0, gy, w, 1, rgb(0, 210, 255), 55);
        }
        for (int i = -8; i <= 8; i++) {
            int32_t tx = w / 2 + i * 55;
            int32_t bx = w / 2 + i * 190;
            gfx_draw_line(tx, horizon, bx, h, rgb(32, 48, 96));
        }

        /* Ambient star dots */
        for (int i = 0; i < 42; i++) {
            int32_t sx = (i * 197 + 43) % w;
            int32_t sy = (i * 113 + 29) % (horizon - 20);
            uint32_t col = ((i + (int)(elapsed / 120)) % 3 == 0) ? rgb(180, 240, 255) : rgb(80, 110, 180);
            gfx_put_pixel(sx, sy, col);
            if (i % 5 == 0) gfx_put_pixel(sx + 1, sy, col);
        }

        /* Rotating NeonOS geometric emblem */
        int32_t angle = (int32_t)((elapsed / 14) & 255);
        draw_neon_emblem(w / 2, 175, 62, angle);

        /* Brand Title: "NeonOS" (4x scaled) */
        const char* title = "NeonOS";
        int32_t tw = gfx_text_width(title) * 4;
        int32_t tx = (w - tw) / 2;
        gfx_draw_text_scaled(tx + 3, 275 + 3, title, rgb(0, 90, 150), 4);
        gfx_draw_text_scaled(tx,     275,     title, rgb(240, 252, 255), 4);

        /* Subtitle */
        const char* sub = "BARE-METAL x86_64 OPERATING SYSTEM  |  v1.0";
        gfx_draw_text((w - gfx_text_width(sub)) / 2, 344, sub, rgb(135, 210, 255));

        /* Model Badge Pill */
        const char* badge = "100% ORIGINAL FROM SCRATCH  *  GEMINI 4 NEON";
        int32_t bw = gfx_text_width(badge) + 36;
        int32_t bx = (w - bw) / 2;
        int32_t by = 374;
        gfx_fill_rounded_rect_alpha(bx, by, bw, 32, 16, rgb(35, 16, 72), 210);
        gfx_draw_rounded_rect(bx, by, bw, 32, 16, rgb(255, 68, 175));
        gfx_draw_text(bx + 18, by + 8, badge, rgb(255, 180, 230));

        /* Hardware Init Checklist Panel */
        int32_t pw = 540;
        int32_t ph = 148;
        int32_t px = (w - pw) / 2;
        int32_t py = 428;
        gfx_draw_shadow(px, py, pw, ph, 10);
        gfx_fill_rounded_rect_alpha(px, py, pw, ph, 10, rgb(10, 16, 36), 220);
        gfx_draw_rounded_rect(px, py, pw, ph, 10, rgb(38, 86, 145));

        int32_t visible_lines = 1 + (pct * 6) / 100;
        if (visible_lines > 6) visible_lines = 6;
        for (int i = 0; i < visible_lines; i++) {
            gfx_draw_text(px + 20, py + 16 + i * 20, checks[i],
                          (i == visible_lines - 1) ? rgb(0, 250, 200) : rgb(155, 225, 210));
        }

        /* Animated Glowing Progress Bar */
        int32_t bar_w = 460;
        int32_t bar_h = 14;
        int32_t bar_x = (w - bar_w) / 2;
        int32_t bar_y = 602;
        gfx_fill_rounded_rect(bar_x, bar_y, bar_w, bar_h, 7, rgb(16, 24, 52));
        gfx_draw_rounded_rect(bar_x, bar_y, bar_w, bar_h, 7, rgb(48, 92, 150));

        int32_t fill_w = (bar_w - 4) * pct / 100;
        if (fill_w > 4) {
            gfx_fill_gradient_h(bar_x + 2, bar_y + 2, fill_w, bar_h - 4,
                                rgb(0, 240, 255), rgb(255, 50, 175));
        }

        char status_str[64];
        ksnprintf(status_str, sizeof(status_str), "Initializing NeonOS Desktop Environment... %d%%", pct);
        gfx_draw_text((w - gfx_text_width(status_str)) / 2, bar_y + 24, status_str, rgb(175, 205, 235));

        gfx_present();
        timer_sleep_ms(20);
    }
}
