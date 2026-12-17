#ifndef NEON_GFX_H
#define NEON_GFX_H

#include "types.h"

void     gfx_init(const BootInfo* info);
int32_t  gfx_width(void);
int32_t  gfx_height(void);
uint32_t* gfx_backbuffer(void);
void     gfx_present(void);

void gfx_set_clip(int32_t x, int32_t y, int32_t w, int32_t h);
void gfx_reset_clip(void);

void gfx_put_pixel(int32_t x, int32_t y, uint32_t color);
void gfx_blend_pixel(int32_t x, int32_t y, uint32_t color, uint8_t alpha);
uint32_t gfx_lerp_color(uint32_t c1, uint32_t c2, uint32_t t, uint32_t max_t);

void gfx_clear(uint32_t color);
void gfx_fill_rect(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t color);
void gfx_fill_rect_alpha(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t color, uint8_t alpha);
void gfx_draw_rect(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t color);

void gfx_fill_rounded_rect(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, uint32_t color);
void gfx_fill_rounded_rect_alpha(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, uint32_t color, uint8_t alpha);
void gfx_draw_rounded_rect(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, uint32_t color);
void gfx_draw_shadow(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r);

void gfx_fill_gradient_v(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t top_col, uint32_t bot_col);
void gfx_fill_gradient_h(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t left_col, uint32_t right_col);

void gfx_draw_line(int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint32_t color);
void gfx_draw_thick_line(int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t thickness, uint32_t color);
void gfx_fill_circle(int32_t cx, int32_t cy, int32_t r, uint32_t color);
void gfx_fill_circle_alpha(int32_t cx, int32_t cy, int32_t r, uint32_t color, uint8_t alpha);
void gfx_draw_circle(int32_t cx, int32_t cy, int32_t r, uint32_t color);
void gfx_fill_triangle_alpha(int32_t x0, int32_t y0, int32_t x1, int32_t y1,
                             int32_t x2, int32_t y2, uint32_t color, uint8_t alpha);

void gfx_draw_char(int32_t x, int32_t y, char c, uint32_t color);
void gfx_draw_text(int32_t x, int32_t y, const char* s, uint32_t color);
void gfx_draw_text_scaled(int32_t x, int32_t y, const char* s, uint32_t color, int32_t scale);
int32_t gfx_text_width(const char* s);

void gfx_blit_buffer(int32_t dx, int32_t dy, const uint32_t* src, int32_t sw, int32_t sh);
void gfx_draw_cursor(int32_t x, int32_t y);

#endif
