// Reynard OS - Hedge Maze: a textured raycaster with procedural mazes and art.
#include "kernel.h"
enum { RW=320,RH=200,MM=33,TX=64 };
typedef struct { float x,y; bool got; int kind; } Spr; // kind 0 grapes, 1 lantern (exit)
typedef struct { u8 m[MM][MM],seen[MM][MM]; int n,level,got,need; float x,y,a,bob; Spr s[16]; int ns; u32 tex[2][TX*TX],flo[TX*TX],sky[256*100]; Surf spr[2]; u32*fb; float zb[RW]; int state,lx; float t,msg; } Maze;
static u32 noisec(u32 a,u32 b,int amt){return mix(a,b,(u32)rnd_range(0,amt));}
static void textures(Maze*g){
  for(int y=0;y<TX;y++)for(int x=0;x<TX;x++){ int i=y*TX+x; g->tex[0][i]=noisec(0xFF23432Bu,0xFF3E6B38u,255);
    int row=y/16,bx=(x+(row&1)*16)%32; bool mort=y%16<2||bx<2; g->tex[1][i]=mort?noisec(0xFF39403Fu,0xFF4A5250u,255):noisec(row%2?0xFF7F8580u:0xFF8E8F84u,0xFF6A716Eu,200);
    g->flo[i]=noisec(0xFF7A6A4Bu,0xFF5F6840u,255); }
  for(int k=0;k<420;k++){ int x=rnd_range(0,63),y=rnd_range(0,63); u32 c=noisec(0xFF4E8A44u,0xFF8DB25Bu,255); if(k%40==0)c=0xFFE9C7D0u; // leaves and a few blossoms
    for(int d=0;d<4;d++)g->tex[0][((y+(d>>1))&63)*TX+((x+(d&1))&63)]=d==3?shade(c,-25):c; }
  for(int x=0;x<TX*3;x++)g->tex[0][x]=shade(g->tex[0][x],18);
  for(int y=0;y<100;y++)for(int x=0;x<256;x++){ u32 c=y<55?mix(0xFF1C3A48u,0xFF5B7F86u,(u32)(y*255/55)):mix(0xFF5B7F86u,0xFFF0B27Cu,(u32)((y-55)*255/45));
    double r=78+6*k_sin(x*2*PI/64)+9*k_sin(x*2*PI/128+1)+3*k_sin(x*2*PI/25.6); if(y>r)c=0xFF47606Au; g->sky[y*256+x]=c; }
  for(int i=0;i<40;i++)g->sky[rnd_range(0,40)*256+rnd_range(0,255)]=0xFFF0E9D6u;
}
static void sprites(Maze*g){
  for(int k=0;k<2;k++){ Surf a,b;surf_new(&a,TX,TX);surf_new(&b,TX,TX);surf_new(&g->spr[k],TX,TX);g_clear(&a,0xFF000000u);g_clear(&b,0xFFFFFFFFu);
    for(int q=0;q<2;q++){ Surf*s=q?&b:&a; if(k==0){art_grapes(s,18,24,1.8f);continue;}
      g_line(s,32,2,32,14,2,C_INK);g_rrect(s,18,12,28,6,2,0xFF6B4226u);g_rrect(s,21,18,22,30,5,C_GOLD);g_ellipse(s,32,34,6,9,0xFFFFF7DCu);g_rrect(s,18,48,28,6,2,0xFF6B4226u);g_line(s,21,18,21,48,2,0xFF6B4226u);g_line(s,43,18,43,48,2,0xFF6B4226u); }
    surf_alpha_from(&g->spr[k],&a,&b);surf_free(&a);surf_free(&b); }
}
static void newlevel(Maze*g,int lv){
  g->level=lv;int n=g->n=MIN(9+lv*4,MM);memset(g->m,1,sizeof g->m);memset(g->seen,0,sizeof g->seen);
  static s16 st[MM*MM][2];int sp=0;st[sp][0]=1;st[sp++][1]=1;g->m[1][1]=0; static const s8 d[4][2]={{2,0},{-2,0},{0,2},{0,-2}};
  while(sp){ int x=st[sp-1][0],y=st[sp-1][1],o[4],k=0; // depth-first carve
    for(int i=0;i<4;i++){int a=x+d[i][0],b=y+d[i][1];if(a>0&&b>0&&a<n-1&&b<n-1&&g->m[b][a])o[k++]=i;}
    if(!k){sp--;continue;} int i=o[rnd()%(u32)k]; g->m[y+d[i][1]/2][x+d[i][0]/2]=0;g->m[y+d[i][1]][x+d[i][0]]=0;st[sp][0]=(s16)(x+d[i][0]);st[sp++][1]=(s16)(y+d[i][1]); }
  for(int i=0;i<n*n/18;i++){int x=rnd_range(1,n-2),y=rnd_range(1,n-2);if((x^y)&1)g->m[y][x]=0;} // a few loops
  for(int y=0;y<n;y++)for(int x=0;x<n;x++)if(g->m[y][x]&&rnd()%9==0)g->m[y][x]=2;
  g->ns=0;g->got=0;g->need=MIN(3+lv,10);g->s[g->ns++]=(Spr){(float)n-1.5f,(float)n-1.5f,false,1};
  for(int tries=0;g->ns<=g->need&&tries<2000;tries++){ int x=rnd_range(1,n-2),y=rnd_range(1,n-2);if(g->m[y][x]||(x<3&&y<3)||(x>n-4&&y>n-4))continue;bool du=false;
    for(int i=0;i<g->ns;i++)du|=(int)g->s[i].x==x&&(int)g->s[i].y==y; if(!du)g->s[g->ns++]=(Spr){(float)x+.5f,(float)y+.5f,false,0}; }
  g->need=g->ns-1; g->x=g->y=1.5f;g->a=g->m[1][2]?(float)PI/2:0;g->state=1;g->t=0;g->msg=4;
}
static void mz_open(Win*w,const char*a){(void)a;if(w->data)return;Maze*g=w->data=kzalloc(sizeof*g);g->fb=kmalloc(RW*RH*4);textures(g);sprites(g);newlevel(g,1);}
static void mz_close(Win*w){Maze*g=w->data;kfree(g->fb);surf_free(&g->spr[0]);surf_free(&g->spr[1]);}
static inline u32 dim(u32 c,u32 k){return 0xFF000000u|(((c&0xFF00FF)*k>>8)&0xFF00FF)|(((c&0xFF00)*k>>8)&0xFF00);}
static float d2(Maze*g,Spr*s){return (s->x-g->x)*(s->x-g->x)+(s->y-g->y)*(s->y-g->y);}
static void render(Maze*g){
  float dx=(float)k_cos(g->a),dy=(float)k_sin(g->a),px=-dy*.66f,py=dx*.66f; int hz=RH/2+(int)((float)k_sin(g->bob)*2.2f); int so=(int)(g->a*512/(2*(float)PI));
  for(int y=0;y<hz;y++){const u32*s=g->sky+MIN(y*100/(RH/2),99)*256;u32*o=g->fb+y*RW;for(int x=0;x<RW;x++)o[x]=s[(so+x*105/RW)&255];}
  for(int y=hz;y<RH;y++){ float d=(float)RH*.5f/((float)(y-hz)+.5f); u32 k=(u32)CLAMP(300-d*34,40,256);
    s32 fx=(s32)((g->x+d*(dx-px))*65536),fy=(s32)((g->y+d*(dy-py))*65536),sx=(s32)(d*2*px/RW*65536),sy=(s32)(d*2*py/RW*65536); u32*o=g->fb+y*RW;
    for(int x=0;x<RW;x++,fx+=sx,fy+=sy)o[x]=dim(g->flo[(fy>>10&63)*TX+(fx>>10&63)],k); }
  for(int x=0;x<RW;x++){ // one DDA ray per column
    float c=2*(float)x/RW-1,rx=dx+px*c,ry=dy+py*c; int mx=(int)g->x,my=(int)g->y,side=0,hit=0; float ddx=rx!=0?fabs_(1/rx):1e9f,ddy=ry!=0?fabs_(1/ry):1e9f; int stx=rx<0?-1:1,sty=ry<0?-1:1;
    float sdx=(rx<0?g->x-(float)mx:(float)mx+1-g->x)*ddx,sdy=(ry<0?g->y-(float)my:(float)my+1-g->y)*ddy;
    for(int i=0;i<64&&!hit;i++){ if(sdx<sdy){sdx+=ddx;mx+=stx;side=0;}else{sdy+=ddy;my+=sty;side=1;} if(mx<0||my<0||mx>=g->n||my>=g->n)break; hit=g->m[my][mx];g->seen[my][mx]=1; }
    float d=side?sdy-ddy:sdx-ddx;d=MAX(d,.05f);g->zb[x]=d;if(!hit)continue; float wx=side?g->x+d*rx:g->y+d*ry;wx-=(float)(int)wx; int tx=(int)(wx*TX)&63;
    int h=(int)(RH/d),y0=hz-h/2; u32 k=(u32)CLAMP(300-d*34,40,256);if(side)k=k*3/4; const u32*t=g->tex[hit==2]+tx; int a=MAX(y0,0),b=MIN(y0+h,RH); s32 st=(TX<<16)/h,v=(a-y0)*st; u32*o=g->fb+a*RW+x;
    for(int y=a;y<b;y++,o+=RW,v+=st)*o=dim(t[(v>>16&63)*TX],k); }
  int ord[16]; for(int i=0;i<g->ns;i++)ord[i]=i; // far to near
  for(int i=1;i<g->ns;i++)for(int k=i;k&&d2(g,&g->s[ord[k-1]])<d2(g,&g->s[ord[k]]);k--){int t=ord[k];ord[k]=ord[k-1];ord[k-1]=t;}
  float inv=1/(px*dy-dx*py);
  for(int q=0;q<g->ns;q++){ Spr*s=&g->s[ord[q]]; if(s->got)continue; float ox=s->x-g->x,oy=s->y-g->y,tx=inv*(dy*ox-dx*oy),tz=inv*(-py*ox+px*oy); if(tz<.2f)continue;
    int sx=(int)(RW/2*(1+tx/tz)),sz=(int)(RH/tz*(s->kind?.62f:.42f)),base=hz+(int)(RH/tz*.5f)-(s->kind?0:(int)((4+3*k_sin(g->t*3+s->x))*(double)sz/60)); if(sz<2||sz>2000)continue;
    Surf*im=&g->spr[s->kind]; u32 k=s->kind?256:(u32)CLAMP(310-tz*30,60,256);
    for(int x=MAX(0,sx-sz/2);x<MIN(RW,sx+sz/2);x++){ if(tz>=g->zb[x])continue; int u=MIN((x-sx+sz/2)*TX/sz,63);
      for(int y=MAX(0,base-sz);y<MIN(RH,base);y++){u32 c=im->px[MIN((y-base+sz)*TX/sz,63)*TX+u];if(c>>24>90)g->fb[y*RW+x]=dim(c,k);} } }
}
static bool freeat(Maze*g,float x,float y){float r=.22f;return !g->m[(int)(y-r)][(int)(x-r)]&&!g->m[(int)(y-r)][(int)(x+r)]&&!g->m[(int)(y+r)][(int)(x-r)]&&!g->m[(int)(y+r)][(int)(x+r)];}
static void mz_tick(Win*w,float dt){
  Maze*g=w->data; if(w->minimized||!wm_focused(w))return; if(g->state==1)g->t+=dt; g->msg-=dt;
  if(g->state==1){ float f=0,s=0,r=0;
    if(key_state[0xC8]||key_state[0x11])f++; if(key_state[0xD0]||key_state[0x1F])f--; if(key_state[0xCB]||key_state[0x10])r--; if(key_state[0xCD]||key_state[0x12])r++; if(key_state[0x1E])s--; if(key_state[0x20])s++;
    float run=key_state[0x2A]?1.6f:1; g->a+=r*2.5f*dt; float c=(float)k_cos(g->a),n=(float)k_sin(g->a),v=2.5f*run*dt,mx=(c*f-n*s*.8f)*v,my=(n*f+c*s*.8f)*v;
    if(freeat(g,g->x+mx,g->y))g->x+=mx; if(freeat(g,g->x,g->y+my))g->y+=my; if(f!=0||s!=0)g->bob+=dt*9*run; g->seen[(int)g->y][(int)g->x]=1;
    for(int i=0;i<g->ns;i++){ Spr*p=&g->s[i]; if(p->got||d2(g,p)>.25f)continue;
      if(p->kind==0){p->got=true;g->got++;snd_note(I_BELL,76,170,200,0,0);snd_note(I_BELL,83,170,300,80,0);}
      else if(g->got==g->need){g->state=2;static const s8 ar[]={62,66,69,74,78};for(int k=0;k<5;k++)snd_note(I_BELL,ar[k],180,500,k*110,0);}
      else if(g->msg<0){g->msg=2.5f;snd_error();} } }
  wm_dirty(w);
}
static void mz_event(Win*w,Ev*e){ Maze*g=w->data;
  if(e->type==EV_KEY&&g->state==2&&(e->key=='\n'||e->key==' '))newlevel(g,g->level+1); else if(e->type==EV_KEY&&(e->key|32)=='r')newlevel(g,g->level);
  else if(e->type==EV_DOWN){if(g->state==2)newlevel(g,g->level+1);g->lx=e->x;} else if(e->type==EV_MOVE&&(e->btn&1)){g->a+=(float)(e->x-g->lx)*.006f;g->lx=e->x;} }
