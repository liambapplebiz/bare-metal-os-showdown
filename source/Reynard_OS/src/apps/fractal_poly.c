// Reynard OS - Mandelbrot explorer (rendered by a background thread) and the
// Polyhedra 3D viewer (z-buffered software triangle rasteriser).
#include "kernel.h"
enum { FW=600,FH=400,FS=30 };
typedef __int128 s128;
#define Q 53                     // Q10.53 fixed point: integer maths is exact and fast under emulation
typedef struct { Surf b; Sem kick; volatile u32 gen,done; volatile bool quit,dead; volatile int pass; s64 cx,cy,step; u64 ms; u32 pal[1024]; u16 lg[1024]; double zoom; } Frac;
static inline s64 qm(s64 a,s64 b){return (s64)((s128)a*b>>Q);}
static u32 fpix(Frac*f,s64 cr,s64 ci,int max){
  s64 x=0,y=0,xx=0,yy=0; int i=0;
  { // skip the main cardioid and the period-2 bulb
    s64 q4=(s64)1<<(Q-2),xm=cr-q4,y2=qm(ci,ci),q=qm(xm,xm)+y2; if(qm(q,q+xm)<=y2>>2)return 0xFF0C181Du;
    s64 x1=cr+((s64)1<<Q); if(qm(x1,x1)+y2<=(s64)1<<(Q-4))return 0xFF0C181Du; }
  while(i<max){ y=2*qm(x,y)+ci; x=xx-yy+cr; xx=qm(x,x);yy=qm(y,y); if(xx+yy>(s64)16<<Q)break; i++; }
  if(i>=max)return 0xFF0C181Du;
  u32 m=(u32)((xx+yy)>>Q); return f->pal[((u32)i*16+16-(f->lg[MIN(m,1023)]>>4))&1023];
}
static void fworker(void*a){ Frac*f=a;
  for(;;){ sem_wait(&f->kick); if(f->quit)break;
    u32 g=f->gen; u64 t=now_ms(); s64 st=f->step,x0=f->cx-st*(FW/2),y0=f->cy-st*(FH/2); int max=180+(int)(k_ln(MAX(f->zoom,1.0))*70);
    for(int s=8;s>=1&&g==f->gen&&!f->quit;s>>=1){
      for(int y=0;y<FH&&g==f->gen&&!f->quit;y+=s)for(int x=0;x<FW;x+=s){
        if(s<8&&!(x&(2*s-1))&&!(y&(2*s-1)))continue; // already known from the coarser pass
        u32 c=fpix(f,x0+st*x,y0+st*y,max);
        if(s==1)f->b.px[y*FW+x]=c; else for(int j=y;j<MIN(y+s,FH);j++)fill32(f->b.px+j*FW+x,c,MIN(s,FW-x)); }
      f->pass=s; }
    f->ms=now_ms()-t; if(g==f->gen)f->done=g; }
  f->dead=true;
}
static void fgo(Win*w,Frac*f){f->step=(s64)(3.2/FW/f->zoom*(double)((s64)1<<Q));if(f->step<1)f->step=1;f->gen++;sem_post(&f->kick);wm_dirty(w);}
static void fhome(Frac*f){f->zoom=1;f->cx=-(s64)((s64)5<<(Q-3));f->cy=0;}
static void fr_open(Win*w,const char*a){
  (void)a; if(w->data)return; Frac*f=w->data=kzalloc(sizeof*f); surf_new(&f->b,FW,FH);g_clear(&f->b,C_NIGHT);
  static const u32 st[]={0xFF13252Cu,0xFF2C6468u,0xFF8FBFB3u,0xFFF6EEDFu,0xFFF3B765u,0xFFE2692Bu,0xFF8C2F3Cu,0xFF3B1E33u,0xFF13252Cu};
  for(int i=0;i<1024;i++){int p=i*8;f->pal[i]=mix(st[p>>10],st[(p>>10)+1],(u32)(p>>2&255));}
  for(int i=0;i<1024;i++){double v=k_ln(k_ln((double)MAX(i,16))/k_ln(16))/0.6931472;f->lg[i]=(u16)CLAMP(v*256,0,256);}
  fhome(f); int id=thread_create("fractal",fworker,f,PRI_LOW,32768); if(id>0)threads[id].killable=false;else f->dead=true; fgo(w,f);
}
static void fr_close(Win*w){Frac*f=w->data;f->quit=true;sem_post(&f->kick);while(!f->dead)sleep_us(1000);surf_free(&f->b);}
static void fr_zoom(Win*w,Frac*f,int x,int y,double k){ // keep the point under the cursor fixed
  s64 px=f->cx+f->step*(x-FW/2),py=f->cy+f->step*(y-FH/2); f->zoom=CLAMP(f->zoom*k,.5,1e12); s64 st=(s64)(3.2/FW/f->zoom*(double)((s64)1<<Q)); f->cx=px-st*(x-FW/2);f->cy=py-st*(y-FH/2);fgo(w,f); }
