#ifndef NEON_WM_H
#define NEON_WM_H

#include "types.h"
#include "ps2.h"

#define WM_MAX_WINDOWS 8
#define WM_TITLEBAR_H  28
#define WM_TOPBAR_H    30
#define WM_DOCK_H      64

typedef enum {
    APP_TERMINAL = 0,
    APP_3D       = 1,
    APP_PAINT    = 2,
    APP_GAME     = 3,
    APP_CALC     = 4,
    APP_SYSMON   = 5,
    APP_COUNT    = 6
} AppId;

typedef struct Window Window;

typedef void (*WinRenderFn)(Window* win, int32_t cx, int32_t cy, int32_t cw, int32_t ch);
typedef void (*WinMouseFn)(Window* win, int32_t lx, int32_t ly, const MouseState* m);
typedef void (*WinKeyFn)(Window* win, const KeyEvent* ev);
typedef void (*WinTickFn)(Window* win, uint32_t dt_ms);

struct Window {
    AppId       id;
    char        title[40];
    int32_t     x, y, w, h;
    uint32_t    accent_color;
    bool        open;
    bool        minimized;
    WinRenderFn on_render;
    WinMouseFn  on_mouse;
    WinKeyFn    on_key;
    WinTickFn   on_tick;
    void*       state;
};

void    wm_init(const BootInfo* info);
Window* wm_register_app(AppId id, const char* title, int32_t x, int32_t y,
                        int32_t w, int32_t h, uint32_t accent,
                        WinRenderFn on_render, WinMouseFn on_mouse,
                        WinKeyFn on_key, WinTickFn on_tick, void* state);
void    wm_open_app(AppId id);
void    wm_close_app(AppId id);
void    wm_focus_app(AppId id);
void    wm_toggle_app(AppId id);
void    wm_run_loop(void);

const BootInfo* wm_get_boot_info(void);
void            wm_get_cpu_brand(char* out, size_t max_len);

#endif
