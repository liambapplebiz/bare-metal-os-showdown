// Reynard OS - compositing window manager, dock, menus, notifications.
#include "kernel.h"
enum { TH=32,RAD=9,BARH=28,ICON=46,IGAP=10,DPAD=11,MAXW=24 };
Surf screen; static Surf lfb,wall,desk,cur_s; static Surf icons[16]; static int theme;
static Win wins[MAXW]; static Win*order[MAXW]; static int nwin;
static int mx,my,mbtn; static Win*cap; static int drag,dragx,dragy; static Rect drag0; // drag: 0 none 1 move 2 resize 3 content
static float lift[16]; static int dock_hot=-1; static bool dock_anim; u32 wm_frames,wm_fps; float cpu_load; static int quitting;
static char toast[64]; static u64 toast_until; static DateTime now_dt;
#define NDOCK (app_count-1)

// ---- damage tracking -----------------------------------------------------
static Rect dmg[24]; static int ndmg;
static void damage(Rect r){
  r=rect_and(r,(Rect){0,0,screen.w,screen.h}); if(r.w<=0||r.h<=0)return;
  for(int i=0;i<ndmg;i++){ Rect u=rect_or(r,dmg[i]); if((s64)u.w*u.h<=((s64)r.w*r.h+(s64)dmg[i].w*dmg[i].h)*5/4){dmg[i]=dmg[--ndmg];damage(u);return;} }
  if(ndmg==24){Rect u=r;for(int i=0;i<ndmg;i++)u=rect_or(u,dmg[i]);ndmg=1;dmg[0]=u;return;}
  dmg[ndmg++]=r;
}
static Rect outer(Win*w){return (Rect){w->x,w->y,w->w+2,w->h+TH+1};}
static Rect shadowed(Rect r){return (Rect){r.x-24,r.y-18,r.w+48,r.h+52};}
static void damage_win(Win*w){damage(shadowed(outer(w)));}
static Rect dock_rect(void){int w=NDOCK*(ICON+IGAP)-IGAP+2*DPAD;return (Rect){(screen.w-w)/2,screen.h-ICON-2*DPAD-10,w,ICON+2*DPAD};}
static Rect dock_icon(int i){Rect d=dock_rect();return (Rect){d.x+DPAD+i*(ICON+IGAP),d.y+DPAD-2,ICON,ICON};}
static void damage_dock(void){Rect d=dock_rect();damage((Rect){d.x-40,d.y-50,d.w+80,d.h+60});}

// ---- windows -------------------------------------------------------------
static Win *top_win(void){for(int i=nwin-1;i>=0;i--)if(!order[i]->minimized&&!order[i]->closing)return order[i];return NULL;}
bool wm_focused(Win*w){return w==top_win();}
void wm_dirty(Win*w){w->dirty=true;w->drect=(Rect){0,0,w->w,w->h};}
void wm_dirty_rect(Win*w,int x,int y,int ww,int hh){Rect r=rect_and((Rect){x,y,ww,hh},(Rect){0,0,w->w,w->h});if(r.w<=0||r.h<=0)return;w->drect=w->dirty?rect_or(w->drect,r):r;w->dirty=true;}
void wm_title(Win*w,const char*t){if(strcmp(w->title,t)){strlcpy(w->title,t,64);w->frame_dirty=true;damage((Rect){0,0,screen.w,BARH});}}
static void frames_dirty(void){for(int i=0;i<nwin;i++)order[i]->frame_dirty=true;damage((Rect){0,0,screen.w,BARH});}
static void raise_win(Win*w){ int i=0;while(i<nwin&&order[i]!=w)i++; if(i>=nwin)return; bool was=top_win()==w; for(;i<nwin-1;i++)order[i]=order[i+1]; order[nwin-1]=w;
  if(w->minimized){w->minimized=false;w->anim=0;w->animdir=3;} if(!was){frames_dirty();damage_win(w);} damage_dock(); }
