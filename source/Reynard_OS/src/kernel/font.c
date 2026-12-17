// Reynard OS - original stroke typeface "Vixen". Glyphs are skeletons (lines and
// elliptical arcs, y up, baseline 0, x-height 50, cap height 70) rasterised at
// boot for each size. A small auto-hinter snaps stems and bars to whole pixels.
//   M x y  move    L x y  line    A cx cy rx ry a0 a1  arc in degrees
#include "kernel.h"
Font f_small,f_ui,f_bold,f_mono,f_head,f_big,f_clock;
typedef struct { char c; u8 w; const char*d; } Sk;
static const Sk sk[]={
{'a',34,"A 18 34 16 16 155 0 L 34 0 M 34 29 L 15 29 A 15 14 15 15 90 270 L 20 0 A 20 14 14 14 270 360"},
{'b',36,"M 0 70 L 0 0 M 36 25 A 18 25 18 25 0 360"},{'c',32,"A 19 25 19 25 45 315"},{'d',36,"A 18 25 18 25 0 360 M 36 70 L 36 0"},
{'e',37,"M 0 25 L 37 25 A 18 25 19 25 0 312"},{'f',22,"M 22 69 A 20 56 12 14 80 180 L 8 0 M 0 50 L 20 50"},
{'g',36,"A 18 25 18 25 0 360 M 36 50 L 36 -4 A 18 -4 18 16 0 -150"},{'h',34,"M 0 70 L 0 0 M 0 32 A 17 32 17 18 180 0 L 34 0"},
{'i',0,"M 0 50 L 0 0 M 0 69 L 0 69"},{'j',9,"M 9 50 L 9 -8 A 0 -8 9 12 0 -90 M 9 69 L 9 69"},{'k',30,"M 0 70 L 0 0 M 28 50 L 0 21 M 10 31 L 30 0"},
{'l',9,"M 0 70 L 0 10 A 9 10 9 10 180 270"},{'m',56,"M 0 50 L 0 0 M 0 34 A 14 34 14 16 180 0 L 28 0 M 28 34 A 42 34 14 16 180 0 L 56 0"},
{'n',34,"M 0 50 L 0 0 M 0 32 A 17 32 17 18 180 0 L 34 0"},{'o',38,"A 19 25 19 25 0 360"},{'p',36,"M 0 50 L 0 -20 M 36 25 A 18 25 18 25 0 360"},
{'q',36,"A 18 25 18 25 0 360 M 36 50 L 36 -20"},{'r',20,"M 0 50 L 0 0 M 0 30 A 18 30 18 20 180 84"},
{'s',30,"A 15 37 13 13 35 270 A 15 12 15 12 90 -145"},{'t',22,"M 8 66 L 8 12 A 19 12 11 12 180 275 M 0 50 L 20 50"},
{'u',34,"M 0 50 L 0 18 A 17 18 17 18 180 360 L 34 50 M 34 18 L 34 0"},{'v',34,"M 0 50 L 17 0 L 34 50"},{'w',52,"M 0 50 L 13 0 L 26 48 L 39 0 L 52 50"},
{'x',32,"M 0 50 L 32 0 M 32 50 L 0 0"},{'y',34,"M 0 50 L 17 1 M 34 50 L 13 -11 A 4 -8 9 12 -20 -100"},{'z',30,"M 0 50 L 30 50 L 0 0 L 30 0"},
{'A',52,"M 0 0 L 26 70 L 52 0 M 9 24 L 43 24"},{'B',42,"M 0 0 L 0 70 L 22 70 A 22 53 17 17 90 -90 L 0 36 M 22 36 A 24 18 18 18 90 -90 L 0 0"},
{'C',49,"A 29 35 29 35 45 315"},{'D',48,"M 0 0 L 0 70 L 16 70 A 16 35 32 35 90 -90 L 0 0"},{'E',38,"M 38 70 L 0 70 L 0 0 L 38 0 M 0 36 L 33 36"},
{'F',36,"M 36 70 L 0 70 L 0 0 M 0 35 L 31 35"},{'G',56,"A 28 35 28 35 48 360 L 32 35"},{'H',46,"M 0 70 L 0 0 M 46 70 L 46 0 M 0 36 L 46 36"},
{'I',0,"M 0 70 L 0 0"},{'J',28,"M 28 70 L 28 18 A 14 18 14 18 0 -170"},{'K',42,"M 0 70 L 0 0 M 40 70 L 0 28 M 14 42 L 42 0"},{'L',34,"M 0 70 L 0 0 L 34 0"},
{'M',58,"M 0 0 L 0 70 L 29 22 L 58 70 L 58 0"},{'N',48,"M 0 0 L 0 70 L 48 0 L 48 70"},{'O',58,"A 29 35 29 35 0 360"},
{'P',40,"M 0 0 L 0 70 L 20 70 A 20 50 20 20 90 -90 L 0 30"},{'Q',58,"A 29 35 29 35 0 360 M 36 18 L 56 -4"},
{'R',42,"M 0 0 L 0 70 L 20 70 A 20 50 20 20 90 -90 L 0 30 M 20 30 L 42 0"},{'S',42,"A 21 52 18 18 35 270 A 21 17 21 17 90 -145"},
{'T',46,"M 0 70 L 46 70 M 23 70 L 23 0"},{'U',46,"M 0 70 L 0 23 A 23 23 23 23 180 360 L 46 70"},{'V',50,"M 0 70 L 25 0 L 50 70"},
{'W',76,"M 0 70 L 19 0 L 38 66 L 57 0 L 76 70"},{'X',46,"M 0 70 L 46 0 M 46 70 L 0 0"},{'Y',46,"M 0 70 L 23 34 L 46 70 M 23 34 L 23 0"},{'Z',44,"M 0 70 L 44 70 L 0 0 L 44 0"},
{'0',38,"A 19 35 19 35 0 360"},{'1',38,"M 6 56 L 22 70 L 22 0"},{'2',38,"A 19 51 18 19 165 -35 L 0 0 L 38 0"},{'3',38,"A 18 53 16 17 150 -90 M 18 36 A 18 18 20 18 90 -150"},
{'4',38,"M 30 0 L 30 70 L 0 20 L 38 20"},{'5',38,"M 34 70 L 8 70 L 5 39 A 18 22 20 22 130 -145"},{'6',38,"A 19 21 19 21 0 360 M 0 21 A 34 21 34 49 180 105"},
{'7',38,"M 0 70 L 38 70 L 12 0"},{'8',38,"A 19 53 16 17 0 360 M 38 18 A 19 18 19 18 0 360"},{'9',38,"A 19 49 19 21 0 360 M 38 49 A 4 49 34 49 0 -75"},
{'.',0,"M 0 0 L 0 0"},{',',4,"M 4 2 L 0 -11"},{':',0,"M 0 0 L 0 0 M 0 42 L 0 42"},{';',4,"M 4 2 L 0 -11 M 4 42 L 4 42"},{'!',0,"M 0 70 L 0 22 M 0 0 L 0 0"},
{'?',30,"A 15 54 15 16 165 -50 L 15 30 L 15 20 M 15 0 L 15 0"},{'\'',0,"M 0 70 L 0 53"},{'"',14,"M 0 70 L 0 53 M 14 70 L 14 53"},{'-',22,"M 0 26 L 22 26"},
{'_',40,"M 0 -12 L 40 -12"},{'+',36,"M 0 28 L 36 28 M 18 46 L 18 10"},{'=',34,"M 0 37 L 34 37 M 0 18 L 34 18"},{'*',28,"M 14 68 L 14 38 M 1 60 L 27 46 M 27 60 L 1 46"},
{'/',30,"M 0 -8 L 30 76"},{'\\',30,"M 0 76 L 30 -8"},{'(',12,"A 26 30 26 46 125 235"},{')',12,"A -14 30 26 46 55 -55"},{'[',12,"M 12 76 L 0 76 L 0 -12 L 12 -12"},
{']',12,"M 0 76 L 12 76 L 12 -12 L 0 -12"},{'{',18,"M 18 76 A 18 66 9 10 90 180 L 9 42 L 0 32 L 9 22 L 9 -2 A 18 -2 9 10 180 270"},{'}',18,"M 0 76 A 0 66 9 10 90 0 L 9 42 L 18 32 L 9 22 L 9 -2 A 0 -2 9 10 0 -90"},
{'<',30,"M 30 50 L 0 28 L 30 6"},{'>',30,"M 0 50 L 30 28 L 0 6"},{'|',0,"M 0 78 L 0 -14"},{'#',46,"M 15 66 L 9 4 M 38 66 L 32 4 M 2 47 L 46 47 M 0 22 L 44 22"},
{'$',42,"A 21 52 18 18 35 270 A 21 17 21 17 90 -145 M 21 80 L 21 -10"},{'%',62,"A 12 54 12 15 0 360 M 62 16 A 50 16 12 15 0 360 M 50 70 L 12 0"},
{'&',48,"M 48 0 L 13 45 A 22 55 12 15 220 -40 L 7 32 A 18 18 18 18 130 320 L 48 32"},{'@',64,"A 32 28 13 15 0 360 M 45 43 L 45 24 A 54 24 9 11 180 360 L 63 30 A 32 30 31 38 0 300"},
{'^',28,"M 0 48 L 14 70 L 28 48"},{'`',12,"M 0 72 L 12 58"},{'~',36,"A 9 26 9 8 170 0 A 27 26 9 8 180 350"},
{1,8,"M 4 26 L 4 26 M 3 26 L 5 26 M 4 27 L 4 25"},{2,44,"M 0 28 L 44 28 M 26 46 L 44 28 L 26 10"},{3,18,"A 9 60 9 9 0 360"},{4,44,"M 0 26 L 44 26"},
};
// Monospaced alternates, drawn on a 38-unit cell.
static const Sk mono[]={
{'i',38,"M 6 50 L 20 50 L 20 0 M 3 0 L 37 0 M 19 69 L 19 69"},{'l',38,"M 6 70 L 20 70 L 20 0 M 3 0 L 37 0"},{'r',36,"M 6 50 L 6 0 M 6 30 A 25 30 19 20 180 60"},
{'I',38,"M 5 70 L 33 70 M 5 0 L 33 0 M 19 70 L 19 0"},{'1',38,"M 5 56 L 20 70 L 20 0 M 4 0 L 36 0"},{'j',38,"M 8 50 L 26 50 L 26 -8 A 14 -8 12 12 0 -120 M 26 69 L 26 69"},
{'f',38,"M 36 69 A 30 56 14 14 70 180 L 16 0 M 2 46 L 34 46"},{'t',38,"M 14 66 L 14 12 A 26 12 12 12 180 290 M 2 50 L 34 50"},{'0',38,"A 19 35 19 35 0 360 M 12 22 L 26 48"},
{'m',38,"M 0 50 L 0 0 M 0 40 A 10 40 10 10 180 0 L 19 0 M 19 40 A 29 40 10 10 180 0 L 38 0"},
};
enum { MAXSEG=160 };
typedef struct { float x0,y0,x1,y1; } Seg;
static float warp(float v,const float*k,const float*t,int n,float s){ // piecewise linear through the hint knots
  if(n==0)return v*s; if(v<=k[0])return t[0]+(v-k[0])*s; for(int i=1;i<n;i++)if(v<=k[i])return t[i-1]+(v-k[i-1])*(t[i]-t[i-1])/(k[i]-k[i-1]); return t[n-1]+(v-k[n-1])*s; }
