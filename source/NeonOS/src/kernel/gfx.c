#include "gfx.h"
#include "font.h"
#include "memory.h"
#include "string.h"
#include "io.h"

static uint32_t* g_lfb = NULL;
static uint32_t* g_back = NULL;
static int32_t   g_w = 1024;
static int32_t   g_h = 768;
static uint32_t  g_pitch = 4096;

static int32_t g_clip_x0 = 0;
static int32_t g_clip_y0 = 0;
static int32_t g_clip_x1 = 1024;
static int32_t g_clip_y1 = 768;

void gfx_init(const BootInfo* info) {
    g_lfb   = (uint32_t*)(uintptr_t)info->fb_addr;
    g_w     = (int32_t)info->fb_width;
    g_h     = (int32_t)info->fb_height;
    g_pitch = info->fb_pitch;

    g_back = (uint32_t*)kmalloc((size_t)g_w * (size_t)g_h * 4);
    if (!g_back) {
        /* Fallback directly to LFB if allocation failed */
        g_back = g_lfb;
    } else {
        memset(g_back, 0, (size_t)g_w * (size_t)g_h * 4);
    }

    gfx_reset_clip();
    serial_printf("[GFX] VESA LFB @ 0x%lx (%dx%dx%u pitch=%u) backbuf @ 0x%lx\n",
                  (unsigned long)info->fb_addr, g_w, g_h, info->fb_bpp,
                  g_pitch, (unsigned long)(uintptr_t)g_back);
}

int32_t gfx_width(void)  { return g_w; }
int32_t gfx_height(void) { return g_h; }
uint32_t* gfx_backbuffer(void) { return g_back; }

void gfx_present(void) {
    if (!g_lfb || !g_back || g_back == g_lfb) return;
    if (g_pitch == (uint32_t)(g_w * 4)) {
        memcpy(g_lfb, g_back, (size_t)g_w * (size_t)g_h * 4);
    } else {
        uint8_t* dst = (uint8_t*)g_lfb;
        const uint8_t* src = (const uint8_t*)g_back;
        size_t row_bytes = (size_t)g_w * 4;
        for (int32_t y = 0; y < g_h; y++) {
            memcpy(dst, src, row_bytes);
            dst += g_pitch;
            src += row_bytes;
        }
    }
}

void gfx_set_clip(int32_t x, int32_t y, int32_t w, int32_t h) {
    g_clip_x0 = clamp_i32(x, 0, g_w);
    g_clip_y0 = clamp_i32(y, 0, g_h);
    g_clip_x1 = clamp_i32(x + w, 0, g_w);
    g_clip_y1 = clamp_i32(y + h, 0, g_h);
}

void gfx_reset_clip(void) {
    g_clip_x0 = 0;
    g_clip_y0 = 0;
    g_clip_x1 = g_w;
    g_clip_y1 = g_h;
}

static inline uint32_t blend_argb_fast(uint32_t dst, uint32_t src, uint32_t a) {
    uint32_t inv = 255 - a;
    uint32_t rb = (((src & 0x00FF00FFU) * a) + ((dst & 0x00FF00FFU) * inv)) >> 8;
    uint32_t g  = (((src & 0x0000FF00U) * a) + ((dst & 0x0000FF00U) * inv)) >> 8;
    return 0xFF000000U | (rb & 0x00FF00FFU) | (g & 0x0000FF00U);
}

void gfx_put_pixel(int32_t x, int32_t y, uint32_t color) {
    if (x < g_clip_x0 || x >= g_clip_x1 || y < g_clip_y0 || y >= g_clip_y1) return;
    g_back[y * g_w + x] = color;
}

void gfx_blend_pixel(int32_t x, int32_t y, uint32_t color, uint8_t alpha) {
    if (x < g_clip_x0 || x >= g_clip_x1 || y < g_clip_y0 || y >= g_clip_y1) return;
    if (alpha == 255) {
        g_back[y * g_w + x] = color;
    } else if (alpha > 0) {
        uint32_t* p = &g_back[y * g_w + x];
        *p = blend_argb_fast(*p, color, alpha);
    }
}