static bool resize_surf(Win*w,int nw,int nh){ Surf s; if(!surf_new(&s,nw+2,nh+TH+1))return false; surf_free(&w->full); w->full=s;w->w=nw;w->h=nh;g_clear(&w->full,C_PAPER);w->view=surf_sub(&w->full,1,TH,nw,nh);w->frame_dirty=true;wm_dirty(w);return true; }
Win *wm_open(const App*a,const char*arg){
  if(!(a->flags&A_MULTI))for(int i=0;i<nwin;i++)if(order[i]->app==a&&!order[i]->closing){Win*w=order[i];raise_win(w);if(arg&&a->open)a->open(w,arg);return w;}
  Win*w=NULL; for(int i=0;i<MAXW&&!w;i++)if(!wins[i].used)w=&wins[i]; if(!w){wm_toast("Too many windows are open");return NULL;}
  memset(w,0,sizeof*w); w->app=a;strlcpy(w->title,a->title,64); int ww=MIN(a->w,screen.w-20),hh=MIN(a->h,screen.h-BARH-TH-12);
  if(!resize_surf(w,ww,hh)){wm_toast("Not enough memory");return NULL;}
  w->used=true; static int casc; int c=casc++%6; w->x=CLAMP((screen.w-ww)/2-110+c*44,4,MAX(4,screen.w-ww-6)); w->y=CLAMP((screen.h-hh-TH)/2-70+c*26,BARH+6,MAX(BARH+6,screen.h-hh-TH-92));
  if(arg&&!strcmp(arg,"welcome")&&screen.h>=760){w->x=52;w->y=212;} // leave the wallpaper clock visible
  w->mx=w->my=-1; w->anim=0;w->animdir=1; order[nwin++]=w; if(a->open)a->open(w,arg); frames_dirty();damage_dock(); return w;
}
Win *wm_open_name(const char*n,const char*arg){for(int i=0;i<app_count;i++)if(!strcmp(apps[i]->name,n))return wm_open(apps[i],arg);return NULL;}
void wm_close(Win*w){if(w->closing)return;w->closing=true;w->anim=1;w->animdir=-1;frames_dirty();damage_dock();}
static void destroy(Win*w){ damage_win(w); if(cap==w){cap=NULL;drag=0;} if(w->app->close)w->app->close(w); kfree(w->data);surf_free(&w->full); int i=0;while(order[i]!=w)i++;for(;i<nwin-1;i++)order[i]=order[i+1];nwin--; w->used=false; frames_dirty();damage_dock(); }
static void minimize(Win*w){w->anim=1;w->animdir=2;frames_dirty();damage_dock();}
static void send_resize(Win*w){Ev e={.type=EV_RESIZE,.x=w->w,.y=w->h};if(w->app->event)w->app->event(w,&e);wm_dirty(w);}
static void toggle_max(Win*w){ if(!(w->app->flags&A_RESIZE))return; damage_win(w); Rect d=dock_rect();
  if(w->maximized){if(!resize_surf(w,w->restore.w,w->restore.h))return;w->x=w->restore.x;w->y=w->restore.y;w->maximized=false;}
  else{Rect r={w->x,w->y,w->w,w->h};if(!resize_surf(w,screen.w-14,d.y-BARH-TH-14))return;w->restore=r;w->x=6;w->y=BARH+6;w->maximized=true;}
  send_resize(w);damage_win(w); }
bool wm_open_file(const char*n){const char*a=str_ends(n,".pic")?"paint":str_ends(n,".song")?"music":"notes";return wm_open_name(a,n)!=NULL;}
void wm_toast(const char*t){strlcpy(toast,t,64);toast_until=now_us()+2400000;damage((Rect){screen.w-420,BARH,420,64});}

static Rect btn_rect(Win*w,int b){ // 0 close, 1 maximise, 2 minimise (content-frame coordinates)
  int x=w->full.w-25; if(b>=1)x-=23; if(b==2&&(w->app->flags&A_RESIZE))x-=23; return (Rect){x-2,TH/2-10,20,20}; }
static void draw_frame(Win*w){
  Surf*s=&w->full; bool f=wm_focused(w); int W=s->w; u32 c0=f?0xFF2A555Cu:0xFFC9C1AFu,c1=f?C_TEALD:0xFFBDB4A0u,tx=f?C_PAPER:0xFF5F6764u;
  g_vgrad(s,0,0,W,TH,c0,c1); g_fill(s,0,TH-1,W,1,f?0xFF16343Au:0xFFA79E8Au); g_fill(s,0,TH,1,s->h-TH,f?0xFF2C565Cu:0xFFB5AB97u);g_fill(s,W-1,TH,1,s->h-TH,f?0xFF2C565Cu:0xFFB5AB97u);g_fill(s,0,s->h-1,W,1,f?0xFF2C565Cu:0xFFB5AB97u);
  g_fill(s,RAD,0,W-2*RAD,1,f?0xFF4B7A80u:0xFFDDD6C6u);
  g_clip(s,12,0,btn_rect(w,2).x-20,TH); g_text(s,&f_bold,14,(TH-10)/2,tx,w->title); g_noclip(s);
  for(int b=0;b<3;b++){ if(b==1&&!(w->app->flags&A_RESIZE))continue; Rect r=btn_rect(w,b); float cx=(float)r.x+10,cy=(float)r.y+10; bool h=w->hotbtn==b+1; u32 bc=b==0?(f?C_FOX:0xFF9C937Fu):(f?0xFF4C7D82u:0xFFA9A08Cu); if(h)bc=shade(bc,18); g_circle(s,cx,cy,8,bc); u32 k=h||f?C_PAPER:0xFFE4DCCAu;
    if(b==0){g_line(s,cx-2.6f,cy-2.6f,cx+2.6f,cy+2.6f,1.5f,k);g_line(s,cx+2.6f,cy-2.6f,cx-2.6f,cy+2.6f,1.5f,k);} else if(b==1)g_rframe(s,r.x+7,r.y+7,7,7,1,k); else g_line(s,cx-3,cy,cx+3,cy,1.5f,k); }
  if(w->app->flags&A_RESIZE){} w->frame_dirty=false;
}