static int knot(float*k,int n,float v){for(int i=0;i<n;i++)if(fabs_(k[i]-v)<.5f)return n;if(n>=12)return n;int m=n;while(m&&k[m-1]>v){k[m]=k[m-1];m--;}k[m]=v;return n+1;}
static int parse(const char*d,Seg*sg){
  int n=0;float px=0,py=0;bool pen=false;
  while(*d){ char op=*d++; float a[6]; int na=op=='A'?6:2; for(int i=0;i<na;i++){while(*d==' ')d++;a[i]=(float)atoi_(d);while(*d&&*d!=' ')d++;} while(*d==' ')d++;
    if(op=='M'){px=a[0];py=a[1];pen=true;}
    else if(op=='L'){if(n<MAXSEG)sg[n++]=(Seg){px,py,a[0],a[1]};px=a[0];py=a[1];}
    else{ int st=MAX(3,(int)(fabs_(a[5]-a[4])/15)); for(int i=0;i<=st;i++){double t=(a[4]+(a[5]-a[4])*(float)i/(float)st)*PI/180;float x=a[0]+a[2]*(float)k_cos(t),y=a[1]+a[3]*(float)k_sin(t);if(i||pen){if((x!=px||y!=py)&&n<MAXSEG)sg[n++]=(Seg){px,py,x,y};}px=x;py=y;pen=true;} }
    if(op=='A'&&(*d=='A'||!*d))pen=true; if(*d=='M')pen=false;
  }
  return n;
}
static float rn(float v){return (float)k_floor(v+.5f);}
static void build(Font*f,int cap,int xh,float weight,int cell,float track){
  float s=(float)cap/70; f->cap=cap;f->xh=xh;f->cell=cell;f->desc=(int)(20*s+.99f);f->asc=(int)(8*s+1);f->line=cap+f->desc+f->asc+(int)(8*s+2);
  float half=((int)(weight+.5f)&1)?.5f:0; static Seg sg[MAXSEG]; float hw=weight/2; int pad=(int)(hw+1.5f);
  for(int gi=0;gi<LEN(sk)+(cell?LEN(mono):0);gi++){
    const Sk*k=gi<LEN(sk)?&sk[gi]:&mono[gi-LEN(sk)]; Glyph*g=&f->g[(int)k->c]; int n=parse(k->d,sg);
    float sx=s,w=(float)k->w; if(cell){float avail=(float)cell-weight-1.2f;if(w*sx>avail)sx=avail/w;}
    float kx[12],tx[12],ky[12],ty[12];int nx=0,ny=0; float W=w?MAX(rn(w*sx),1.f):0;
    nx=knot(kx,nx,0);if(w>0)nx=knot(kx,nx,w); ny=knot(ky,ny,0);ny=knot(ky,ny,50);ny=knot(ky,ny,70);ny=knot(ky,ny,-20);
    for(int i=0;i<n;i++){if(sg[i].x0==sg[i].x1&&fabs_(sg[i].y0-sg[i].y1)>8)nx=knot(kx,nx,sg[i].x0);if(sg[i].y0==sg[i].y1&&fabs_(sg[i].x0-sg[i].x1)>8)ny=knot(ky,ny,sg[i].y0);}
    for(int i=0;i<nx;i++)tx[i]=rn(kx[i]*(w>0?W/w:sx));
    for(int i=0;i<ny;i++){float y=ky[i];ty[i]=y==50?(float)xh:y==70?(float)cap:y<50&&y>0?rn(y*(float)xh/50):y>50&&y<70?(float)xh+rn((y-50)*(float)(cap-xh)/20):rn(y*s);}
    float x0=1e9f,x1=-1e9f,y0=1e9f,y1=-1e9f;
    for(int i=0;i<n;i++){Seg*q=&sg[i];q->x0=warp(q->x0,kx,tx,nx,sx)+half;q->x1=warp(q->x1,kx,tx,nx,sx)+half;q->y0=-warp(q->y0,ky,ty,ny,s)+half;q->y1=-warp(q->y1,ky,ty,ny,s)+half;
      x0=MIN(x0,MIN(q->x0,q->x1));x1=MAX(x1,MAX(q->x0,q->x1));y0=MIN(y0,MIN(q->y0,q->y1));y1=MAX(y1,MAX(q->y0,q->y1));}
    int bx=(int)k_floor(x0)-pad,by=(int)k_floor(y0)-pad; g->w=(s16)((int)k_floor(x1)+pad+1-bx);g->h=(s16)((int)k_floor(y1)+pad+1-by); g->xo=(s16)bx;g->yo=(s16)(by+cap);
    g->bm=kzalloc((size_t)(g->w*g->h));
    for(int i=0;i<n;i++){ Seg q=sg[i]; float dx=q.x1-q.x0,dy=q.y1-q.y0,l2=dx*dx+dy*dy; bool dot=l2<.01f; float r=dot?hw*1.35f:hw; // dots are slightly heavier
      int ax=MAX((int)(MIN(q.x0,q.x1)-r-1-(float)bx),0),bxx=MIN((int)(MAX(q.x0,q.x1)+r+2-(float)bx),g->w),ay=MAX((int)(MIN(q.y0,q.y1)-r-1-(float)by),0),byy=MIN((int)(MAX(q.y0,q.y1)+r+2-(float)by),g->h);
      for(int y=ay;y<byy;y++)for(int x=ax;x<bxx;x++){float px=(float)(x+bx)+.5f-q.x0,py=(float)(y+by)+.5f-q.y0,t=dot?0:CLAMP((px*dx+py*dy)/l2,0.f,1.f),ex=px-t*dx,ey=py-t*dy,c=r+.5f-fsqrt(ex*ex+ey*ey);
        if(c>0){int v=(int)(MIN(c,1.f)*255);u8*o=&g->bm[y*g->w+x];if(v>*o)*o=(u8)v;}} }
    int ink=(int)(W+weight+.5f);
    if(cell){g->adv=(s16)cell;g->xo=(s16)(g->xo+MAX(0,(cell-ink+1)/2));}
    else{int sb=MAX(1,(int)(track*s+.5f));g->adv=(s16)(ink+sb);}
  }
  f->g[' '].adv=(s16)(cell?cell:(int)(26*s+weight+.5f)); f->g['\t'].adv=(s16)(f->g[' '].adv*4);
}
void font_init(void){
  build(&f_small,9,6,1.15f,0,13); build(&f_ui,10,7,1.3f,0,13); build(&f_bold,10,7,1.95f,0,13); build(&f_mono,10,7,1.3f,9,0);
  build(&f_head,15,11,2.0f,0,13); build(&f_big,30,21,3.2f,0,13); build(&f_clock,62,44,3.0f,0,16);
}
void g_char(Surf*s,const Font*f,int x,int y,u32 c,int ch){
  const Glyph*g=&f->g[ch&127]; if(!g->bm)return; x+=g->xo;y+=g->yo; u32 al=c>>24; int x0=MAX(0,s->cx0-x),x1=MIN((int)g->w,s->cx1-x);
  for(int j=MAX(0,s->cy0-y);j<MIN((int)g->h,s->cy1-y);j++){const u8*b=g->bm+j*g->w;u32*p=s->px+(y+j)*s->stride+x;for(int i=x0;i<x1;i++)if(b[i]){u32 a=al==255?b[i]:b[i]*al/255;p[i]=mix(p[i],c,a);}}
}
int g_textn(Surf*s,const Font*f,int x,int y,u32 c,const char*t,int n){for(;*t&&n>0;t++,n--){if(x<s->cx1)g_char(s,f,x,y,c,*t);x+=f->g[*t&127].adv;}return x;}
int g_text(Surf*s,const Font*f,int x,int y,u32 c,const char*t){return g_textn(s,f,x,y,c,t,1<<20);}
int text_w(const Font*f,const char*t){int w=0;for(;*t;t++)w+=f->g[*t&127].adv;return w;}
void g_textc(Surf*s,const Font*f,Rect r,u32 c,const char*t){g_text(s,f,r.x+(r.w-text_w(f,t)+1)/2,r.y+(r.h-f->cap)/2,c,t);}
int g_textwrap(Surf*s,const Font*f,int x,int y,int w,u32 c,const char*t){
  int cx=x; while(*t){ int l=0,ww=0;while(t[l]&&t[l]!=' '&&t[l]!='\n'){ww+=f->g[t[l]&127].adv;l++;} if(cx+ww>x+w&&cx>x){cx=x;y+=f->line;} cx=g_textn(s,f,cx,y,c,t,l);t+=l; if(*t==' '){cx+=f->g[' '].adv;t++;}else if(*t=='\n'){cx=x;y+=f->line;t++;} }
  return y+f->line;
}