uint32_t gfx_lerp_color(uint32_t c1, uint32_t c2, uint32_t t, uint32_t max_t) {
    if (max_t == 0) return c1;
    if (t > max_t) t = max_t;
    uint32_t r1 = (c1 >> 16) & 0xFF, g1 = (c1 >> 8) & 0xFF, b1 = c1 & 0xFF;
    uint32_t r2 = (c2 >> 16) & 0xFF, g2 = (c2 >> 8) & 0xFF, b2 = c2 & 0xFF;
    uint32_t inv = max_t - t;
    uint32_t r = (r1 * inv + r2 * t) / max_t;
    uint32_t g = (g1 * inv + g2 * t) / max_t;
    uint32_t b = (b1 * inv + b2 * t) / max_t;
    return 0xFF000000U | (r << 16) | (g << 8) | b;
}

void gfx_clear(uint32_t color) {
    int32_t count = g_w * g_h;
    for (int32_t i = 0; i < count; i++) g_back[i] = color;
}

void gfx_fill_rect(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t color) {
    int32_t x0 = x < g_clip_x0 ? g_clip_x0 : x;
    int32_t y0 = y < g_clip_y0 ? g_clip_y0 : y;
    int32_t x1 = (x + w) > g_clip_x1 ? g_clip_x1 : (x + w);
    int32_t y1 = (y + h) > g_clip_y1 ? g_clip_y1 : (y + h);
    if (x0 >= x1 || y0 >= y1) return;

    for (int32_t py = y0; py < y1; py++) {
        uint32_t* row = &g_back[py * g_w + x0];
        for (int32_t px = x0; px < x1; px++) {
            *row++ = color;
        }
    }
}

void gfx_fill_rect_alpha(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t color, uint8_t alpha) {
    if (alpha == 0) return;
    if (alpha == 255) { gfx_fill_rect(x, y, w, h, color); return; }
    int32_t x0 = x < g_clip_x0 ? g_clip_x0 : x;
    int32_t y0 = y < g_clip_y0 ? g_clip_y0 : y;
    int32_t x1 = (x + w) > g_clip_x1 ? g_clip_x1 : (x + w);
    int32_t y1 = (y + h) > g_clip_y1 ? g_clip_y1 : (y + h);
    if (x0 >= x1 || y0 >= y1) return;

    for (int32_t py = y0; py < y1; py++) {
        uint32_t* row = &g_back[py * g_w + x0];
        for (int32_t px = x0; px < x1; px++) {
            *row = blend_argb_fast(*row, color, alpha);
            row++;
        }
    }
}

void gfx_draw_rect(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t color) {
    if (w <= 0 || h <= 0) return;
    gfx_fill_rect(x, y, w, 1, color);
    gfx_fill_rect(x, y + h - 1, w, 1, color);
    gfx_fill_rect(x, y, 1, h, color);
    gfx_fill_rect(x + w - 1, y, 1, h, color);
}

static bool point_in_rounded_rect(int32_t px, int32_t py, int32_t w, int32_t h, int32_t r) {
    int32_t cx, cy;
    if (px < r && py < r) { cx = r - 1; cy = r - 1; }
    else if (px >= w - r && py < r) { cx = w - r; cy = r - 1; }
    else if (px < r && py >= h - r) { cx = r - 1; cy = h - r; }
    else if (px >= w - r && py >= h - r) { cx = w - r; cy = h - r; }
    else return true;
    int32_t dx = px - cx;
    int32_t dy = py - cy;
    return (dx * dx + dy * dy) <= r * r;
}

void gfx_fill_rounded_rect(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, uint32_t color) {
    if (r <= 1) { gfx_fill_rect(x, y, w, h, color); return; }
    if (r * 2 > w) r = w / 2;
    if (r * 2 > h) r = h / 2;
    /* Middle fast band */
    gfx_fill_rect(x, y + r, w, h - 2 * r, color);
    /* Top and bottom corner rows */
    for (int32_t dy = 0; dy < r; dy++) {
        for (int32_t dx = 0; dx < w; dx++) {
            if (point_in_rounded_rect(dx, dy, w, h, r)) {
                gfx_put_pixel(x + dx, y + dy, color);
                gfx_put_pixel(x + dx, y + h - 1 - dy, color);
            }
        }
    }
}