// ---- menus ---------------------------------------------------------------
enum { M_ABOUT=100,M_WALL,M_SOUND,M_RESTART,M_OFF,M_SEP=-1 };
static struct { bool open; Rect r; int n,hot; struct{char t[40];int id;}it[20]; } menu;
static int item_h(int i){return menu.it[i].id==M_SEP?9:26;}
static void menu_add(const char*t,int id){if(menu.n<20){strlcpy(menu.it[menu.n].t,t,40);menu.it[menu.n++].id=id;}}
static void menu_close(void){if(menu.open){menu.open=false;damage(shadowed(menu.r));damage((Rect){0,0,200,BARH});}}
static void menu_show(int x,int y){int h=12;for(int i=0;i<menu.n;i++)h+=item_h(i);menu.r=(Rect){CLAMP(x,4,screen.w-226),CLAMP(y,BARH,screen.h-h-6),220,h};menu.open=true;menu.hot=-1;damage(shadowed(menu.r));damage((Rect){0,0,200,BARH});}
static void fox_menu(void){ menu.n=0; menu_add("About Reynard OS",M_ABOUT);menu_add("",M_SEP); for(int i=0;i<NDOCK;i++)menu_add(apps[i]->title,i); menu_add("",M_SEP);menu_add("Next wallpaper",M_WALL);menu_add(sound_on?"Turn sound off":"Turn sound on",M_SOUND);menu_add("",M_SEP);menu_add("Restart",M_RESTART);menu_add("Power off",M_OFF); menu_show(6,BARH+4); }
static void menu_do(int id){ menu_close(); if(id<0)return; if(id<NDOCK)wm_open(apps[id],NULL); else switch(id){case M_ABOUT:wm_open(&app_about,NULL);break;case M_WALL:wm_set_theme((theme+1)%3);break;case M_SOUND:sound_on=!sound_on;if(!sound_on)snd_stop_all();else snd_click();damage((Rect){0,0,screen.w,BARH});break;case M_RESTART:quitting=1;break;case M_OFF:quitting=2;break;} }
static int menu_at(int x,int y){if(!rect_hit(menu.r,x,y))return -1;int yy=menu.r.y+6;for(int i=0;i<menu.n;i++){int h=item_h(i);if(y>=yy&&y<yy+h)return menu.it[i].id==M_SEP?-1:i;yy+=h;}return -1;}
static void draw_menu(Surf*s){
  if(!menu.open)return; Rect r=menu.r; g_shadow(s,r,6,130); g_rrect(s,r.x,r.y,r.w,r.h,9,C_CARD);g_rframe(s,r.x,r.y,r.w,r.h,9,C_PAPER3); int y=r.y+6;
  for(int i=0;i<menu.n;i++){ int h=item_h(i),id=menu.it[i].id; if(id==M_SEP){g_fill(s,r.x+12,y+4,r.w-24,1,C_PAPER2);y+=h;continue;} bool hot=menu.hot==i; if(hot)g_rrect(s,r.x+6,y,r.w-12,h,6,C_FOX);
    int tx=r.x+16; if(id<NDOCK){Rect ir={r.x+14,y+4,18,18};Surf*ic=&icons[id];(void)ir; for(int b=0;b<18;b++)for(int a=0;a<18;a++){u32 c=ic->px[(b*ICON/18+1)*ic->stride+a*ICON/18+1];g_px(s,r.x+14+a,y+4+b,c|0xFF000000u,(int)(c>>24));} tx+=26; char k[8];snprintf_(k,8,"F%d",id+1);g_text(s,&f_small,r.x+r.w-18-text_w(&f_small,k),y+9,hot?C_PAPER2:0xFF9A9482u,k);}
    g_text(s,&f_ui,tx,y+8,hot?C_CARD:C_INK,menu.it[i].t); y+=h; }
}