static void fr_event(Win*w,Ev*e){ Frac*f=w->data;
  if(e->type==EV_DOWN&&e->y<FH)fr_zoom(w,f,e->x,e->y,e->btn==2?.4:2.5); else if(e->type==EV_WHEEL&&e->y<FH)fr_zoom(w,f,e->x,e->y,e->dz<0?1.6:.625);
  else if(e->type==EV_KEY){ s64 d=f->step*40;
    if((e->key|32)=='r')fhome(f); else if(e->key=='+'||e->key=='=')f->zoom=MIN(f->zoom*1.6,1e12); else if(e->key=='-')f->zoom=MAX(f->zoom/1.6,.5);
    else if(e->key==K_LEFT)f->cx-=d; else if(e->key==K_RIGHT)f->cx+=d; else if(e->key==K_UP)f->cy-=d; else if(e->key==K_DOWN)f->cy+=d; else return; fgo(w,f);} }
static void fr_tick(Win*w,float dt){(void)dt;Frac*f=w->data;static u32 shown;if(f->done!=f->gen||shown!=f->gen){shown=f->done==f->gen?f->gen:0;wm_dirty(w);}}
static void fr_draw(Win*w,Surf*s){ Frac*f=w->data; g_blit(s,0,0,&f->b); g_fill(s,0,FH,s->w,FS,C_PAPER2); char b[96];
  if(f->done==f->gen)snprintf_(b,96,"Zoom %.1fx, rendered in %lu ms",f->zoom,f->ms);else snprintf_(b,96,"Zoom %.1fx, rendering in the background",f->zoom);
  g_text(s,&f_bold,12,FH+10,C_INK,b); const char*h="Click to zoom in, right-click out, R resets";g_text(s,&f_small,s->w-12-text_w(&f_small,h),FH+11,C_INK2,h); }
static void fr_icon(Surf*s){g_vgrad(s,0,0,48,48,0xFFF3B765u,0xFFE2692Bu);g_circle(s,29,24,10.5f,C_NIGHT);g_circle(s,15.5f,24,5.5f,C_NIGHT);g_circle(s,29,12,3.2f,C_NIGHT);g_circle(s,29,36,3.2f,C_NIGHT);g_circle(s,8.5f,24,2,C_NIGHT);g_line(s,5,24,12,24,1.2f,C_NIGHT);}
const App app_fractal={"fractal","Mandelbrot",FW,FH+FS,0,0,0,fr_open,fr_close,fr_event,fr_draw,fr_tick,fr_icon};

