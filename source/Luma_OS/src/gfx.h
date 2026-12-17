#ifndef LUMA_GFX_H
#define LUMA_GFX_H
#include "base.h"
extern int sw,sh;
enum { REG, BOLD, MONO, LIGHT };
extern const u32 art_day[], art_icons[], art_mark[], art_cursor[];
extern const u32 art_small[], art_status[], art_meteor[];
void image(int x,int y,int w,int h,const u32 *src,int iw,int ih,bool transparent);
void shade(int x,int y,int w,int h,int rad,int spread,int dy,u32 color,int alpha);
void save_rect(int x,int y,int w,int h,u32 *out);
void frame_mask(int x,int y,int w,int h,int r,bool save);
void cursor_update(int x,int y);
void fade_begin(void);
void fade_end(u32 duration);
void glow(int x,int y,int rx,int ry,u32 color,int alpha);
void sprite(int x,int y,int w,int h,const u32 *pixels,int alpha);
void gfx_init(u32 addr,int pitch,int width,int height);
void origin(int x,int y);
void clip_push(int x,int y,int w,int h);
void clip_pop(void);
void rect(int x,int y,int w,int h,u32 c);
void pixel(int x,int y,u32 c);
void blend(int x,int y,int w,int h,u32 c,int a);
void line(int x1,int y1,int x2,int y2,int thick,u32 c);
void disc(int x,int y,int r,u32 c);
void ring(int x,int y,int r,int thick,u32 c);
void triangle(int ax,int ay,int bx,int by,int cx,int cy,u32 c);
void roundrect(int x,int y,int w,int h,int r,u32 c);
void roundblend(int x,int y,int w,int h,int r,u32 c,int a);
void outline(int x,int y,int w,int h,int r,u32 c);
void gradient(int x,int y,int w,int h,u32 top,u32 bottom);
void roundgrad(int x,int y,int w,int h,int r,u32 top,u32 bottom);
u32 mix(u32 a,u32 b,int t); // t=0..255
void blit(int x,int y,int w,int h,const u32 *pixels,int stride); // opaque, stride in pixels
int measure(const char *s,int size,int style);
int mono_cell(int size);
void text(int x,int y,const char *s,int size,int style,u32 c); // y=top of nominal size-px line box
void text_center(int x,int y,const char *s,int size,int style,u32 c); // x=center
void text_right(int x,int y,const char *s,int size,int style,u32 c);
void present(int x,int y,int w,int h);
#endif