// ---- compositor ----------------------------------------------------------
static void blit_window(Surf*d,Win*w){
  Surf*s=&w->full; int x0=MAX(w->x,d->cx0),x1=MIN(w->x+s->w,d->cx1); if(x1<=x0)return; static u8 cv[RAD][RAD]; if(!cv[RAD-1][RAD-1])for(int j=0;j<RAD;j++)for(int i=0;i<RAD;i++){float dx=RAD-i-.5f,dy=RAD-j-.5f;cv[j][i]=(u8)(CLAMP(RAD-fsqrt(dx*dx+dy*dy)+.5f,0.f,1.f)*255);}
  for(int y=MAX(w->y,d->cy0);y<MIN(w->y+s->h,d->cy1);y++){ int j=y-w->y,k=MIN(j,s->h-1-j); const u32*b=s->px+j*s->stride-w->x; u32*a=d->px+y*d->stride;
    if(k>=RAD){copy32(a+x0,b+x0,x1-x0);continue;}
    for(int x=x0;x<x1;x++){int i=x-w->x,e=MIN(i,s->w-1-i);if(e>=RAD){int end=MIN(x1,w->x+s->w-RAD);copy32(a+x,b+x,end-x);x=end-1;continue;}u8 c=cv[k][e];if(c)a[x]=mix(a[x],b[x],c);} }
}
static float ease(float t){return 1-(1-t)*(1-t)*(1-t);}
static Rect anim_rect(Win*w){ Rect o=outer(w); float t=ease(CLAMP(w->anim,0.f,1.f));
  if(w->animdir==2||w->animdir==3){int k=0;while(k<NDOCK&&apps[k]!=w->app)k++;Rect d=dock_icon(MIN(k,NDOCK-1));return (Rect){(int)((float)d.x+(float)(o.x-d.x)*t),(int)((float)d.y+(float)(o.y-d.y)*t),(int)((float)d.w+(float)(o.w-d.w)*t),(int)((float)d.h+(float)(o.h-d.h)*t)};}
  float k=.88f+.12f*t;int ww=(int)((float)o.w*k),hh=(int)((float)o.h*k);return (Rect){o.x+(o.w-ww)/2,o.y+(o.h-hh)/2+(int)((1-t)*14),ww,hh}; }