static void mz_draw(Win*w,Surf*s){
  Maze*g=w->data; (void)w; render(g); for(int y=0;y<RH;y++){u32*a=s->px+y*2*s->stride;const u32*b=g->fb+y*RW;for(int x=0;x<RW;x++)a[x*2]=a[x*2+1]=b[x];copy32(a+s->stride,a,RW*2);}
  char b[80]; g_rrect(s,12,12,160,30,9,with_alpha(C_NIGHT,200));art_grapes(s,24,22,.75f);snprintf_(b,80,"%d of %d",g->got,g->need);g_text(s,&f_bold,46,22,C_PAPER,b);snprintf_(b,80,"Hedge %d",g->level);g_text(s,&f_ui,106,22,C_GOLD,b);
  int c=4,ox=s->w-g->n*c-18,oy=14; g_rrect(s,ox-6,oy-6,g->n*c+12,g->n*c+12,7,with_alpha(C_NIGHT,190)); // map of what you have seen
  for(int y=0;y<g->n;y++)for(int x=0;x<g->n;x++)if(g->seen[y][x])g_fill(s,ox+x*c,oy+y*c,c,c,g->m[y][x]?(g->m[y][x]==2?0xFF8E8F84u:C_MOSS):0xFF33505Au);
  for(int i=0;i<g->ns;i++)if(!g->s[i].got&&(g->s[i].kind||g->seen[(int)g->s[i].y][(int)g->s[i].x]))g_circle(s,(float)ox+g->s[i].x*(float)c,(float)oy+g->s[i].y*(float)c,2.2f,g->s[i].kind?C_GOLD:0xFFB87AA8u);
  float mx=(float)ox+g->x*(float)c,my=(float)oy+g->y*(float)c,cs=(float)k_cos(g->a),sn=(float)k_sin(g->a);g_poly(s,(float[]){mx+cs*5,my+sn*5,mx-cs*3-sn*3,my-sn*3+cs*3,mx-cs*3+sn*3,my-sn*3-cs*3},3,C_FOX);
  if(g->state==2){ g_rrect(s,s->w/2-170,130,340,120,14,with_alpha(C_NIGHT,235));g_textc(s,&f_head,(Rect){0,150,s->w,20},C_GOLD,"You found the lantern");snprintf_(b,80,"%d seconds, every grape collected",(int)g->t);g_textc(s,&f_ui,(Rect){0,184,s->w,16},C_PAPER,b);g_textc(s,&f_bold,(Rect){0,214,s->w,16},C_FOX,"Press Enter for a bigger hedge"); }
  else if(g->msg>0){ const char*m=g->t<4.5f?"Collect the grapes, then find the lantern. Arrows or WASD.":"The lantern wants every grape first.";int tw=text_w(&f_bold,m)+32;g_rrect(s,s->w/2-tw/2,s->h-48,tw,32,10,with_alpha(C_NIGHT,215));g_textc(s,&f_bold,(Rect){0,s->h-48,s->w,32},C_PAPER,m); }
}
static void mz_icon(Surf*s){g_vgrad(s,0,0,48,24,0xFF5B7F86u,0xFFF0B27Cu);g_vgrad(s,0,24,48,24,0xFF7A6A4Bu,0xFF5A5138u);g_poly(s,(float[]){0,0,17,15,17,32,0,48},4,0xFF3E6B38u);g_poly(s,(float[]){48,0,31,15,31,32,48,48},4,0xFF2F5530u);g_rrect(s,20,20,8,11,2,C_GOLD);}
const App app_maze={"maze","Hedge Maze",RW*2,RH*2,0,0,0,mz_open,mz_close,mz_event,mz_draw,mz_tick,mz_icon};