void gfx_fill_rounded_rect_alpha(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, uint32_t color, uint8_t alpha) {
    if (r <= 1) { gfx_fill_rect_alpha(x, y, w, h, color, alpha); return; }
    if (r * 2 > w) r = w / 2;
    if (r * 2 > h) r = h / 2;
    gfx_fill_rect_alpha(x, y + r, w, h - 2 * r, color, alpha);
    for (int32_t dy = 0; dy < r; dy++) {
        for (int32_t dx = 0; dx < w; dx++) {
            if (point_in_rounded_rect(dx, dy, w, h, r)) {
                gfx_blend_pixel(x + dx, y + dy, color, alpha);
                gfx_blend_pixel(x + dx, y + h - 1 - dy, color, alpha);
            }
        }
    }
}

void gfx_draw_rounded_rect(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, uint32_t color) {
    if (r <= 1) { gfx_draw_rect(x, y, w, h, color); return; }
    if (r * 2 > w) r = w / 2;
    if (r * 2 > h) r = h / 2;
    gfx_fill_rect(x + r, y, w - 2 * r, 1, color);
    gfx_fill_rect(x + r, y + h - 1, w - 2 * r, 1, color);
    gfx_fill_rect(x, y + r, 1, h - 2 * r, color);
    gfx_fill_rect(x + w - 1, y + r, 1, h - 2 * r, color);
    for (int32_t dy = 0; dy < r; dy++) {
        for (int32_t dx = 0; dx < r; dx++) {
            int32_t rx = r - 1 - dx;
            int32_t ry = r - 1 - dy;
            int32_t d2 = rx * rx + ry * ry;
            if (d2 <= r * r && d2 >= (r - 1) * (r - 1)) {
                gfx_put_pixel(x + dx, y + dy, color);
                gfx_put_pixel(x + w - 1 - dx, y + dy, color);
                gfx_put_pixel(x + dx, y + h - 1 - dy, color);
                gfx_put_pixel(x + w - 1 - dx, y + h - 1 - dy, color);
            }
        }
    }
}

void gfx_draw_shadow(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r) {
    gfx_fill_rounded_rect_alpha(x + 6, y + 8, w, h, r, 0xFF000000, 55);
    gfx_fill_rounded_rect_alpha(x + 3, y + 4, w, h, r, 0xFF000000, 75);
}

void gfx_fill_gradient_v(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t top_col, uint32_t bot_col) {
    if (w <= 0 || h <= 0) return;
    int32_t y0 = y < g_clip_y0 ? g_clip_y0 : y;
    int32_t y1 = (y + h) > g_clip_y1 ? g_clip_y1 : (y + h);
    int32_t x0 = x < g_clip_x0 ? g_clip_x0 : x;
    int32_t x1 = (x + w) > g_clip_x1 ? g_clip_x1 : (x + w);
    if (x0 >= x1 || y0 >= y1) return;

    uint32_t max_t = (uint32_t)(h > 1 ? h - 1 : 1);
    for (int32_t py = y0; py < y1; py++) {
        uint32_t col = gfx_lerp_color(top_col, bot_col, (uint32_t)(py - y), max_t);
        uint32_t* row = &g_back[py * g_w + x0];
        for (int32_t px = x0; px < x1; px++) {
            *row++ = col;
        }
    }
}

void gfx_fill_gradient_h(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t left_col, uint32_t right_col) {
    if (w <= 0 || h <= 0) return;
    int32_t y0 = y < g_clip_y0 ? g_clip_y0 : y;
    int32_t y1 = (y + h) > g_clip_y1 ? g_clip_y1 : (y + h);
    int32_t x0 = x < g_clip_x0 ? g_clip_x0 : x;
    int32_t x1 = (x + w) > g_clip_x1 ? g_clip_x1 : (x + w);
    if (x0 >= x1 || y0 >= y1) return;

    uint32_t max_t = (uint32_t)(w > 1 ? w - 1 : 1);
    for (int32_t px = x0; px < x1; px++) {
        uint32_t col = gfx_lerp_color(left_col, right_col, (uint32_t)(px - x), max_t);
        for (int32_t py = y0; py < y1; py++) {
            g_back[py * g_w + px] = col;
        }
    }
}