static void draw_topbar(Surf*s){
  if(s->cy0>=BARH)return; g_fill(s,0,0,s->w,BARH,with_alpha(C_NIGHT,205)); if(menu.open&&menu.r.x==6)g_rrect(s,4,3,124,22,6,with_alpha(C_FOX,200));
  art_fox_head(s,10,3,22,99); g_text(s,&f_bold,38,9,C_PAPER,OS_NAME); Win*t=top_win(); if(t){g_fill(s,134,8,1,12,0xFF4E686Cu);g_text(s,&f_ui,146,9,0xFFB9C6C0u,t->title);}
  char b[64]; snprintf_(b,64,"%.3s %d %.3s  %02d:%02d",day_name[now_dt.wday],now_dt.day,mon_name[now_dt.mon-1],now_dt.hour,now_dt.min); int x=s->w-14-text_w(&f_bold,b); g_text(s,&f_bold,x,9,C_PAPER,b);
  x-=30; g_poly(s,(float[]){(float)x,11.5f,(float)x+4,11.5f,(float)x+9,7,(float)x+9,21,(float)x+4,16.5f,(float)x,16.5f},6,0xFFB9C6C0u); if(sound_on){g_line(s,(float)x+12.5f,11.5f,(float)x+12.5f,16.5f,1.3f,0xFFB9C6C0u);g_line(s,(float)x+16,9.5f,(float)x+16,18.5f,1.3f,0xFFB9C6C0u);}else g_line(s,(float)x-1,22,(float)x+15,6,1.6f,C_FOX);
  snprintf_(b,64,"CPU %d%%",(int)(cpu_load*100+.5f)); x-=78; g_text(s,&f_ui,x,9,0xFFB9C6C0u,b);
}
static void draw_dock(Surf*s){
  Rect d=dock_rect(); if(s->cy1<d.y-50||s->cx1<d.x-40||s->cx0>d.x+d.w+40)return;
  g_rrect(s,d.x,d.y+3,d.w,d.h,18,0x40101C20);g_rrect(s,d.x,d.y,d.w,d.h,18,with_alpha(C_PAPER,222)); g_rframe(s,d.x,d.y,d.w,d.h,18,with_alpha(C_CARD,190));
  for(int i=0;i<NDOCK;i++){ Rect r=dock_icon(i); int l=(int)(lift[i]+.5f); g_rrect(s,r.x+2,r.y+4,r.w-4,r.h,12,0x30101C20); g_blita(s,r.x-1,r.y-l-1,&icons[i],255);
    bool run=false;for(int k=0;k<nwin;k++)run|=order[k]->app==apps[i]&&!order[k]->closing; if(run)g_circle(s,(float)r.x+ICON/2.f,(float)(d.y+d.h)-5.5f,2.2f,C_FOX); }
  if(dock_hot>=0){const char*t=apps[dock_hot]->title;Rect r=dock_icon(dock_hot);int w=text_w(&f_bold,t)+24,x=r.x+ICON/2-w/2,y=d.y-34;g_rrect(s,x,y,w,25,8,with_alpha(C_NIGHT,235));g_textc(s,&f_bold,(Rect){x,y,w,25},C_PAPER,t);}
}
static void draw_toast(Surf*s){ if(!toast_until)return; int w=text_w(&f_bold,toast)+58,x=screen.w-w-14,y=BARH+12; g_rrect(s,x,y,w,38,10,with_alpha(C_NIGHT,240));art_fox_head(s,(float)x+10,(float)y+8,22,99);g_text(s,&f_bold,x+40,y+14,C_PAPER,toast); }
static void compose(Rect r){
  Surf*s=&screen; g_clip(s,r.x,r.y,r.w,r.h); int from=-1;
  for(int i=nwin-1;i>=0&&from<0;i--){Win*w=order[i];if(w->minimized||w->animdir)continue;Rect o=outer(w);bool c=r.x>=o.x&&r.x+r.w<=o.x+o.w&&r.y>=o.y&&r.y+r.h<=o.y+o.h;if(c&&((r.y>=o.y+RAD&&r.y+r.h<=o.y+o.h-RAD)||(r.x>=o.x+RAD&&r.x+r.w<=o.x+o.w-RAD)))from=i;}
  if(from<0){g_blit(s,0,0,&desk);from=0;}
  for(int i=from;i<nwin;i++){ Win*w=order[i]; if(w->minimized)continue;
    if(w->animdir){float t=CLAMP(w->anim,0.f,1.f);g_blits(s,anim_rect(w),&w->full,(int)(t*255));continue;}
    Rect o=outer(w),v=rect_and(shadowed(o),r); if(v.w<=0||v.h<=0)continue; g_shadow(s,o,7,wm_focused(w)?135:75); blit_window(s,w); }
  draw_topbar(s);draw_dock(s);draw_toast(s);draw_menu(s);
  g_blita(s,mx-2,my-2,&cur_s,255);
  for(int y=r.y;y<r.y+r.h;y++)copy32(lfb.px+y*lfb.stride+r.x,s->px+y*s->stride+r.x,r.w);
  g_noclip(s);
}
static void bake_desk(void){ memcpy(desk.px,wall.px,(size_t)wall.w*(size_t)wall.h*4); char b[48]; u32 c=theme==2?0xFF28494Cu:C_PAPER; snprintf_(b,48,"%02d:%02d",now_dt.hour,now_dt.min); g_text(&desk,&f_clock,52,80,c,b); snprintf_(b,48,"%s, %d %s",day_name[now_dt.wday],now_dt.day,mon_name[now_dt.mon-1]); g_text(&desk,&f_head,56,164,c,b); }
static void full_damage(void){ndmg=0;damage((Rect){0,0,screen.w,screen.h});}
void wm_set_theme(int t){theme=((t%3)+3)%3;art_wallpaper(&wall,theme);bake_desk();full_damage();char b[48];snprintf_(b,48,"Wallpaper: %s",theme_name[theme]);wm_toast(b);}
int wm_theme(void){return theme;}

// ---- shared widget -------------------------------------------------------
bool ui_button(Surf*s,Win*w,Rect r,const char*t,int style){
  bool h=rect_hit(r,w->mx,w->my),dn=h&&w->mb; static const u32 bg[]={C_CARD,C_FOX,C_TEAL,C_PAPER2,C_GOLD}; u32 c=bg[style]; if(h)c=style==0||style==3?mix(c,C_GOLD,60):shade(c,10); if(dn)c=shade(c,-12);
  g_rrect(s,r.x,r.y+1,r.w,r.h,7,0x30604020); g_rrect(s,r.x,r.y+(dn?1:0),r.w,r.h-1,7,c); if(style==0||style==3)g_rframe(s,r.x,r.y+(dn?1:0),r.w,r.h-1,7,C_PAPER3);
  g_textc(s,&f_bold,(Rect){r.x,r.y+(dn?1:0),r.w,r.h-1},style==1||style==2?C_CARD:C_INK,t); return h;
}

