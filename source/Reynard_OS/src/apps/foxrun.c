// Reynard OS - Fox Run: a side-scrolling runner with parallax scenery.
#include "kernel.h"
enum { GW=680,GH=360,GY=300 };
enum { O_LOG,O_ROCK,O_CROW,O_GRAPES };
typedef struct { float x,y; int kind; bool on; float ph; } Ob;
typedef struct { Surf bg,l1,l2; Ob o[16]; float y,vy,ph,dist,speed,next,t,dead; int jumps,state,grapes,hi; bool newhi; struct{float x,y,vx,vy,l;}p[24]; int np; } Run; // state 0 title, 1 running, 2 tumbled

static void layer(Surf*s,int h,float base,float a1,float a2,u32 c,bool pines){ // seamless tile with alpha
  Surf t,k; surf_new(s,GW,h);surf_new(&t,GW,h);surf_new(&k,GW,h); static float rg[GW];
  for(int q=0;q<2;q++){ Surf*d=q?&k:&t; g_clear(d,q?0xFFFFFFFFu:0xFF000000u); u32 sv=99;
    for(int x=0;x<GW;x++){double u=x*2*PI/GW;rg[x]=base-a1*(float)k_sin(u*2+1)-a2*(float)k_sin(u*5+2)-a2*.4f*(float)k_sin(u*11);g_fill(d,x,(int)rg[x],1,h,c);}
    if(pines)for(int i=0;i<26;i++){ sv=sv*1664525+1013904223;int x=(int)((sv>>8)%GW);sv=sv*1664525+1013904223;float ph=34+(float)(sv>>10&31);u32 pc=shade(c,-12+(int)(sv>>20&7));
      for(int o=-GW;o<=GW;o+=GW)if(x+o>-30&&x+o<GW+30)art_pine(d,(float)(x+o),rg[x]+4,ph,pc); } }
  surf_alpha_from(s,&t,&k);surf_free(&t);surf_free(&k);
}
static void restart(Run*r){memset(r->o,0,sizeof r->o);r->y=0;r->vy=0;r->dist=0;r->speed=285;r->next=420;r->grapes=0;r->jumps=0;r->state=1;r->dead=0;r->newhi=false;r->np=0;r->t=0;}
static void rn_open(Win*w,const char*a){
  (void)a;if(w->data)return;Run*r=w->data=kzalloc(sizeof*r);
  surf_new(&r->bg,GW,GH);g_vgrad(&r->bg,0,0,GW,170,0xFF3C6E73u,0xFFE4A97Au);g_vgrad(&r->bg,0,170,GW,GH-170,0xFFE4A97Au,0xFFF6D7A4u);for(int i=4;i>0;i--)g_circle(&r->bg,500,150,44+(float)i*18,with_alpha(0xFFF6C48Au,36));g_circle(&r->bg,500,150,44,0xFFFBE6C0u);
  layer(&r->l1,190,80,26,14,0xFFB07A63u,false);layer(&r->l2,160,92,12,9,0xFF4F6E66u,true); restart(r);r->state=0;
  u32 n;char*h=fs_read("foxrun.hi",&n);if(h){r->hi=atoi_(h);kfree(h);}
}
static void rn_close(Win*w){Run*r=w->data;surf_free(&r->bg);surf_free(&r->l1);surf_free(&r->l2);}
static int score(Run*r){return (int)(r->dist/12)+r->grapes*25;}
static void puff(Run*r,float x,float y,int n){for(int i=0;i<n;i++){int k=r->np++%24;r->p[k].x=x;r->p[k].y=y;r->p[k].vx=(float)rnd_range(-110,20);r->p[k].vy=(float)rnd_range(-120,-10);r->p[k].l=.5f;}}
static void jump(Run*r){ if(r->jumps>=2)return; bool d=r->jumps==1; r->vy=d?-520:-640;r->jumps++;puff(r,130,GY-2-r->y,6);snd_note(I_CHIP,d?79:72,130,50,0,-20);snd_note(I_CHIP,d?84:77,130,60,45,-20); }
static void rn_event(Win*w,Ev*e){ Run*r=w->data; bool go=(e->type==EV_KEY&&(e->key==' '||e->key==K_UP||e->key=='\n'||e->key=='w'))||e->type==EV_DOWN; if(!go)return; if(r->state==1)jump(r);else if(r->state==0||r->dead>.6f)restart(r); }
static void tumble(Run*r){
  r->state=2;r->dead=0;snd_note(I_PLUCK,52,220,200,0,0);snd_note(I_PLUCK,47,220,300,130,0);snd_note(I_NOISE,60,200,80,0,0);
  int s=score(r);if(s>r->hi){r->hi=s;r->newhi=true;char b[16];snprintf_(b,16,"%d\n",s);fs_write("foxrun.hi",b,(u32)strlen(b));}
}
static void spawn(Run*r){
  for(int i=0;i<12;i++)if(!r->o[i].on){int k=rnd_range(0,r->dist>2600?2:1);r->o[i]=(Ob){GW+40,k==O_CROW?(rnd()&1?34.f:78.f):0,k,true,0};break;}
  if(rnd()%3)for(int i=12;i<16;i++)if(!r->o[i].on){r->o[i]=(Ob){GW+40+(float)rnd_range(-10,220),(float)rnd_range(44,128),O_GRAPES,true,(float)i};break;}
  r->next=(float)rnd_range(330,620)*(.75f+r->speed/1100);
}
static void rn_tick(Win*w,float dt){
  Run*r=w->data; if(w->minimized||!wm_focused(w))return; r->t+=dt; r->ph+=dt*(r->state==0?9:r->speed*.045f);
  for(int i=0;i<24;i++)if(r->p[i].l>0){r->p[i].l-=dt;r->p[i].x+=r->p[i].vx*dt;r->p[i].y+=r->p[i].vy*dt;r->p[i].vy+=300*dt;}
  if(r->state==0)r->dist+=120*dt; else if(r->state==2)r->dead+=dt;
  else { r->speed=MIN(r->speed+dt*5.5f,600.f);float m=r->speed*dt;r->dist+=m; bool hold=key_state[0x39]||key_state[0xC8]||(w->mb&1);
    r->vy+=(r->vy<0&&hold?1350.f:2100.f)*dt;r->y-=r->vy*dt; if(r->y<=0){if(r->jumps&&r->vy>0)puff(r,128,GY-2,4);r->y=0;r->vy=0;r->jumps=0;}
    r->next-=m;if(r->next<=0)spawn(r); float fx0=112,fx1=160,fy0=r->y+4,fy1=r->y+36;
    static const s8 bx[4][4]={{-24,20,0,19},{-17,14,0,25},{-15,12,-6,9},{-18,20,-16,20}}; // x0 x1 y0 y1
    for(int i=0;i<16&&r->state==1;i++){ Ob*o=&r->o[i];if(!o->on)continue;o->x-=m*(o->kind==O_CROW?1.22f:1);o->ph+=dt;if(o->x<-60){o->on=false;continue;}
      const s8*b=bx[o->kind]; if(o->x+b[1]<fx0||o->x+b[0]>fx1||o->y+b[3]<fy0||o->y+b[2]>fy1)continue;
      if(o->kind==O_GRAPES){o->on=false;r->grapes++;snd_note(I_BELL,79,170,150,0,40);snd_note(I_BELL,86,170,250,70,40);}else tumble(r); } }
  wm_dirty(w);
}
static void scroll(Surf*s,Surf*l,float off,int y){int o=(int)off%GW;g_blita(s,-o,y,l,255);if(o)g_blita(s,GW-o,y,l,255);}
static void draw_ob(Surf*s,Run*r,Ob*o){
  float x=o->x,y=GY-o->y;
  if(o->kind==O_LOG){g_ellipse(s,x,y+1,30,4,0x40202010);g_line(s,x-17,y-9,x+17,y-9,19,0xFF7B5232u);g_line(s,x-16,y-13,x+16,y-13,3,0xFF96683Fu);g_ellipse(s,x+19,y-9,6.5f,9.5f,0xFFD9B083u);g_ellipse(s,x+19,y-9,3.6f,5.6f,0xFFB98A55u);}
  else if(o->kind==O_ROCK){g_ellipse(s,x,y+1,26,4,0x40202010);g_poly(s,(float[]){x-22,y,x-16,y-18,x-3,y-28,x+11,y-22,x+20,y},5,0xFF7E8783u);g_poly(s,(float[]){x-16,y-18,x-3,y-28,x+1,y-12,x-9,y-7},4,0xFF9EA6A0u);g_poly(s,(float[]){x+1,y-12,x+11,y-22,x+20,y,x+3,y},4,0xFF646D6Au);}
  else if(o->kind==O_CROW){float f=(float)k_sin(o->ph*13)*13;g_poly(s,(float[]){x-20,y-4,x-6,y-9,x+12,y-5,x+20,y-9,x+16,y,x-6,y+4},6,C_INK);g_poly(s,(float[]){x-6,y-5,x+9,y-5,x+6,y-10-f},3,0xFF34454Bu);g_poly(s,(float[]){x-20,y-5,x-28,y-2,x-19,y-1},3,C_GOLD);g_circle(s,x-15,y-5,1.3f,C_PAPER);}
  else art_grapes(s,x-8,y-8+3*(float)k_sin(r->t*4+o->ph),1.25f);
}
static void rn_draw(Win*w,Surf*s){
  Run*r=w->data;(void)w; g_blit(s,0,0,&r->bg);scroll(s,&r->l1,r->dist*.12f,140);scroll(s,&r->l2,r->dist*.35f,168); g_vgrad(s,0,GY-6,GW,GH-GY+6,0xFF7F8F4Cu,0xFF4C5A33u);g_fill(s,0,GY-6,GW,2,0xFFA9B568u);
  int gs=(int)r->dist%40;for(int x=-gs;x<GW+40;x+=40){float q=(float)x;g_line(s,q,GY-5,q-3,GY-11,1.6f,0xFF6A7B3Cu);g_line(s,q+3,GY-5,q+5,GY-12,1.6f,0xFF7F8F4Cu);g_ellipse(s,q+20,GY+26,9,2,0xFF5E6D3Bu);g_ellipse(s,q+2,GY+44,6,1.6f,0xFF43502Du);}
  for(int i=0;i<16;i++)if(r->o[i].on)draw_ob(s,r,&r->o[i]);
  for(int i=0;i<24;i++)if(r->p[i].l>0)g_circle(s,r->p[i].x,r->p[i].y,6*r->p[i].l,0x90F2E2C0u);
  float sh=1-MIN(r->y/160,.7f);g_ellipse(s,134,GY+1,30*sh,4*sh,0x50202010);art_fox_run(s,108,GY-28-r->y,1.05f,r->ph,r->state==2?2:r->y>0?1:0);
  char b[64]; if(r->state){snprintf_(b,64,"%05d",score(r));g_text(s,&f_big,GW-150,18,C_NIGHT,b);art_grapes(s,GW-146,72,.8f);snprintf_(b,64,"%d",r->grapes);g_text(s,&f_bold,GW-120,72,C_NIGHT,b);}
  snprintf_(b,64,"Best %05d",r->hi);g_text(s,&f_bold,18,20,C_PAPER,b);
  if(r->state!=1){ g_rrect(s,GW/2-180,66,360,118,14,with_alpha(C_NIGHT,228));g_textc(s,&f_big,(Rect){0,82,GW,34},C_PAPER,r->state==0?"Fox Run":r->newhi?"New best run":"Out-foxed");
    g_textc(s,&f_ui,(Rect){0,124,GW,16},0xFFB9C6C0u,r->state==0?"Leap the logs, rocks and crows. Grab the grapes.":"Press jump twice to reach higher");g_textc(s,&f_bold,(Rect){0,150,GW,16},C_FOX,"Press Space or click to run"); }
}
static void rn_icon(Surf*s){g_vgrad(s,0,0,48,36,0xFF3C6E73u,0xFFF0B27Cu);g_fill(s,0,36,48,12,0xFF6E8B3Du);g_circle(s,36,13,5,0xFFFBE6C0u);art_fox_run(s,13,19,.6f,.8f,1);}
const App app_foxrun={"foxrun","Fox Run",GW,GH,0,0,0,rn_open,rn_close,rn_event,rn_draw,rn_tick,rn_icon};
