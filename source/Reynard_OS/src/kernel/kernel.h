// Reynard OS - shared kernel declarations.
#pragma once
typedef unsigned char u8; typedef unsigned short u16; typedef unsigned int u32; typedef unsigned long u64;
typedef signed char s8; typedef short s16; typedef int s32; typedef long s64;
typedef unsigned long size_t; typedef u64 uptr;
typedef _Bool bool;
#define true 1
#define false 0
#define NULL ((void*)0)
#define MIN(a,b) ((a)<(b)?(a):(b))
#define MAX(a,b) ((a)>(b)?(a):(b))
#define CLAMP(v,lo,hi) ((v)<(lo)?(lo):(v)>(hi)?(hi):(v))
#define LEN(a) ((int)(sizeof(a)/sizeof((a)[0])))
#define PI 3.14159265358979323846
typedef __builtin_va_list va_list;
#define va_start __builtin_va_start
#define va_end __builtin_va_end
#define va_arg __builtin_va_arg

#define OS_NAME "Reynard OS"
#define OS_VERSION "1.0"
#define OS_MODEL "Claude Fable 5.2"

// ---- port I/O and CPU helpers -------------------------------------------
static inline void outb(u16 p,u8 v){__asm__ volatile("outb %0,%1"::"a"(v),"Nd"(p));}
static inline void outw(u16 p,u16 v){__asm__ volatile("outw %0,%1"::"a"(v),"Nd"(p));}
static inline void outl(u16 p,u32 v){__asm__ volatile("outl %0,%1"::"a"(v),"Nd"(p));}
static inline u8  inb(u16 p){u8 v;__asm__ volatile("inb %1,%0":"=a"(v):"Nd"(p));return v;}
static inline u16 inw(u16 p){u16 v;__asm__ volatile("inw %1,%0":"=a"(v):"Nd"(p));return v;}
static inline u32 inl(u16 p){u32 v;__asm__ volatile("inl %1,%0":"=a"(v):"Nd"(p));return v;}
static inline u64 rdtsc(void){u32 a,d;__asm__ volatile("rdtsc":"=a"(a),"=d"(d));return ((u64)d<<32)|a;}
static inline u64 irq_save(void){u64 f;__asm__ volatile("pushfq;popq %0;cli":"=r"(f)::"memory");return f;}
static inline void irq_restore(u64 f){__asm__ volatile("pushq %0;popfq"::"r"(f):"memory","cc");}
static inline void sti(void){__asm__ volatile("sti");}
static inline void cli(void){__asm__ volatile("cli");}
static inline float fsqrt(float x){return __builtin_sqrtf(x);}
static inline float fabs_(float x){return x<0?-x:x;}
static inline int iabs(int x){return x<0?-x:x;}

// ---- boot information handed over by stage 2 -----------------------------
typedef struct { u64 base,len; u32 type,attr; } __attribute__((packed)) E820;
typedef struct { u32 magic,fb,w,h,pitch,bpp,e820_count,e820_addr,drive,kernel_bytes; } BootInfo;
extern BootInfo boot;
extern char __text_start[],__text_end[],__rodata_end[],__bss_start[],__bss_end[],__kernel_end[];

// ---- lib.c ---------------------------------------------------------------
void *memcpy(void*,const void*,size_t); void *memmove(void*,const void*,size_t);
void *memset(void*,int,size_t); int memcmp(const void*,const void*,size_t);
void fill32(u32*d,u32 v,int n); void copy32(u32*d,const u32*s,int n);
int strlen(const char*); int strcmp(const char*,const char*); int strncmp(const char*,const char*,int);
void strlcpy(char*,const char*,int); void strlcat(char*,const char*,int); const char *strchr(const char*,int);
bool str_ends(const char*,const char*); int atoi_(const char*); u64 parse_num(const char*,const char**);
int vsnprintf_(char*,int,const char*,va_list);
int snprintf_(char*,int,const char*,...) __attribute__((format(printf,3,4)));
void klog(const char*,...) __attribute__((format(printf,1,2)));
extern char klog_buf[16384]; extern u32 klog_len;
double k_sin(double),k_cos(double),k_tan(double),k_exp(double),k_ln(double),k_pow(double,double),k_atan(double),k_atan2(double,double);
double k_floor(double);
u32 rnd(void); int rnd_range(int lo,int hi); void rnd_seed(u32);
bool eval_expr(const char*s,double*out,const char**err); void fmt_num(char*b,int n,double v);