// ---- input routing -------------------------------------------------------
static Win *win_at(int x,int y){for(int i=nwin-1;i>=0;i--){Win*w=order[i];if(!w->minimized&&!w->closing&&rect_hit(outer(w),x,y))return w;}return NULL;}
static void send_mouse(Win*w,int type,int btn,int dz,bool dbl){ w->mx=mx-w->x-1;w->my=my-w->y-TH;w->mb=mbtn&1; Ev e={type,w->mx,w->my,btn,0,0,dz,dbl}; if(w->app->event)w->app->event(w,&e); }
static bool in_grip(Win*w){return (w->app->flags&A_RESIZE)&&!w->maximized&&mx>=w->x+w->w-14&&my>=w->y+w->h+TH-14;}
static void hover(void){
  static Win*last; Win*w=menu.open?NULL:win_at(mx,my); int dh=-1; if(!menu.open)for(int i=0;i<NDOCK;i++){Rect r=dock_icon(i);if(rect_hit((Rect){r.x-IGAP/2,r.y-8,r.w+IGAP,r.h+20},mx,my))dh=i;}
  if(dh!=dock_hot){dock_hot=dh;dock_anim=true;damage_dock();}
  if(dh>=0)w=NULL; if(menu.open){int h=menu_at(mx,my);if(h!=menu.hot){menu.hot=h;damage(menu.r);}}
  if(last&&last!=w&&last->used){ if(last->hotbtn){last->hotbtn=0;last->frame_dirty=true;} last->mx=last->my=-1;last->mb=0; Ev e={.type=EV_LEAVE,.x=-1,.y=-1}; if(last->app->event)last->app->event(last,&e); }
  last=w; if(!w)return; int hb=0; for(int b=0;b<3;b++){if(b==1&&!(w->app->flags&A_RESIZE))continue;if(rect_hit(btn_rect(w,b),mx-w->x,my-w->y))hb=b+1;}
  if(hb!=w->hotbtn){w->hotbtn=hb;w->frame_dirty=true;} if(my>=w->y+TH)send_mouse(w,EV_MOVE,0,0,false); else if(w->mx>=0){w->mx=w->my=-1;Ev e={.type=EV_LEAVE,.x=-1,.y=-1};if(w->app->event)w->app->event(w,&e);}
}
static void press(int btn){
  static u64 lt;static int lx,ly; u64 t=now_ms(); bool dbl=btn==1&&t-lt<420&&iabs(mx-lx)<6&&iabs(my-ly)<6; lt=dbl?0:t;lx=mx;ly=my; if(btn==1)snd_click();
  if(menu.open){int h=menu_at(mx,my);if(h>=0)menu_do(menu.it[h].id);else if(!rect_hit(menu.r,mx,my))menu_close();return;}
  if(my<BARH){ if(mx<130)fox_menu(); else if(mx>screen.w-210&&mx<screen.w-130)menu_do(M_SOUND); return; }
  if(dock_hot>=0&&btn==1){ const App*a=apps[dock_hot]; Win*t2=top_win(); if(t2&&t2->app==a&&!t2->animdir)minimize(t2); else{ Win*f=NULL;for(int i=0;i<nwin;i++)if(order[i]->app==a&&!order[i]->closing)f=order[i]; if(f)raise_win(f);else wm_open(a,NULL);} return; }
  if(rect_hit(dock_rect(),mx,my))return;
  Win*w=win_at(mx,my); if(!w){ if(btn==2){menu.n=0;menu_add("Next wallpaper",M_WALL);menu_add("Open Terminal",0);menu_add("Open Files",1);menu_add("",M_SEP);menu_add("About Reynard OS",M_ABOUT);menu_show(mx,my);} return; }
  raise_win(w); if(w->animdir)return; cap=w; drag0=(Rect){w->x,w->y,w->w,w->h};dragx=mx;dragy=my;
  if(btn==1&&in_grip(w)){drag=2;return;}
  if(my<w->y+TH){ drag=0; if(btn!=1)return; for(int b=0;b<3;b++){if(b==1&&!(w->app->flags&A_RESIZE))continue;if(rect_hit(btn_rect(w,b),mx-w->x,my-w->y)){cap=NULL;if(b==0)wm_close(w);else if(b==1)toggle_max(w);else minimize(w);return;}}
    if(dbl){cap=NULL;toggle_max(w);return;} if(!w->maximized)drag=1; return; }
  drag=3; send_mouse(w,EV_DOWN,btn,0,dbl);
}
static void on_mouse(MouseEv*e){
  int ox=mx,oy=my; if(e->abs){mx=e->ax*screen.w/65536;my=e->ay*screen.h/65536;}else{mx+=e->dx;my+=e->dy;} mx=CLAMP(mx,0,screen.w-1);my=CLAMP(my,0,screen.h-1);
  int old=mbtn; mbtn=e->btn;
  if(mx!=ox||my!=oy){ damage((Rect){ox-3,oy-3,26,32});damage((Rect){mx-3,my-3,26,32});
    if(cap&&drag==1){damage_win(cap);cap->x=drag0.x+mx-dragx;cap->y=CLAMP(drag0.y+my-dragy,BARH,screen.h-40);damage_win(cap);}
    else if(cap&&drag==2){int nw=CLAMP(drag0.w+mx-dragx,cap->app->minw,screen.w),nh=CLAMP(drag0.h+my-dragy,cap->app->minh,screen.h-BARH-TH);if(nw!=cap->w||nh!=cap->h){damage_win(cap);if(resize_surf(cap,nw,nh))send_resize(cap);damage_win(cap);}}
    else if(cap&&drag==3)send_mouse(cap,EV_MOVE,old,0,false); else hover(); }
  for(int b=0;b<3;b++){int m=1<<b;if((mbtn&m)&&!(old&m))press(b+1);else if(!(mbtn&m)&&(old&m)&&cap){Win*w=cap;if(drag==3)send_mouse(w,EV_UP,b+1,0,false);if(!mbtn){cap=NULL;drag=0;hover();}}}
  if(e->dz){Win*w=win_at(mx,my);if(w&&my>=w->y+TH)send_mouse(w,EV_WHEEL,0,e->dz,false);}
}
static void on_key(KeyEv*k){
  Win*w=top_win(); if(!k->down){if(w&&w->app->event){Ev e={.type=EV_KEYUP,.key=k->key,.mods=k->mods};w->app->event(w,&e);}return;}
  if(k->key==K_WIN){if(menu.open)menu_close();else fox_menu();return;}
  if(menu.open){ if(k->key==27)menu_close(); else if(k->key==K_DOWN||k->key==K_UP){int d=k->key==K_DOWN?1:-1,h=menu.hot;do h=(h+d+menu.n)%menu.n;while(menu.it[h].id==M_SEP);menu.hot=h;damage(menu.r);} else if(k->key=='\n'&&menu.hot>=0)menu_do(menu.it[menu.hot].id); return; }
  if((k->mods&MOD_ALT)&&k->key=='\t'){for(int i=0;i<nwin;i++)if(!order[i]->closing&&order[i]!=w){raise_win(order[i]);break;}return;}
  if((k->mods&MOD_ALT)&&k->key==K_F4){if(w)wm_close(w);return;}
  if(k->key>=K_F1&&k->key<=K_F12){int i=k->key-K_F1;if(i<NDOCK){snd_click();Win*f=NULL;for(int j=0;j<nwin;j++)if(order[j]->app==apps[i]&&!order[j]->closing)f=order[j];if(f&&!(k->mods&MOD_SHIFT))raise_win(f);else wm_open(apps[i],NULL);}else wm_open(&app_about,NULL);return;}
  if(w&&w->app->event){Ev e={.type=EV_KEY,.key=k->key,.mods=k->mods};w->app->event(w,&e);}
}

