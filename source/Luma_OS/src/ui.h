#ifndef LUMA_UI_H
#define LUMA_UI_H
#include "gfx.h"
#include "hw.h"
enum { FILES, TERMINAL, NOTES, SKETCH, CALC, ORBIT, BREAKER, SETTINGS, APP_COUNT };
enum { APP_DOWN=20, APP_MOVE, APP_UP, APP_SCROLL, APP_BLUR, APP_FOCUS, APP_OPEN, APP_RESIZE };
typedef struct {
    int type,x,y,button,buttons,wheel,key,ch,mods;
} Input;
#define INK 0x1A2640
#define SUB 0x596B84
#define PAPER 0xF7F9FD
#define RULE 0xDDE4EF
#define BLUE 0x316AE9
#define SKY 0x73D6FF
#define NAVY 0x101A30
#define PANEL 0x192741
#define MUTED 0xA5B7D4
#define WHITE 0xFFFFFF
#define CORAL 0xFF7566
#define GOLD 0xFFCD78
#define MINT 0x61E5BC
static inline bool inside(int x,int y,int l,int t,int w,int h){
    return (unsigned)(x-l)<(unsigned)w && (unsigned)(y-t)<(unsigned)h;
}
bool hover(int x,int y,int w,int h);
void redraw(void);
void toast(const char *message);
void open_app(int app);
void open_file(int slot);
const char *app_name(int app);
void open_help(void);
void set_wallpaper(int index);
int wallpaper(void);
typedef struct __attribute__((packed)) {
    u64 base, length;
    u32 kind, attr;
} BiosRegion;
const BiosRegion *memory_map(u32 *count);
u32 memory_mb(void);
const char *cpu_name(void);
void clipboard_set(const char *s,int n);
const char *clipboard_get(void);
void button(int x,int y,int w,int h,const char *label,bool primary,bool dark);
void app_icon(int app,int x,int y,int size);
#define APP_HANDLERS(name) \
    void name##_draw(int w,int h); \
    void name##_event(const Input *e,int w,int h); \
    void name##_tick(u32 now,bool active)
APP_HANDLERS(files);
APP_HANDLERS(terminal);
APP_HANDLERS(notes);
APP_HANDLERS(sketch);
APP_HANDLERS(calc);
APP_HANDLERS(orbit);
APP_HANDLERS(breaker);
APP_HANDLERS(settings);
void notes_open(int slot);
void sketch_open(int slot);
bool file_is_pixel(int slot);
bool sketch_dirty(void);
bool notes_dirty(void);
void settings_page(int page);
bool calculate(const char *expression,char *result,int cap);
#endif