// ---- cpu.c ---------------------------------------------------------------
typedef struct { u8 fx[512]; u64 r15,r14,r13,r12,r11,r10,r9,r8,rbp,rdi,rsi,rdx,rcx,rbx,rax,vec,err,rip,cs,rflags,rsp,ss; } Frame;
typedef void (*IrqFn)(void);
void cpu_init(void); void irq_install(int irq,IrqFn fn,const char*name); extern u64 irq_count[16]; extern const char*irq_name[16];
void panic(const char*msg) __attribute__((noreturn));
void cpuid(u32 leaf,u32*a,u32*b,u32*c,u32*d); void cpu_brand(char*out48);
void reboot(void); void poweroff(void); void acpi_init(void);

// ---- time.c --------------------------------------------------------------
typedef struct { int year,mon,day,hour,min,sec,wday; } DateTime;
void time_init(void); u64 now_us(void); u64 now_ms(void); void rtc_read(DateTime*); extern u64 tsc_khz;
extern const char *const mon_name[12]; extern const char *const day_name[7];

// ---- mem.c ---------------------------------------------------------------
void mem_init(void); void *kmalloc(size_t); void *kzalloc(size_t); void kfree(void*);
void mem_stats(u64*total,u64*used,u32*blocks); extern u64 ram_total;

// ---- sched.c -------------------------------------------------------------
enum { T_FREE,T_READY,T_SLEEP,T_BLOCKED,T_DEAD };
enum { PRI_IDLE,PRI_LOW,PRI_NORMAL,PRI_HIGH };
typedef struct { int id,state,pri; char name[20]; Frame*sp; u8*stack; u32 stack_size; u64 wake,cpu_tsc,switches,last_in; const void*wait; bool killable; } Thread;
#define MAX_THREADS 24
extern Thread threads[MAX_THREADS]; extern int cur_thread; extern u64 ctx_switches;
typedef struct { volatile int count; } Sem; typedef struct { volatile int owner; } Mutex;
void sched_init(void); int thread_create(const char*name,void(*fn)(void*),void*arg,int pri,u32 stack);
Frame *sched_switch(Frame*); void sched_tick(void); extern volatile bool need_resched;
void yield(void); void sleep_us(u64); void thread_exit(void) __attribute__((noreturn)); bool thread_kill(int id);
void sem_post(Sem*); void sem_wait(Sem*); void mutex_lock(Mutex*); void mutex_unlock(Mutex*);

// ---- input.c -------------------------------------------------------------
enum { K_UP=0x100,K_DOWN,K_LEFT,K_RIGHT,K_HOME,K_END,K_PGUP,K_PGDN,K_INS,K_DEL,K_F1,K_F2,K_F3,K_F4,K_F5,K_F6,K_F7,K_F8,K_F9,K_F10,K_F11,K_F12,K_WIN,K_SHIFT,K_CTRL,K_ALT,K_CAPS };
enum { MOD_SHIFT=1,MOD_CTRL=2,MOD_ALT=4,MOD_CAPS=8 };
typedef struct { u16 key; u8 sc,mods; bool down; } KeyEv;
typedef struct { s16 dx,dy; s8 dz; u8 btn; bool abs; int ax,ay; } MouseEv;
void input_init(void); bool key_poll(KeyEv*); bool mouse_poll(MouseEv*); extern volatile bool key_state[256];
extern bool mouse_wheel_ok,vmmouse_ok;

