#ifndef LUMA_SHELL_H
#define LUMA_SHELL_H
#include "ui.h"
#include "fs.h"
enum { BAR_H=36, TITLE_H=42, DOCK_H=84, DOCK_STEP=68 };
enum { POP_NONE, POP_LUMA, POP_APPS, POP_WINDOW, POP_HELP, POP_CALENDAR,
       POP_SEARCH, POP_CONTEXT, POP_RESTART, POP_OFF, POP_CONTROLS };
enum { PAGE_APPEARANCE, PAGE_ABOUT, PAGE_GUIDE };
typedef struct {
    const char *name;
    int width,height;
    bool dark;
    void (*draw)(int w,int h);
    void (*event)(const Input *e,int w,int h);
    void (*tick)(u32 now,bool active);
} App;
typedef struct {int x,y,w,h;} Geometry;
typedef struct {
    Geometry box,saved;
    bool made,running,hidden,zoom,moved;
} Window;
typedef struct {
    int x,y,buttons,mods;
    int order[APP_COUNT],count,hovered;
    int popup;
    int scene;
    bool widget,clock24,shortcuts;
    DateTime date;
    int menu_x[6];
} Shell;
extern Shell shell;
extern Window windows[APP_COUNT];
extern const App apps[APP_COUNT];
extern const char *const months[12],*const weekdays[7];
extern const char *const scenes[3];
void invalidate(int x,int y,int w,int h);
bool damaged(int x,int y,int w,int h);
void invalidate_all(void);
int active_app(void);
int window_at(int x,int y);
void draw_windows(void);
void tick_windows(u32 now);
void window_key(const Input *e);
void window_pointer(const Input *e);
void window_leave(int id);
bool pointer_grabbed(void);
void minimize(int id);
void close_app(int id);
void zoom(int id);
void cycle(int direction);
void show_desktop(void);
void desktop_init(void);
void desktop_step(void);
void set_popup(int type);
void draw_popup(void);
void popup_event(const Input *e);
void draw_search_icon(int x,int y,u32 c);
void draw_speaker(int x,int y,u32 c);
void format_time(char *s,int cap,bool seconds);
void format_date(char *s,int cap,bool brief);
void show_page(int page);
void preferences_save(void);
int find_part(const char *s,const char *query);
void wall_preview(int x,int y,int w,int h,int scene);
void draw_chevron(int x,int y,int direction,u32 c);
#endif