void gfx_draw_line(int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint32_t color) {
    int32_t dx = abs_i32(x1 - x0);
    int32_t sx = x0 < x1 ? 1 : -1;
    int32_t dy = -abs_i32(y1 - y0);
    int32_t sy = y0 < y1 ? 1 : -1;
    int32_t err = dx + dy;

    for (;;) {
        gfx_put_pixel(x0, y0, color);
        if (x0 == x1 && y0 == y1) break;
        int32_t e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

void gfx_draw_thick_line(int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t thickness, uint32_t color) {
    if (thickness <= 1) {
        gfx_draw_line(x0, y0, x1, y1, color);
        return;
    }
    int32_t r = thickness / 2;
    int32_t dx = abs_i32(x1 - x0);
    int32_t sx = x0 < x1 ? 1 : -1;
    int32_t dy = -abs_i32(y1 - y0);
    int32_t sy = y0 < y1 ? 1 : -1;
    int32_t err = dx + dy;
    for (;;) {
        gfx_fill_circle(x0, y0, r, color);
        if (x0 == x1 && y0 == y1) break;
        int32_t e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

void gfx_fill_circle(int32_t cx, int32_t cy, int32_t r, uint32_t color) {
    if (r <= 0) { gfx_put_pixel(cx, cy, color); return; }
    int32_t r2 = r * r;
    for (int32_t dy = -r; dy <= r; dy++) {
        for (int32_t dx = -r; dx <= r; dx++) {
            if (dx * dx + dy * dy <= r2) {
                gfx_put_pixel(cx + dx, cy + dy, color);
            }
        }
    }
}

void gfx_fill_circle_alpha(int32_t cx, int32_t cy, int32_t r, uint32_t color, uint8_t alpha) {
    if (r <= 0) { gfx_blend_pixel(cx, cy, color, alpha); return; }
    int32_t r2 = r * r;
    for (int32_t dy = -r; dy <= r; dy++) {
        for (int32_t dx = -r; dx <= r; dx++) {
            if (dx * dx + dy * dy <= r2) {
                gfx_blend_pixel(cx + dx, cy + dy, color, alpha);
            }
        }
    }
}

void gfx_draw_circle(int32_t cx, int32_t cy, int32_t r, uint32_t color) {
    int32_t x = r, y = 0, err = 1 - x;
    while (x >= y) {
        gfx_put_pixel(cx + x, cy + y, color);
        gfx_put_pixel(cx + y, cy + x, color);
        gfx_put_pixel(cx - y, cy + x, color);
        gfx_put_pixel(cx - x, cy + y, color);
        gfx_put_pixel(cx - x, cy - y, color);
        gfx_put_pixel(cx - y, cy - x, color);
        gfx_put_pixel(cx + y, cy - x, color);
        gfx_put_pixel(cx + x, cy - y, color);
        y++;
        if (err < 0) err += 2 * y + 1;
        else { x--; err += 2 * (y - x) + 1; }
    }
}

static void swap_i32(int32_t* a, int32_t* b) {
    int32_t t = *a; *a = *b; *b = t;
}

void gfx_fill_triangle_alpha(int32_t x0, int32_t y0, int32_t x1, int32_t y1,
                             int32_t x2, int32_t y2, uint32_t color, uint8_t alpha) {
    if (y0 > y1) { swap_i32(&y0, &y1); swap_i32(&x0, &x1); }
    if (y0 > y2) { swap_i32(&y0, &y2); swap_i32(&x0, &x2); }
    if (y1 > y2) { swap_i32(&y1, &y2); swap_i32(&x1, &x2); }
    if (y0 == y2) return;

    int32_t total_h = y2 - y0;
    for (int32_t y = y0; y <= y2; y++) {
        if (y < g_clip_y0 || y >= g_clip_y1) continue;
        bool second_half = (y > y1) || (y1 == y0);
        int32_t seg_h = second_half ? (y2 - y1) : (y1 - y0);
        if (seg_h == 0) continue;

        int32_t ax = x0 + (x2 - x0) * (y - y0) / total_h;
        int32_t bx = second_half
            ? (x1 + (x2 - x1) * (y - y1) / seg_h)
            : (x0 + (x1 - x0) * (y - y0) / seg_h);
        if (ax > bx) swap_i32(&ax, &bx);
        if (ax < g_clip_x0) ax = g_clip_x0;
        if (bx >= g_clip_x1) bx = g_clip_x1 - 1;
        for (int32_t px = ax; px <= bx; px++) {
            gfx_blend_pixel(px, y, color, alpha);
        }
    }
}

void gfx_draw_char(int32_t x, int32_t y, char c, uint32_t color) {
    const uint8_t* glyph = font_get_glyph(c);
    for (int32_t row = 0; row < FONT_H; row++) {
        uint8_t bits = glyph[row];
        if (!bits) continue;
        int32_t py = y + row;
        if (py < g_clip_y0 || py >= g_clip_y1) continue;
        for (int32_t col = 0; col < FONT_W; col++) {
            if (bits & (0x80 >> col)) {
                int32_t px = x + col;
                if (px >= g_clip_x0 && px < g_clip_x1) {
                    g_back[py * g_w + px] = color;
                }
            }
        }
    }
}

void gfx_draw_text(int32_t x, int32_t y, const char* s, uint32_t color) {
    int32_t cx = x;
    while (*s) {
        if (*s == '\n') {
            cx = x;
            y += FONT_H;
        } else {
            gfx_draw_char(cx, y, *s, color);
            cx += FONT_W;
        }
        s++;
    }
}

void gfx_draw_text_scaled(int32_t x, int32_t y, const char* s, uint32_t color, int32_t scale) {
    if (scale <= 1) { gfx_draw_text(x, y, s, color); return; }
    int32_t cx = x;
    while (*s) {
        const uint8_t* glyph = font_get_glyph(*s);
        for (int32_t row = 0; row < FONT_H; row++) {
            uint8_t bits = glyph[row];
            if (!bits) continue;
            for (int32_t col = 0; col < FONT_W; col++) {
                if (bits & (0x80 >> col)) {
                    gfx_fill_rect(cx + col * scale, y + row * scale, scale, scale, color);
                }
            }
        }
        cx += FONT_W * scale;
        s++;
    }
}

int32_t gfx_text_width(const char* s) {
    return (int32_t)strlen(s) * FONT_W;
}

void gfx_blit_buffer(int32_t dx, int32_t dy, const uint32_t* src, int32_t sw, int32_t sh) {
    for (int32_t row = 0; row < sh; row++) {
        int32_t py = dy + row;
        if (py < g_clip_y0 || py >= g_clip_y1) continue;
        int32_t x0 = 0;
        int32_t x1 = sw;
        if (dx + x0 < g_clip_x0) x0 = g_clip_x0 - dx;
        if (dx + x1 > g_clip_x1) x1 = g_clip_x1 - dx;
        if (x0 >= x1) continue;
        memcpy(&g_back[py * g_w + dx + x0], &src[row * sw + x0], (size_t)(x1 - x0) * 4);
    }
}

/* Crisp 12x18 modern pointer cursor with dark outline and cyan accent core */
static const char* const g_cursor_art[18] = {
    "X...........",
    "XX..........",
    "XOX.........",
    "XOOX........",
    "XOOOX.......",
    "XOOOOX......",
    "XOOOOOX.....",
    "XOOOOOOX....",
    "XOOOOOOOX...",
    "XOOOOOOOOX..",
    "XOOOOOOOOOX.",
    "XOOOOOOXXXXX",
    "XOOOXOOX....",
    "XOOX.XOOX...",
    "XOX..XOOX...",
    "XX....XOOX..",
    "X.....XOOX..",
    ".......XX..."
};

void gfx_draw_cursor(int32_t x, int32_t y) {
    gfx_reset_clip();
    for (int32_t row = 0; row < 18; row++) {
        for (int32_t col = 0; col < 12; col++) {
            char ch = g_cursor_art[row][col];
            if (ch == '.') continue;
            /* Soft shadow */
            gfx_blend_pixel(x + col + 2, y + row + 2, 0xFF000000, 90);
            if (ch == 'X') {
                gfx_put_pixel(x + col, y + row, rgb(10, 18, 36));
            } else if (ch == 'O') {
                uint32_t fill = (row < 11) ? rgb(245, 252, 255) : rgb(0, 232, 255);
                gfx_put_pixel(x + col, y + row, fill);
            }
        }
    }
}