// ---- pci / ata / fs ------------------------------------------------------
typedef struct { u8 bus,dev,fn,cls,sub; u16 vid,did; } PciDev; extern PciDev pci_devs[32]; extern int pci_count;
void pci_init(void); const char *pci_class_name(int cls,int sub);
bool ata_init(void); bool ata_read(u32 lba,int n,void*); bool ata_write(u32 lba,int n,const void*); extern char ata_model[41]; extern u32 ata_sectors; extern bool ata_present;
typedef struct { char name[40]; u32 size,first,mtime,flags; u8 pad[8]; } FsEntry;
#define FS_MAXFILES 128
void fs_init(void); extern FsEntry fs_dir[FS_MAXFILES]; extern bool fs_persistent;
void *fs_read(const char*name,u32*len); bool fs_write(const char*name,const void*,u32 len); bool fs_delete(const char*name);
FsEntry *fs_find(const char*name); void fs_usage(u32*used_kb,u32*total_kb); extern u32 fs_generation;

// ---- sound.c -------------------------------------------------------------
enum { I_BELL,I_PLUCK,I_ORGAN,I_CHIP,I_BASS,I_NOISE,I_COUNT };
void sound_init(void); void sound_start(void); extern bool sb16_ok; extern bool sound_on; extern const char*const instr_name[I_COUNT];
void snd_note(int instr,float midi,int vol,int ms,int delay_ms,int pan); void snd_stop_all(void);
void snd_click(void); void snd_chime(void); void snd_error(void);
extern s16 snd_scope[1024]; extern volatile u32 snd_scope_pos;

// ---- gfx.c ---------------------------------------------------------------
typedef struct { u32*px; int w,h,stride,cx0,cy0,cx1,cy1; } Surf;
typedef struct { int x,y,w,h; } Rect;
#define RGB(r,g,b) (0xFF000000u|((u32)(r)<<16)|((u32)(g)<<8)|(u32)(b))
static inline u32 mix(u32 d,u32 s,u32 a){ // a: 0..255 coverage
  a+=a>>7; u32 ia=256-a;
  return 0xFF000000u|((((d&0xFF00FF)*ia+(s&0xFF00FF)*a)>>8)&0xFF00FF)|((((d&0xFF00)*ia+(s&0xFF00)*a)>>8)&0xFF00);
}
static inline u32 with_alpha(u32 c,int a){return (c&0xFFFFFF)|((u32)a<<24);}
u32 shade(u32 c,int pct);               // -100..100 darken / lighten
bool surf_new(Surf*,int w,int h); void surf_free(Surf*); Surf surf_sub(Surf*,int x,int y,int w,int h);
void g_clip(Surf*,int x,int y,int w,int h); void g_noclip(Surf*);
void g_clear(Surf*,u32); void g_px(Surf*,int x,int y,u32 c,int cov);
void g_fill(Surf*,int x,int y,int w,int h,u32 c); void g_vgrad(Surf*,int x,int y,int w,int h,u32 c0,u32 c1);
void g_frame(Surf*,int x,int y,int w,int h,u32 c);
void g_rrect(Surf*,int x,int y,int w,int h,int r,u32 c); void g_rrect_grad(Surf*,int x,int y,int w,int h,int r,u32 c0,u32 c1);
void g_rframe(Surf*,int x,int y,int w,int h,int r,u32 c);
void g_circle(Surf*,float cx,float cy,float r,u32 c); void g_ring(Surf*,float cx,float cy,float r,float t,u32 c);
void g_ellipse(Surf*,float cx,float cy,float rx,float ry,u32 c);
void g_line(Surf*,float x0,float y0,float x1,float y1,float w,u32 c); void g_thin(Surf*,int x0,int y0,int x1,int y1,u32 c);
void g_poly(Surf*,const float*xy,int n,u32 c); void g_polyt(Surf*,const s8*xy,int n,float ox,float oy,float sx,float sy,u32 c);
void g_blit(Surf*d,int x,int y,const Surf*s); void g_blita(Surf*d,int x,int y,const Surf*s,int alpha);
void g_blits(Surf*d,Rect r,const Surf*s,int alpha);
void g_shadow(Surf*,Rect box,int oy,int alpha); void surf_alpha_from(Surf*out,const Surf*on_black,const Surf*on_white);
bool rect_hit(Rect,int x,int y); Rect rect_and(Rect,Rect); Rect rect_or(Rect,Rect);

