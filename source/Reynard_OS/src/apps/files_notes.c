// Reynard OS - Files browser and Notes editor.
#include "kernel.h"
typedef struct { int sel,scroll; u32 gen; int map[FS_MAXFILES],n; bool confirm; } Files;
static void scan(Files*f){f->n=0;for(int i=0;i<FS_MAXFILES;i++)if(fs_dir[i].flags&1){int k=f->n++;while(k&&strcmp(fs_dir[f->map[k-1]].name,fs_dir[i].name)>0){f->map[k]=f->map[k-1];k--;}f->map[k]=i;}f->gen=fs_generation;f->sel=f->n?CLAMP(f->sel,0,f->n-1):-1;}
static void f_open(Win*w,const char*a){(void)a;if(w->data)return;w->data=kzalloc(sizeof(Files));scan(w->data);}
enum { RH=34,TOP=46,FOOT=34 };
static void f_act(Win*w,int b){ Files*f=w->data; char n[40]; if(b==2){for(int i=1;i<100;i++){snprintf_(n,40,"note-%d.txt",i);if(!fs_find(n)){fs_write(n,"",0);wm_open_file(n);break;}}} if(f->sel<0)return; strlcpy(n,fs_dir[f->map[f->sel]].name,40);
  if(b==0)wm_open_file(n); else if(b==1){if(!f->confirm){f->confirm=true;}else{f->confirm=false;if(fs_delete(n))wm_toast("File deleted");}} wm_dirty(w); }
static Rect fb(Win*w,int i){(void)w;return (Rect){12+i*104,9,96,28};}
static void f_event(Win*w,Ev*e){ Files*f=w->data; int vis=(w->h-TOP-FOOT)/RH;
  if(e->type==EV_DOWN){ for(int i=0;i<3;i++)if(rect_hit(fb(w,i),e->x,e->y)){f_act(w,i);return;} f->confirm=false; int r=(e->y-TOP)/RH+f->scroll; if(e->y>=TOP&&e->y<w->h-FOOT&&r<f->n){f->sel=r;if(e->dbl)f_act(w,0);} }
  else if(e->type==EV_WHEEL)f->scroll=CLAMP(f->scroll+(e->dz>0?1:-1),0,MAX(0,f->n-vis));
  else if(e->type==EV_KEY){ if(e->key==K_DOWN&&f->sel<f->n-1)f->sel++;else if(e->key==K_UP&&f->sel>0)f->sel--;else if(e->key=='\n')f_act(w,0);else if(e->key==K_DEL)f_act(w,1); if(e->key!=K_DEL)f->confirm=false; if(f->sel<f->scroll)f->scroll=MAX(f->sel,0); if(f->sel>=f->scroll+vis)f->scroll=f->sel-vis+1; }
  wm_dirty(w); }