// ---- Polyhedra -----------------------------------------------------------
typedef struct { float x,y,z; } V3; typedef struct { u16 a,b,c; u32 col; } Tri;
enum { MAXV=1800,MAXT=3400 };
typedef struct { V3 v[MAXV],p[MAXV]; Tri t[MAXT]; int nv,nt,shape,mode; float yaw,pitch,vy,dist; bool drag; int lx,ly; float*zb; int zw,zh; u32 us; } Poly;
static const char*const sname[4]={"Fox","Knot","Sphere","Crystal"}; static const char*const mname[3]={"Solid","Wireframe","Both"};
static V3 v3(float x,float y,float z){return (V3){x,y,z};}
static V3 sub(V3 a,V3 b){return v3(a.x-b.x,a.y-b.y,a.z-b.z);}
static V3 cross(V3 a,V3 b){return v3(a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x);}
static float dot(V3 a,V3 b){return a.x*b.x+a.y*b.y+a.z*b.z;}
static V3 norm(V3 a){float l=fsqrt(dot(a,a));return l>1e-6f?v3(a.x/l,a.y/l,a.z/l):a;}
static void addt(Poly*p,int a,int b,int c,u32 col){if(p->nt<MAXT)p->t[p->nt++]=(Tri){(u16)a,(u16)b,(u16)c,col};}
static void mesh(Poly*p,int sh){
  p->shape=sh;p->nv=p->nt=0;
  if(sh==0){ // the Reynard mark, modelled as one mirrored half
    static const s8 v[][3]={{0,-32,62},{0,6,30},{0,34,8},{0,18,-36},{0,-44,32},{0,-34,-20},{22,8,21},{47,-10,0},{11,35,5},{38,25,-5},{33,76,-6},{24,27,-22},{10,-24,44},{23,-34,8},{8,7,30},{20,10,24},{14,2,31},{6,-27,60},{0,-25,60},{0,-34,65}};
    enum{N,B,F,BK,CH,TH,E,CK,EI,EO,ET,EB,SN,JW,E1,E2,E3,N1,N2,N3};
    static const struct{u8 a,b,c;u32 col;}t[]={{N,SN,B,0xFFF08A45u},{B,SN,E,C_FOX},{E,SN,CK,C_PAPER},{SN,JW,CK,C_PAPER},{N,CH,SN,C_PAPER},{SN,CH,JW,0xFFE3D6BFu},{B,E,EI,C_FOX},{B,EI,F,0xFFF08A45u},{E,EO,EI,C_FOX},{E,CK,EO,C_FOX},{EI,EO,ET,0xFF43231Eu},
      {EI,ET,EB,C_FOXD},{EO,EB,ET,C_FOXD},{F,EI,EB,C_FOX},{F,EB,BK,C_FOX},{EB,EO,BK,C_FOXD},{EO,CK,BK,C_FOX},{CK,TH,BK,C_FOXD},{CK,JW,TH,0xFFE3D6BFu},{JW,CH,TH,C_PAPER},{E1,E2,E3,C_INK},{N1,N2,N3,C_INK}};
    int n=LEN(v); for(int m=0;m<2;m++)for(int i=0;i<n;i++)p->v[p->nv++]=v3((m?-1:1)*(float)v[i][0]/62,((float)v[i][1]-8)/62,(float)v[i][2]/62);
    for(int m=0;m<2;m++)for(int i=0;i<LEN(t);i++)addt(p,t[i].a+m*n,t[i].b+m*n,t[i].c+m*n,t[i].col); }
  else if(sh==1){ enum{A=150,R=9};
    for(int i=0;i<A;i++){ double t=i*2*PI/A; V3 c[2]; for(int k=0;k<2;k++){double u=t+k*.01,r=.72+.28*k_cos(3*u);c[k]=v3((float)(r*k_cos(2*u)),(float)(r*k_sin(2*u)),(float)(.34*k_sin(3*u)));}
      V3 d=norm(sub(c[1],c[0])),n=norm(cross(d,v3(c[0].x,c[0].y,c[0].z+.6f))),b=cross(d,n); u32 col=mix(C_TEAL,C_GOLD,(u32)((1+k_sin(t*2))*127));
      for(int j=0;j<R;j++){ float a=(float)(j*2*PI/R),x=.155f*(float)k_cos(a),y=.155f*(float)k_sin(a); p->v[p->nv++]=v3(c[0].x+n.x*x+b.x*y,c[0].y+n.y*x+b.y*y,c[0].z+n.z*x+b.z*y);
        int i2=(i+1)%A,j2=(j+1)%R; addt(p,i*R+j,i2*R+j,i2*R+j2,col);addt(p,i*R+j,i2*R+j2,i*R+j2,col);} } }
  else if(sh==2){ enum{A=28,R=16};
    for(int i=0;i<=R;i++)for(int j=0;j<A;j++){double a=i*PI/R,b=j*2*PI/A;p->v[p->nv++]=v3((float)(k_sin(a)*k_cos(b)),(float)k_cos(a),(float)(k_sin(a)*k_sin(b)));}
    for(int i=0;i<R;i++)for(int j=0;j<A;j++){int j2=(j+1)%A;u32 c=((i/2+j/2)&1)?C_FOX:C_PAPER;if(i)addt(p,i*A+j,i*A+j2,(i+1)*A+j,c);if(i<R-1)addt(p,i*A+j2,(i+1)*A+j2,(i+1)*A+j,c);} }
  else { static const u32 c[3]={0xFF9C5878u,C_PLUM,0xFFC58BA6u};
    for(int i=0;i<6;i++){double a=i*PI/3;p->v[p->nv++]=v3(.52f*(float)k_cos(a),.35f,.52f*(float)k_sin(a));} for(int i=0;i<6;i++){double a=i*PI/3+.12;p->v[p->nv++]=v3(.6f*(float)k_cos(a),-.45f,.6f*(float)k_sin(a));}
    p->v[p->nv++]=v3(0,1.1f,0);p->v[p->nv++]=v3(0,-1,0);
    for(int i=0;i<6;i++){int j=(i+1)%6;addt(p,i,j,12,c[i%3]);addt(p,i,j,i+6,c[(i+1)%3]);addt(p,j,j+6,i+6,c[(i+2)%3]);addt(p,i+6,j+6,13,c[i%3]);} }
}
static void tri3(Poly*p,Surf*s,V3 a,V3 b,V3 c,u32 col){ // scanline fill with a 1/z depth buffer
  V3 t; if(a.y>b.y){t=a;a=b;b=t;} if(b.y>c.y){t=b;b=c;c=t;} if(a.y>b.y){t=a;a=b;b=t;} if(c.y-a.y<.01f)return;
  int y0=MAX((int)k_floor(a.y+.5f),0),y1=MIN((int)k_floor(c.y+.5f),p->zh);
  for(int y=y0;y<y1;y++){
    float fy=(float)y+.5f,k=(fy-a.y)/(c.y-a.y),xl=a.x+(c.x-a.x)*k,zl=a.z+(c.z-a.z)*k,xr,zr;
    if(fy<b.y||c.y-b.y<.01f){float q=b.y-a.y>.01f?(fy-a.y)/(b.y-a.y):1;xr=a.x+(b.x-a.x)*q;zr=a.z+(b.z-a.z)*q;} else{float q=(fy-b.y)/(c.y-b.y);xr=b.x+(c.x-b.x)*q;zr=b.z+(c.z-b.z)*q;}
    if(xl>xr){float z=xl;xl=xr;xr=z;z=zl;zl=zr;zr=z;}
    int x0=(int)k_floor(xl+.5f),x1=(int)k_floor(xr+.5f); float dz=xr-xl>.01f?(zr-zl)/(xr-xl):0,z=zl+((float)x0+.5f-xl)*dz; if(x0<0){z-=dz*(float)x0;x0=0;} if(x1>p->zw)x1=p->zw;
    float*zb=p->zb+y*p->zw; u32*o=s->px+y*s->stride; for(int x=x0;x<x1;x++,z+=dz)if(z>zb[x]){zb[x]=z;o[x]=col;} }
}
enum { PBAR=46 };
static void po_open(Win*w,const char*a){(void)a;if(w->data)return;Poly*p=w->data=kzalloc(sizeof*p);p->dist=3.1f;p->vy=.7f;p->pitch=.12f;p->yaw=-.5f;mesh(p,0);}
static void po_close(Win*w){Poly*p=w->data;kfree(p->zb);}
static Rect sb(Win*w,int i){return (Rect){12+i*88,w->h-PBAR+9,82,28};}
static Rect mb(Win*w){return (Rect){w->w-112,w->h-PBAR+9,100,28};}
static void po_event(Win*w,Ev*e){ Poly*p=w->data;
  if(e->type==EV_DOWN){ for(int i=0;i<4;i++)if(rect_hit(sb(w,i),e->x,e->y))mesh(p,i); if(rect_hit(mb(w),e->x,e->y))p->mode=(p->mode+1)%3; if(e->y<w->h-PBAR){p->drag=true;p->lx=e->x;p->ly=e->y;p->vy=0;} }
  else if(e->type==EV_MOVE&&p->drag){p->yaw+=(float)(e->x-p->lx)*.011f;p->pitch=CLAMP(p->pitch+(float)(e->y-p->ly)*.011f,-1.5f,1.5f);p->vy=(float)(e->x-p->lx)*.18f;p->lx=e->x;p->ly=e->y;}
  else if(e->type==EV_UP){p->drag=false;p->vy=CLAMP(p->vy,-4.f,4.f);} else if(e->type==EV_WHEEL)p->dist=CLAMP(p->dist+(float)e->dz*.2f,2.f,7.f);
  else if(e->type==EV_KEY){if(e->key>='1'&&e->key<='4')mesh(p,e->key-'1');else if(e->key=='w'||e->key==' ')p->mode=(p->mode+1)%3;} }