// ---- font.c --------------------------------------------------------------
typedef struct { u8*bm; s16 w,h,xo,yo,adv; } Glyph;
typedef struct { Glyph g[128]; int cap,xh,asc,desc,line,cell; } Font;
extern Font f_small,f_ui,f_bold,f_mono,f_head,f_big,f_clock;
void font_init(void); int g_text(Surf*,const Font*,int x,int y,u32 c,const char*s); // y = top of the cap box
int g_textn(Surf*,const Font*,int x,int y,u32 c,const char*s,int n); int text_w(const Font*,const char*s);
void g_textc(Surf*,const Font*,Rect r,u32 c,const char*s); void g_char(Surf*,const Font*,int x,int y,u32 c,int ch);
int g_textwrap(Surf*,const Font*,int x,int y,int w,u32 c,const char*s);

// ---- art.c ---------------------------------------------------------------
void art_fox_head(Surf*,float x,float y,float size,int parts); void art_wallpaper(Surf*,int theme);
void art_fox_run(Surf*,float x,float y,float s,float phase,int pose); void art_grapes(Surf*,float x,float y,float s);
void art_pine(Surf*,float x,float y,float h,u32 c); extern const char*const theme_name[3];

// ---- palette -------------------------------------------------------------
#define C_INK    0xFF1D2B30u
#define C_INK2   0xFF56666Au
#define C_PAPER  0xFFF6EEDFu
#define C_PAPER2 0xFFEADFCAu
#define C_PAPER3 0xFFD9CBB1u
#define C_CARD   0xFFFDF9F0u
#define C_FOX    0xFFE2692Bu
#define C_FOXD   0xFFB84A17u
#define C_TEAL   0xFF2C6468u
#define C_TEALD  0xFF1F434Au
#define C_NIGHT  0xFF13252Cu
#define C_PLUM   0xFF7A3B57u
#define C_MOSS   0xFF6E8B3Du
#define C_GOLD   0xFFE9B44Cu

// ---- wm.c ----------------------------------------------------------------
enum { EV_KEY,EV_KEYUP,EV_DOWN,EV_UP,EV_MOVE,EV_WHEEL,EV_RESIZE,EV_LEAVE };
typedef struct { int type,x,y,btn,key,mods,dz; bool dbl; } Ev;
typedef struct Win Win;
enum { A_RESIZE=1,A_MULTI=2 };
typedef struct App { const char*name; const char*title; int w,h,minw,minh,flags; void(*open)(Win*,const char*arg); void(*close)(Win*); void(*event)(Win*,Ev*); void(*draw)(Win*,Surf*); void(*tick)(Win*,float dt); void(*icon)(Surf*); } App;
struct Win { const App*app; char title[64]; int x,y,w,h; Surf full,view; bool dirty,frame_dirty,minimized,maximized,closing,used; Rect restore; float anim; int animdir; Rect anim_to; void*data; int mx,my,mb; Rect drect; int hotbtn; };
extern const App *const apps[]; extern const int app_count; extern const App app_about; // last entry is About, not docked extern Surf screen;
void wm_main(void*); Win *wm_open(const App*,const char*arg); Win *wm_open_name(const char*name,const char*arg); void wm_close(Win*);
void wm_title(Win*,const char*); bool wm_focused(Win*); void wm_set_theme(int); int wm_theme(void); void wm_dirty(Win*); void wm_dirty_rect(Win*,int x,int y,int w,int h);
bool wm_open_file(const char*name); extern u32 wm_frames,wm_fps; void wm_toast(const char*);
bool ui_button(Surf*,Win*,Rect r,const char*label,int style); // draws; returns hover
extern float cpu_load; void wm_shutdown(bool restart);
void splash_init(void); void splash_step(const char*what,int pct); void splash_finish(void);