static void f_tick(Win*w,float dt){(void)dt;Files*f=w->data;if(f->gen!=fs_generation){scan(f);wm_dirty(w);}}
static void f_draw(Win*w,Surf*s){ Files*f=w->data; g_clear(s,C_PAPER); g_fill(s,0,0,s->w,TOP-1,C_PAPER2);g_fill(s,0,TOP-1,s->w,1,C_PAPER3); ui_button(s,w,fb(w,0),"Open",1);ui_button(s,w,fb(w,1),f->confirm?"Really?":"Delete",0);ui_button(s,w,fb(w,2),"New note",0);
  for(int i=0;i*RH<s->h-TOP-FOOT;i++){ int k=i+f->scroll;if(k>=f->n)break; FsEntry*e=&fs_dir[f->map[k]]; int y=TOP+i*RH; bool sel=k==f->sel; if(sel)g_rrect(s,6,y+2,s->w-12,RH-4,7,C_TEAL); u32 c=sel?C_CARD:C_INK,c2=sel?0xFFBFD4D0u:C_INK2;
    bool pic=str_ends(e->name,".pic"),song=str_ends(e->name,".song"); g_rrect(s,16,y+6,18,22,3,pic?C_MOSS:song?C_PLUM:C_CARD);g_rframe(s,16,y+6,18,22,3,sel?C_TEALD:C_PAPER3); if(song){g_circle(s,23,(float)y+22,2.6f,C_PAPER);g_line(s,25.2f,(float)y+22,25.2f,(float)y+12,1.2f,C_PAPER);}else if(pic)g_poly(s,(float[]){18,(float)y+25,24,(float)y+15,32,(float)y+25},3,C_PAPER);else for(int q=0;q<3;q++)g_fill(s,20,y+12+q*4,q==2?6:10,1,C_INK2);
    g_text(s,&f_bold,46,y+12,c,e->name); char b[48]; if(e->size<1024)snprintf_(b,48,"%u bytes",e->size);else snprintf_(b,48,"%u KB",(e->size+1023)/1024); g_text(s,&f_ui,s->w-230,y+12,c2,b); snprintf_(b,48,"%d %.3s %02d:%02d",(int)(e->mtime>>11&31),mon_name[CLAMP((int)(e->mtime>>16&15),1,12)-1],(int)(e->mtime>>6&31),(int)(e->mtime&63));g_text(s,&f_ui,s->w-120,y+12,c2,b); }
  g_fill(s,0,s->h-FOOT,s->w,FOOT,C_PAPER2);g_fill(s,0,s->h-FOOT,s->w,1,C_PAPER3); u32 u,t;fs_usage(&u,&t);char b[96];snprintf_(b,96,"%d files, %u KB of %u KB used%s",f->n,u,t,fs_persistent?"":" (not saved to disk)");g_text(s,&f_ui,14,s->h-FOOT+12,C_INK2,b); int bw=120;g_rrect(s,s->w-bw-14,s->h-FOOT+14,bw,7,3,C_PAPER3);g_rrect(s,s->w-bw-14,s->h-FOOT+14,MAX(7,(int)((u64)bw*u/t)),7,3,C_FOX); }
static void f_icon(Surf*s){g_vgrad(s,0,0,48,48,0xFFEBC070u,0xFFD99A3Cu);g_rrect(s,9,13,16,10,3,0xFFB56F22u);g_rrect(s,9,16,30,20,3,0xFFB56F22u);g_rrect(s,13,12,22,14,2,C_CARD);g_rrect(s,9,20,30,17,3,C_PAPER);}
const App app_files={"files","Files",540,400,440,220,A_RESIZE,f_open,NULL,f_event,f_draw,f_tick,f_icon};