static void po_tick(Win*w,float dt){Poly*p=w->data;if(w->minimized)return;if(!p->drag){p->yaw+=p->vy*dt;if(p->vy<.5f&&p->vy>-.5f)p->vy=.5f;else p->vy*=1-dt*.5f;}wm_dirty(w);}
static void po_draw(Win*w,Surf*s){
  Poly*p=w->data; u64 t0=now_us(); int W=s->w,H=s->h-PBAR;
  if(p->zw!=W||p->zh!=H){kfree(p->zb);p->zb=kmalloc((size_t)(W*H)*4);p->zw=W;p->zh=H;} if(!p->zb)return; memset(p->zb,0,(size_t)(W*H)*4);
  g_vgrad(s,0,0,W,H,0xFF1B3840u,0xFF4F7D7Cu); g_ellipse(s,(float)W/2,(float)H*.87f,(float)H*.42f/p->dist*3,(float)H*.06f,0x38101C20);
  float cy=(float)k_cos(p->yaw),sy=(float)k_sin(p->yaw),cx=(float)k_cos(p->pitch),sx=(float)k_sin(p->pitch),f=(float)MIN(H,W)*1.12f; static V3 r[MAXV];
  for(int i=0;i<p->nv;i++){V3 v=p->v[i];float x=v.x*cy+v.z*sy,z=-v.x*sy+v.z*cy,y=v.y*cx-z*sx;z=v.y*sx+z*cx;r[i]=v3(x,y,z);float iz=1/(p->dist-z);p->p[i]=v3((float)W/2+x*f*iz,(float)H*.49f-y*f*iz,iz);}
  V3 L=norm(v3(-.45f,.7f,.65f)); Surf vp=surf_sub(s,0,0,W,H);
  if(p->mode!=1)for(int i=0;i<p->nt;i++){ Tri*t=&p->t[i]; V3 n=norm(cross(sub(r[t->b],r[t->a]),sub(r[t->c],r[t->a])));
    V3 view=v3(-r[t->a].x,-r[t->a].y,p->dist-r[t->a].z); if(dot(n,view)<0)n=v3(-n.x,-n.y,-n.z);
    float d=.34f+.72f*MAX(dot(n,L),0.f); u32 q=(u32)(d*256),c=t->col; u32 rr=MIN((c>>16&255)*q>>8,255),gg=MIN((c>>8&255)*q>>8,255),bb=MIN((c&255)*q>>8,255);
    tri3(p,&vp,p->p[t->a],p->p[t->b],p->p[t->c],RGB(rr,gg,bb)); }
  if(p->mode!=0)for(int i=0;i<p->nt;i++){ Tri*t=&p->t[i]; V3 a=p->p[t->a],b=p->p[t->b],c=p->p[t->c]; u32 col=p->mode==1?with_alpha(t->col==C_INK?C_GOLD:shade(t->col,20),170):0x50F6EEDFu;
    g_thin(&vp,(int)a.x,(int)a.y,(int)b.x,(int)b.y,col);g_thin(&vp,(int)b.x,(int)b.y,(int)c.x,(int)c.y,col);g_thin(&vp,(int)c.x,(int)c.y,(int)a.x,(int)a.y,col); }
  p->us=(p->us*7+(u32)(now_us()-t0))/8; char b[80];snprintf_(b,80,"%d triangles, %.1f ms per frame",p->nt,(double)p->us/1000);g_text(s,&f_small,12,12,0xFFBFD4D0u,b);
  const char*h="Drag to spin";g_text(s,&f_small,W-12-text_w(&f_small,h),12,0xFFBFD4D0u,h);
  g_fill(s,0,H,W,PBAR,C_PAPER2);for(int i=0;i<4;i++)ui_button(s,w,sb(w,i),sname[i],p->shape==i?2:0);ui_button(s,w,mb(w),mname[p->mode],1);
}
static void po_icon(Surf*s){g_vgrad(s,0,0,48,48,0xFF34707Au,0xFF1B3F48u);g_poly(s,(float[]){24,7,39,16,24,25,9,16},4,0xFFF9A868u);g_poly(s,(float[]){9,16,24,25,24,42,9,33},4,C_FOX);g_poly(s,(float[]){39,16,24,25,24,42,39,33},4,C_FOXD);}
const App app_poly={"poly","Polyhedra",560,440,380,260,A_RESIZE,po_open,po_close,po_event,po_draw,po_tick,po_icon};
