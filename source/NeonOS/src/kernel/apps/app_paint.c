#include "../apps.h"
#include "../wm.h"
#include "../gfx.h"
#include "../memory.h"
#include "../audio.h"
#include "../string.h"

#define PAINT_W 376
#define PAINT_H 240
#define PAINT_BG 0xFF0A0F20U

typedef struct {
    uint32_t* canvas;
    uint32_t  color;
    int32_t   brush_r;
    bool      mirror;
    bool      drawing;
    int32_t   prev_x;
    int32_t   prev_y;
} PaintState;

static PaintState g_paint;

static const uint32_t g_palette[8] = {
    0xFF00F0FFU, /* Neon Cyan */
    0xFFFF38A8U, /* Neon Magenta */
    0xFF9D50FFU, /* Electric Violet */
    0xFF28FFA0U, /* Neon Emerald */
    0xFFFFD438U, /* Solar Amber */
    0xFFFF6E38U, /* Plasma Orange */
    0xFFFFFFFFU, /* Pure White */
    0xFF0A0F20U  /* Eraser */
};

static void canvas_clear(void) {
    if (!g_paint.canvas) return;
    for (int i = 0; i < PAINT_W * PAINT_H; i++) {
        g_paint.canvas[i] = PAINT_BG;
    }
}

static void canvas_dot(int32_t cx, int32_t cy, int32_t r, uint32_t col) {
    if (!g_paint.canvas) return;
    int32_t r2 = r * r;
    for (int32_t dy = -r; dy <= r; dy++) {
        int32_t py = cy + dy;
        if (py < 0 || py >= PAINT_H) continue;
        for (int32_t dx = -r; dx <= r; dx++) {
            int32_t px = cx + dx;
            if (px < 0 || px >= PAINT_W) continue;
            if (dx * dx + dy * dy <= r2) {
                g_paint.canvas[py * PAINT_W + px] = col;
            }
        }
    }
}