// ---- Notes ---------------------------------------------------------------
typedef struct { char*b; int n,cap,cur,top,left,goal; char name[40]; bool mod,naming,fresh; float blink; bool on; } Notes;
enum { NT=44,NLH=19,GUT=44 };
static void n_load(Win*w,Notes*t,const char*n){ u32 l=0;char*d=fs_read(n,&l); if(l>120000)l=120000; t->n=0;if(d){for(u32 i=0;i<l;i++)if(d[i]!='\r')t->b[t->n++]=d[i];kfree(d);} t->b[t->n]=0;t->cur=t->top=t->left=0;t->mod=false;strlcpy(t->name,n,40);char b[64];snprintf_(b,64,"Notes: %s",t->name);wm_title(w,b);wm_dirty(w); }
static void n_open(Win*w,const char*a){ Notes*t=w->data; if(!t){t=w->data=kzalloc(sizeof(Notes));t->cap=131072;t->b=kzalloc((size_t)t->cap);strlcpy(t->name,"untitled.txt",40);} if(a)n_load(w,t,a); }
static void n_close(Win*w){Notes*t=w->data;kfree(t->b);}
static int bol(Notes*t,int p){while(p&&t->b[p-1]!='\n')p--;return p;} static int eol(Notes*t,int p){while(p<t->n&&t->b[p]!='\n')p++;return p;}
static int line_of(Notes*t,int p){int l=0;for(int i=0;i<p;i++)l+=t->b[i]=='\n';return l;}
static void n_save(Win*w,Notes*t){ if(fs_write(t->name,t->b,(u32)t->n)){t->mod=false;t->naming=false;char b[64];snprintf_(b,64,"Notes: %s",t->name);wm_title(w,b);snprintf_(b,64,"Saved %s",t->name);wm_toast(b);}else{wm_toast("Could not save this note");snd_error();} }
static void follow(Win*w,Notes*t){int l=line_of(t,t->cur),c=t->cur-bol(t,t->cur),v=(w->h-NT-12)/NLH,h=(w->w-GUT-20)/9;if(l<t->top)t->top=l;if(l>=t->top+v)t->top=l-v+1;if(c<t->left)t->left=c;if(c>=t->left+h)t->left=c-h+1;}
static Rect nb(Win*w,int i){return i==0?(Rect){w->w-84,8,72,27}:i==1?(Rect){w->w-162,8,72,27}:(Rect){12,8,MIN(260,w->w-190),27};}
static void n_event(Win*w,Ev*e){ Notes*t=w->data; int k=e->key;
  if(e->type==EV_DOWN||(e->type==EV_MOVE&&e->btn&&e->y>NT)){ if(e->type==EV_DOWN){ if(rect_hit(nb(w,0),e->x,e->y)){n_save(w,t);wm_dirty(w);return;} if(rect_hit(nb(w,1),e->x,e->y)){t->n=t->cur=t->top=0;t->b[0]=0;for(int i=1;i<100;i++){snprintf_(t->name,40,"note-%d.txt",i);if(!fs_find(t->name))break;}t->mod=false;wm_title(w,"Notes: new note");wm_dirty(w);return;} t->naming=rect_hit(nb(w,2),e->x,e->y); }
    if(e->y>NT){int l=MAX(0,(e->y-NT-6)/NLH+t->top),c=MAX(0,(e->x-GUT-8+4)/9)+t->left,p=0;while(l&&p<t->n){p=eol(t,p);if(p<t->n)p++;l--;}t->cur=MIN(p+c,eol(t,p));t->goal=t->cur-bol(t,t->cur);} wm_dirty(w);return; }
  if(e->type==EV_WHEEL){t->top=CLAMP(t->top+e->dz*3,0,MAX(0,line_of(t,t->n)-2));wm_dirty(w);return;} if(e->type==EV_MOVE||e->type==EV_LEAVE){wm_dirty_rect(w,0,0,w->w,NT);return;} if(e->type!=EV_KEY)return; t->on=true;t->blink=0;
  if((e->mods&MOD_CTRL)&&(k|32)=='s'){n_save(w,t);wm_dirty(w);return;}
  if(t->naming){int l=strlen(t->name);if(k=='\b'&&l)t->name[l-1]=0;else if(k=='\n'||k==27||k=='\t')t->naming=false;else if(k>32&&k<127&&l<38){t->name[l]=(char)k;t->name[l+1]=0;t->mod=true;}wm_dirty(w);return;}
  bool vert=false; if(k==K_LEFT)t->cur=MAX(0,t->cur-1);else if(k==K_RIGHT)t->cur=MIN(t->n,t->cur+1);else if(k==K_HOME)t->cur=bol(t,t->cur);else if(k==K_END)t->cur=eol(t,t->cur);
  else if(k==K_UP||k==K_DOWN||k==K_PGUP||k==K_PGDN){vert=true;int c=(k==K_PGUP||k==K_PGDN)?(w->h-NT)/NLH-1:1;while(c--){int b=bol(t,t->cur);if(k==K_UP||k==K_PGUP){if(!b)break;int p=bol(t,b-1);t->cur=MIN(p+t->goal,b-1);}else{int q=eol(t,t->cur);if(q>=t->n)break;t->cur=MIN(q+1+t->goal,eol(t,q+1));}}}
  else if(k=='\b'){if(t->cur){memmove(t->b+t->cur-1,t->b+t->cur,(size_t)(t->n-t->cur+1));t->cur--;t->n--;t->mod=true;}} else if(k==K_DEL){if(t->cur<t->n){memmove(t->b+t->cur,t->b+t->cur+1,(size_t)(t->n-t->cur));t->n--;t->mod=true;}}
  else if((k=='\n'||k=='\t'||(k>=32&&k<127))&&!(e->mods&(MOD_CTRL|MOD_ALT))){int c=k=='\t'?2:1;while(c--&&t->n<t->cap-2){memmove(t->b+t->cur+1,t->b+t->cur,(size_t)(t->n-t->cur+1));t->b[t->cur++]=k=='\t'?' ':(char)k;t->n++;t->mod=true;}} else return;
  if(!vert)t->goal=t->cur-bol(t,t->cur); follow(w,t);wm_dirty(w); }
