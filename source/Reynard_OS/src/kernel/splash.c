// Reynard OS - boot splash. Each progress step is a real initialisation stage.
#include "kernel.h"
static Surf lfb,bk; static int shown; static u64 t0; static char label[48];
static void present(Rect r){for(int y=r.y;y<r.y+r.h;y++)copy32(lfb.px+y*lfb.stride+r.x,bk.px+y*bk.stride+r.x,r.w);}
static void ease_fox(int parts,float grow){ int cx=bk.w/2,y=bk.h/2-210; Rect r={cx-100,y-10,200,196}; g_fill(&bk,r.x,r.y,r.w,r.h,C_NIGHT);
  g_circle(&bk,(float)cx,(float)y+88,86*grow,0xFF1C3841u); art_fox_head(&bk,(float)cx-62,(float)y+24,124,parts); present(r); }
static void bar(int pct){ int cx=bk.w/2,y=bk.h/2+150; Rect r={cx-200,y-4,400,44}; g_fill(&bk,r.x,r.y,r.w,r.h,C_NIGHT); g_rrect(&bk,cx-130,y,260,6,3,0xFF24424Bu); if(pct>2)g_rrect(&bk,cx-130,y,260*pct/100,6,3,C_FOX); g_textc(&bk,&f_small,(Rect){cx-200,y+16,400,16},0xFF8FA6A6u,label); present(r); }
void splash_init(void){
  lfb=(Surf){(u32*)(u64)boot.fb,(int)boot.w,(int)boot.h,(int)boot.pitch/4,0,0,(int)boot.w,(int)boot.h}; surf_new(&bk,lfb.w,lfb.h); t0=now_us(); g_clear(&bk,C_NIGHT);
  int cx=bk.w/2,y=bk.h/2; g_textc(&bk,&f_big,(Rect){cx-297,y-2,600,40},C_PAPER,"Reynard OS"); g_textc(&bk,&f_ui,(Rect){cx-300,y+50,600,20},0xFF9DB2B0u,"A small, clever operating system");
  const char*b="Built by " OS_MODEL; int w=text_w(&f_bold,b)+34; g_rrect(&bk,cx-w/2,y+88,w,28,14,C_FOX); g_textc(&bk,&f_bold,(Rect){cx-w/2,y+88,w,28},C_CARD,b);
  present((Rect){0,0,bk.w,bk.h}); strlcpy(label,"Waking the kernel",48); ease_fox(1,.4f);bar(4);
}
static void catch_up(int to){ while(shown<to){shown++;ease_fox(shown,MIN(1.f,.5f+(float)shown*.05f));sleep_us(12000);} }
void splash_step(const char*w,int pct){ strlcpy(label,w,48); bar(pct); catch_up(pct*14/100); }
void splash_finish(void){ strlcpy(label,"Ready",48); catch_up(14); bar(100); u64 e=now_us()-t0; if(e<850000)sleep_us(850000-e); surf_free(&bk); }