static void canvas_stroke(int32_t x0, int32_t y0, int32_t x1, int32_t y1) {
    int32_t dx = abs_i32(x1 - x0);
    int32_t sx = x0 < x1 ? 1 : -1;
    int32_t dy = -abs_i32(y1 - y0);
    int32_t sy = y0 < y1 ? 1 : -1;
    int32_t err = dx + dy;
    for (;;) {
        canvas_dot(x0, y0, g_paint.brush_r, g_paint.color);
        if (g_paint.mirror) {
            canvas_dot(PAINT_W - 1 - x0, y0, g_paint.brush_r, g_paint.color);
        }
        if (x0 == x1 && y0 == y1) break;
        int32_t e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

static void paint_render(Window* win, int32_t cx, int32_t cy, int32_t cw, int32_t ch) {
    (void)win;
    gfx_fill_rect(cx, cy, cw, ch, rgb(14, 20, 42));

    /* Top toolbar: 8 color swatches + brush size + Mirror + Clear */
    int32_t sx = cx + 8;
    for (int i = 0; i < 8; i++) {
        bool sel = (g_paint.color == g_palette[i]);
        gfx_fill_rounded_rect(sx, cy + 7, 20, 20, 4, g_palette[i]);
        gfx_draw_rounded_rect(sx, cy + 7, 20, 20, 4,
                              sel ? rgb(255, 255, 255) : rgb(60, 86, 130));
        if (i == 7) gfx_draw_char(sx + 6, cy + 9, 'E', rgb(180, 200, 230));
        sx += 24;
    }

    /* Brush size buttons S/M/L */
    const char* sz_lbl[3] = { "S", "M", "L" };
    const int32_t sz_r[3] = { 2, 5, 9 };
    sx += 6;
    for (int i = 0; i < 3; i++) {
        bool sel = (g_paint.brush_r == sz_r[i]);
        gfx_fill_rounded_rect(sx, cy + 7, 22, 20, 4, sel ? rgb(28, 98, 150) : rgb(24, 36, 68));
        gfx_draw_rounded_rect(sx, cy + 7, 22, 20, 4, sel ? rgb(0, 240, 255) : rgb(52, 78, 124));
        gfx_draw_text(sx + 7, cy + 9, sz_lbl[i], rgb(240, 250, 255));
        sx += 26;
    }

    /* Mirror toggle */
    gfx_fill_rounded_rect(sx + 4, cy + 7, 48, 20, 4, g_paint.mirror ? rgb(120, 35, 140) : rgb(24, 36, 68));
    gfx_draw_rounded_rect(sx + 4, cy + 7, 48, 20, 4, g_paint.mirror ? rgb(255, 90, 210) : rgb(52, 78, 124));
    gfx_draw_text(sx + 10, cy + 9, "Mirr", rgb(240, 245, 255));

    /* Clear button */
    gfx_fill_rounded_rect(sx + 56, cy + 7, 44, 20, 4, rgb(120, 30, 56));
    gfx_draw_rounded_rect(sx + 56, cy + 7, 44, 20, 4, rgb(255, 90, 125));
    gfx_draw_text(sx + 62, cy + 9, "Clr", rgb(255, 235, 240));

    /* Canvas area */
    int32_t can_x = cx + 8;
    int32_t can_y = cy + 36;
    if (g_paint.canvas) {
        gfx_blit_buffer(can_x, can_y, g_paint.canvas, PAINT_W, PAINT_H);
    }
    gfx_draw_rect(can_x - 1, can_y - 1, PAINT_W + 2, PAINT_H + 2, rgb(48, 92, 150));
    if (g_paint.mirror) {
        gfx_fill_rect_alpha(can_x + PAINT_W / 2, can_y, 1, PAINT_H, rgb(255, 90, 210), 90);
    }
}

static void paint_mouse(Window* win, int32_t lx, int32_t ly, const MouseState* m) {
    (void)win;
    if (m->left_pressed && ly < 34) {
        int32_t sx = 8;
        for (int i = 0; i < 8; i++) {
            if (lx >= sx && lx < sx + 20 && ly >= 7 && ly < 27) {
                g_paint.color = g_palette[i];
                audio_play_click();
                return;
            }
            sx += 24;
        }
        const int32_t sz_r[3] = { 2, 5, 9 };
        sx += 6;
        for (int i = 0; i < 3; i++) {
            if (lx >= sx && lx < sx + 22 && ly >= 7 && ly < 27) {
                g_paint.brush_r = sz_r[i];
                audio_play_click();
                return;
            }
            sx += 26;
        }
        if (lx >= sx + 4 && lx < sx + 52 && ly >= 7 && ly < 27) {
            g_paint.mirror = !g_paint.mirror;
            audio_play_click();
            return;
        }
        if (lx >= sx + 56 && lx < sx + 100 && ly >= 7 && ly < 27) {
            canvas_clear();
            audio_play_click();
            return;
        }
    }

    int32_t px = lx - 8;
    int32_t py = ly - 36;
    if (m->left && px >= 0 && px < PAINT_W && py >= 0 && py < PAINT_H) {
        if (!g_paint.drawing) {
            g_paint.drawing = true;
            g_paint.prev_x = px;
            g_paint.prev_y = py;
            canvas_stroke(px, py, px, py);
        } else {
            canvas_stroke(g_paint.prev_x, g_paint.prev_y, px, py);
            g_paint.prev_x = px;
            g_paint.prev_y = py;
        }
    } else if (!m->left) {
        g_paint.drawing = false;
    }
}

void app_paint_register(void) {
    memset(&g_paint, 0, sizeof(g_paint));
    g_paint.canvas = (uint32_t*)kmalloc((size_t)PAINT_W * PAINT_H * 4);
    g_paint.color = g_palette[0];
    g_paint.brush_r = 5;
    g_paint.mirror = false;
    canvas_clear();

    /* Draw a welcoming neon wave sample signature so canvas looks artistic immediately */
    uint32_t old_c = g_paint.color;
    g_paint.brush_r = 3;
    g_paint.color = g_palette[0];
    for (int i = 0; i < 280; i += 4) {
        int32_t x0 = 48 + i, x1 = 48 + i + 4;
        int32_t y0 = 130 + ((i % 64) < 32 ? (i % 32) - 16 : 16 - (i % 32)) * 2;
        int32_t y1 = 130 + (((i + 4) % 64) < 32 ? ((i + 4) % 32) - 16 : 16 - ((i + 4) % 32)) * 2;
        canvas_stroke(x0, y0, x1, y1);
    }
    g_paint.color = g_palette[1];
    for (int i = 0; i < 280; i += 4) {
        int32_t x0 = 48 + i, x1 = 48 + i + 4;
        int32_t y0 = 130 - ((i % 64) < 32 ? (i % 32) - 16 : 16 - (i % 32)) * 2;
        int32_t y1 = 130 - (((i + 4) % 64) < 32 ? ((i + 4) % 32) - 16 : 16 - ((i + 4) % 32)) * 2;
        canvas_stroke(x0, y0, x1, y1);
    }
    g_paint.color = old_c;
    g_paint.brush_r = 5;

    wm_register_app(APP_PAINT, "NeonPaint - Canvas Studio",
                    20, 366, 396, 316, rgb(40, 255, 165),
                    paint_render, paint_mouse, NULL, NULL, &g_paint);
}