static void n_tick(Win*w,float dt){Notes*t=w->data;t->blink+=dt;if(t->blink>.55f){t->blink=0;t->on=!t->on;wm_dirty(w);}}
static void n_draw(Win*w,Surf*s){ Notes*t=w->data; g_clear(s,C_CARD); g_fill(s,0,NT,GUT-4,s->h-NT,C_PAPER); g_fill(s,GUT-4,NT,1,s->h-NT,C_PAPER2);
  int y=NT+6,p=0,l=0;while(l<t->top&&p<t->n){p=eol(t,p);if(p<t->n)p++;l++;} bool foc=wm_focused(w); int h=(s->w-GUT-12)/9+1;
  for(;y<s->h&&l>=t->top;l++){ int q=eol(t,p); char b[8];snprintf_(b,8,"%3d",l+1);g_text(s,&f_small,12,y+5,0xFFB3A78Fu,b); bool here=t->cur>=p&&t->cur<=q; if(here)g_fill(s,GUT-3,y-1,s->w,NLH,0xFFF8EFDDu); for(int i=p+t->left;i<q&&i<p+t->left+h;i++)g_char(s,&f_mono,GUT+8+(i-p-t->left)*9,y+4,l==0?C_FOXD:C_INK,t->b[i]); if(here&&t->on&&foc&&!t->naming)g_fill(s,GUT+7+(t->cur-p-t->left)*9,y,2,NLH-2,C_FOX); y+=NLH; if(q>=t->n)break; p=q+1; }
  g_fill(s,0,0,s->w,NT,C_PAPER2);g_fill(s,0,NT-1,s->w,1,C_PAPER3); Rect r=nb(w,2);g_rrect(s,r.x,r.y,r.w,r.h,7,t->naming?C_CARD:C_PAPER);g_rframe(s,r.x,r.y,r.w,r.h,7,t->naming?C_FOX:C_PAPER3);int x=g_text(s,&f_bold,r.x+10,r.y+9,C_INK,t->name);if(t->naming&&t->on)g_fill(s,x+1,r.y+6,2,15,C_FOX);if(t->mod)g_circle(s,(float)r.x+(float)r.w-13,(float)r.y+13.5f,3.5f,C_FOX); ui_button(s,w,nb(w,0),"Save",1);ui_button(s,w,nb(w,1),"New",0); }
static void n_icon(Surf*s){g_vgrad(s,0,0,48,48,0xFFD6745Au,0xFFA9452Fu);g_rrect(s,12,9,24,30,3,C_CARD);for(int i=0;i<4;i++)g_line(s,17,17+(float)i*5,i==3?25:31,17+(float)i*5,1.6f,0xFFB9AF9Bu);g_line(s,24,34,36,20,4,C_GOLD);g_line(s,23,35.5f,24.5f,33.5f,2,C_INK);}
const App app_notes={"notes","Notes",600,430,380,200,A_RESIZE,n_open,n_close,n_event,n_draw,n_tick,n_icon};