// ---- start-up and main loop ----------------------------------------------
static void cursor_art(Surf*s){ float o[]={2,2,2,21,6.8f,16.8f,10,24,13.6f,22.4f,10.5f,15.4f,16.6f,15};g_poly(s,o,7,C_PAPER);float i[]={3.6f,5.6f,3.6f,17.4f,7.4f,14,10.8f,21.6f,11.6f,21.2f,8.3f,13.8f,12.8f,13.4f};g_poly(s,i,7,C_INK);
  for(int k=0;k<7;k++){int n=(k+1)%7;g_line(s,o[k*2],o[k*2+1],o[n*2],o[n*2+1],1.2f,C_PAPER);} }
void wm_init(void){
  lfb=(Surf){(u32*)(u64)boot.fb,(int)boot.w,(int)boot.h,(int)boot.pitch/4,0,0,(int)boot.w,(int)boot.h}; surf_new(&screen,lfb.w,lfb.h);surf_new(&wall,lfb.w,lfb.h);surf_new(&desk,lfb.w,lfb.h); mx=lfb.w/2;my=lfb.h/2;
  rtc_read(&now_dt); art_wallpaper(&wall,0); bake_desk();
  Surf a,b; surf_new(&a,24,30);surf_new(&b,24,30);surf_new(&cur_s,24,30);g_clear(&a,0xFF000000u);g_clear(&b,0xFFFFFFFFu);cursor_art(&a);cursor_art(&b);surf_alpha_from(&cur_s,&a,&b);surf_free(&a);surf_free(&b);
  for(int i=0;i<app_count;i++){ Surf t,m; surf_new(&t,48,48);surf_new(&m,48,48);surf_new(&icons[i],48,48);g_clear(&t,C_TEAL);apps[i]->icon(&t);g_clear(&m,0xFF000000u);g_rrect(&m,1,1,46,46,12,0xFFFFFFFFu);for(int k=0;k<48*48;k++)icons[i].px[k]=(t.px[k]&0xFFFFFF)|(m.px[k]&255)<<24;surf_free(&t);surf_free(&m); }
}
static void do_quit(void){
  Win*w; while((w=nwin?order[nwin-1]:NULL))destroy(w); snd_stop_all(); if(sb16_ok){snd_note(I_BELL,74,150,400,0,0);snd_note(I_BELL,69,150,400,150,0);snd_note(I_BELL,62,160,900,300,0);}
  for(int i=0;i<12;i++){for(int k=0;k<screen.w*screen.h;k++){u32 c=screen.px[k];screen.px[k]=0xFF000000u|((c>>1&0x7F7F7F)+(c>>2&0x3F3F3F));}if(i==11)g_clear(&screen,C_NIGHT);for(int y=0;y<screen.h;y++)copy32(lfb.px+y*lfb.stride,screen.px+y*screen.stride,screen.w);sleep_us(16000);}
  int cx=screen.w/2,cy=screen.h/2;art_fox_head(&screen,(float)cx-50,(float)cy-100,100,99);g_textc(&screen,&f_head,(Rect){0,cy+24,screen.w,20},C_PAPER,quitting==1?"Back in a moment":"Sleep well");for(int y=0;y<screen.h;y++)copy32(lfb.px+y*lfb.stride,screen.px+y*screen.stride,screen.w);
  sleep_us(1100000); if(quitting==1)reboot();else poweroff();
}
void wm_shutdown(bool r){quitting=r?1:2;}
static void stats(u64 t){
  static u64 last,idle,lf; if(t-last<500000)return; u64 f=irq_save(); u64 it=threads[0].cpu_tsc; irq_restore(f);
  if(last){float v=1-(float)(it-idle)/((float)(t-last)*(float)tsc_khz/1000);cpu_load=CLAMP(v,0.f,1.f);wm_fps=(u32)((wm_frames-lf)*1000000/(t-last));} last=t;idle=it;lf=wm_frames;
  int m=now_dt.min;rtc_read(&now_dt);if(now_dt.min!=m){bake_desk();damage((Rect){40,70,460,130});} damage((Rect){screen.w-330,0,330,BARH});
}
void wm_main(void*arg){
  (void)arg; full_damage(); // cross-fade from the splash
  { Rect all={0,0,screen.w,screen.h}; Surf keep=lfb,tmp; if(surf_new(&tmp,lfb.w,lfb.h)){ g_clear(&tmp,C_NIGHT); lfb=tmp; mx=my=-100; compose(all); lfb=keep; mx=screen.w/2;my=screen.h/2;
      for(int i=1;i<=6;i++){for(int y=0;y<lfb.h;y++){u32*d=lfb.px+y*lfb.stride;const u32*s=tmp.px+y*tmp.stride;u32 a=(u32)(255/(7-i));for(int x=0;x<lfb.w;x++)d[x]=mix(d[x],s[x],a);}sleep_us(10000);} surf_free(&tmp);} }
  full_damage(); klog("desktop: ready"); wm_open_name("terminal","welcome");
  u64 prev=now_us(),next=prev;
  for(;;){
    MouseEv m;KeyEv k; while(mouse_poll(&m))on_mouse(&m); while(key_poll(&k))on_key(&k); if(quitting)do_quit();
    u64 t=now_us(); float dt=(float)(t-prev)/1e6f; prev=t; dt=MIN(dt,.1f); stats(t); if(toast_until&&t>toast_until){toast_until=0;damage((Rect){screen.w-420,BARH,420,64});}
    if(dock_anim){dock_anim=false;for(int i=0;i<NDOCK;i++){float g=i==dock_hot?9:(dock_hot>=0&&iabs(i-dock_hot)==1?3:0),d=g-lift[i];if(fabs_(d)>.3f){lift[i]+=d*MIN(1.f,dt*18);dock_anim=true;}else lift[i]=g;}damage_dock();}
    for(int i=0;i<nwin;i++){ Win*w=order[i];
      if(w->animdir){ damage(shadowed(anim_rect(w))); bool up=w->animdir==1||w->animdir==3; w->anim+=(up?dt:-dt)*(w->animdir>=2?5.f:7.f); if(up&&w->anim>=1){w->animdir=0;damage_win(w);}else if(!up&&w->anim<=0){bool mn=w->animdir==2;w->animdir=0;if(mn){w->minimized=true;frames_dirty();}else{destroy(w);i--;continue;}}else damage(shadowed(anim_rect(w))); }
      if(w->app->tick&&!w->closing)w->app->tick(w,dt);
      if(w->minimized)continue;
      if(w->dirty){w->dirty=false;Rect r=w->drect;g_clip(&w->view,r.x,r.y,r.w,r.h);w->app->draw(w,&w->view);g_noclip(&w->view);damage((Rect){w->x+1+r.x,w->y+TH+r.y,r.w,r.h});}
      if(w->frame_dirty){draw_frame(w);damage_win(w);}
    }
    if(ndmg){Rect r[24];int n=ndmg;memcpy(r,dmg,sizeof r);ndmg=0;for(int i=0;i<n;i++)compose(r[i]);wm_frames++;}
    next+=16667; t=now_us(); if(next>t)sleep_us(next-t);else next=t;
  }
}
